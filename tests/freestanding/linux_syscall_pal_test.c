/* Direct-syscall Linux PAL verification test (yrashk/libycxx#186).
 *
 * Exercises every primitive in include/ycxx/pal.h implemented by src/pal/linux_syscall/:
 * memory allocation (slab, over-aligned, large mmap), clocks, randomness, files, futex wait/wake
 * and wait_until, clone threads (join, detach, thread_atexit, at_thread_end, single_threaded),
 * environment error messages & encoding, and debug (debugger_present, map_file/unmap_file).
 */
#include <ycxx/pal.h>

static void fail(const char* msg) {
  ycxx_pal_abort(msg);
}

#define CHECK(cond, msg) do { if (!(cond)) fail("FAIL: " msg "\n"); } while (0)

struct worker_state {
  ycxx_pal_u32 ready;
  ycxx_pal_u32 done;
  ycxx_pal_u32 exit_order[2];
  ycxx_pal_u32 exit_count;
  ycxx_pal_handle worker_tid;
};

static void on_thread_atexit(void* p) {
  struct worker_state* st = (struct worker_state*)p;
  ycxx_pal_u32 idx = __atomic_fetch_add(&st->exit_count, 1u, __ATOMIC_ACQ_REL);
  if (idx < 2) st->exit_order[idx] = 1u;
}

static void on_at_thread_end(void* p) {
  struct worker_state* st = (struct worker_state*)p;
  ycxx_pal_u32 idx = __atomic_fetch_add(&st->exit_count, 1u, __ATOMIC_ACQ_REL);
  if (idx < 2) st->exit_order[idx] = 2u;
}

static void* worker_fn(void* arg) {
  struct worker_state* st = (struct worker_state*)arg;
  st->worker_tid = ycxx_pal_thread_self();
  ycxx_pal_thread_set_name("ycxx-pal-test");
  CHECK(ycxx_pal_thread_atexit(on_thread_atexit, st, 0) == 0, "thread_atexit");
  CHECK(ycxx_pal_at_thread_end(on_at_thread_end, st) == 0, "at_thread_end");
  __atomic_store_n(&st->ready, 1u, __ATOMIC_RELEASE);
  ycxx_pal_wake_one(&st->ready);
  ycxx_pal_thread_yield();
  __atomic_store_n(&st->done, 42u, __ATOMIC_RELEASE);
  return 0;
}

static void* detached_worker_fn(void* arg) {
  ycxx_pal_u32* flag = (ycxx_pal_u32*)arg;
  __atomic_store_n(flag, 1u, __ATOMIC_RELEASE);
  ycxx_pal_wake_one(flag);
  return 0;
}

int main(void) {
  /* 1. Single-threaded hint starts at 1. */
  CHECK(*ycxx_pal_single_threaded == 1, "single_threaded initially 1");

  /* 2. Memory: small slab, over-aligned, large mmap, and deallocate with size == 0. */
  void* p1 = ycxx_pal_allocate(24, 8);
  void* p2 = ycxx_pal_allocate(200, 64);
  void* p3 = ycxx_pal_allocate(128 * 1024, 4096);
  CHECK(p1 != 0 && ((ycxx_pal_size)p1 % 8u) == 0, "slab alloc 24/8");
  CHECK(p2 != 0 && ((ycxx_pal_size)p2 % 64u) == 0, "slab alloc 200/64");
  CHECK(p3 != 0 && ((ycxx_pal_size)p3 % 4096u) == 0, "mmap alloc 128K/4096");
  ((unsigned char*)p1)[0] = 0xAB;
  ((unsigned char*)p2)[199] = 0xCD;
  ((unsigned char*)p3)[128 * 1024 - 1] = 0xEF;
  ycxx_pal_deallocate(p1, 0, 8);
  ycxx_pal_deallocate(p2, 200, 64);
  ycxx_pal_deallocate(p3, 128 * 1024, 4096);

  /* 3. Clocks: realtime and monotonic. */
  ycxx_pal_i64 sec = 0, nsec = 0;
  CHECK(ycxx_pal_clock_now(ycxx_pal_clock_realtime, &sec, &nsec) == 0 && sec > 1000000000, "realtime clock");
  CHECK(ycxx_pal_clock_now(ycxx_pal_clock_monotonic, &sec, &nsec) == 0 && nsec >= 0 && nsec < 1000000000,
        "monotonic clock");

  /* 4. Randomness: getrandom + /dev/urandom. */
  unsigned char rbuf[32];
  for (int i = 0; i < 32; ++i) rbuf[i] = 0;
  CHECK(ycxx_pal_random(rbuf, sizeof(rbuf)) == 0, "pal_random");
  int any_nonzero = 0;
  for (int i = 0; i < 32; ++i) any_nonzero |= rbuf[i];
  CHECK(any_nonzero != 0, "pal_random nonzero");

  ycxx_pal_handle rh = 0;
  CHECK(ycxx_pal_random_open("/dev/urandom", 12, &rh) == 0 && rh != 0, "random_open /dev/urandom");
  CHECK(ycxx_pal_random_read(rh, rbuf, sizeof(rbuf)) == 0, "random_read");
  ycxx_pal_random_close(rh);

  /* 5. Files + map_file/unmap_file. */
  const char* tmp_path = "/tmp/ycxx_linux_syscall_pal_test.tmp";
  ycxx_pal_handle fh = 0;
  CHECK(ycxx_pal_file_open(tmp_path,
                           ycxx_pal_file_read_access | ycxx_pal_file_write_access |
                               ycxx_pal_file_create | ycxx_pal_file_truncate,
                           &fh) == 0 &&
            fh != 0,
        "file_open create");
  const char payload[] = "hello-linux-syscall-pal";
  ycxx_pal_size written = 0;
  CHECK(ycxx_pal_file_write(fh, payload, sizeof(payload) - 1, &written) == 0 && written == sizeof(payload) - 1,
        "file_write");
  CHECK(ycxx_pal_file_flush(fh) == 0, "file_flush");
  ycxx_pal_i64 pos = -1;
  CHECK(ycxx_pal_file_seek(fh, 0, 0, &pos) == 0 && pos == 0, "file_seek");
  char read_buf[64];
  ycxx_pal_size got = 0;
  CHECK(ycxx_pal_file_read(fh, read_buf, sizeof(read_buf), &got) == 0 && got == sizeof(payload) - 1, "file_read");
  for (ycxx_pal_size i = 0; i < got; ++i) CHECK(read_buf[i] == payload[i], "file_read content");
  CHECK(ycxx_pal_file_close(fh) == 0, "file_close");

  const void* mapped = 0;
  ycxx_pal_size map_sz = 0;
  CHECK(ycxx_pal_map_file(tmp_path, &mapped, &map_sz) == 0 && mapped != 0 && map_sz == sizeof(payload) - 1,
        "map_file");
  CHECK(((const char*)mapped)[0] == 'h' && ((const char*)mapped)[map_sz - 1] == 'l', "map_file content");
  ycxx_pal_unmap_file(mapped, map_sz);

  /* 6. Environment & debug. */
  char msg_buf[64];
  CHECK(ycxx_pal_error_message(2, msg_buf, sizeof(msg_buf)) == 0 && msg_buf[0] != '\0', "error_message");
  CHECK(ycxx_pal_environment_encoding(msg_buf, sizeof(msg_buf)) == 0 && msg_buf[0] == 'U', "env_encoding UTF-8");
  (void)ycxx_pal_debugger_present();
  CHECK(ycxx_pal_hardware_concurrency() >= 1u, "hardware_concurrency");

  /* 7. Futex wait_until timeout. */
  ycxx_pal_u32 wait_word = 7u;
  CHECK(ycxx_pal_clock_now(ycxx_pal_clock_monotonic, &sec, &nsec) == 0, "clock for wait_until");
  nsec += 5 * 1000 * 1000; /* +5 ms */
  if (nsec >= 1000000000) {
    sec += 1;
    nsec -= 1000000000;
  }
  CHECK(ycxx_pal_wait_until(&wait_word, 7u, ycxx_pal_clock_monotonic, sec, nsec) != 0, "wait_until timeout");

  /* 8. Threads: joinable thread + thread_atexit / at_thread_end ordering + single_threaded cleared. */
  ycxx_pal_handle main_tid = ycxx_pal_thread_self();
  CHECK(main_tid != 0, "main thread_self");
  struct worker_state st = {0, 0, {0, 0}, 0, 0};
  ycxx_pal_handle th = 0;
  CHECK(ycxx_pal_thread_create(&th, worker_fn, &st, 0) == 0 && th != 0, "thread_create");
  CHECK(*ycxx_pal_single_threaded == 0, "single_threaded cleared after thread_create");
  while (__atomic_load_n(&st.ready, __ATOMIC_ACQUIRE) == 0u) {
    ycxx_pal_wait(&st.ready, 0u);
  }
  CHECK(ycxx_pal_thread_join(th) == 0, "thread_join");
  CHECK(st.done == 42u && st.worker_tid != 0 && st.worker_tid != main_tid, "worker ran on separate tid");
  CHECK(st.exit_count == 2u && st.exit_order[0] == 1u && st.exit_order[1] == 2u,
        "thread_atexit ran before at_thread_end");

  /* 9. Detached thread self-reclamation. */
  ycxx_pal_u32 detached_done = 0u;
  ycxx_pal_handle dth = 0;
  CHECK(ycxx_pal_thread_create(&dth, detached_worker_fn, &detached_done, 0) == 0 && dth != 0, "detached create");
  CHECK(ycxx_pal_thread_detach(dth) == 0, "thread_detach");
  while (__atomic_load_n(&detached_done, __ATOMIC_ACQUIRE) == 0u) {
    ycxx_pal_wait(&detached_done, 0u);
  }

  const char ok[] = "linux_syscall PAL: PASS\n";
  ycxx_pal_size ok_w = 0;
  CHECK(ycxx_pal_write(ycxx_pal_stdout, ok, sizeof(ok) - 1, &ok_w) == 0, "pal_write stdout");
  return 0;
}
