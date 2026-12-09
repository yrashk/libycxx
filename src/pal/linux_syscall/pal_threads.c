/* libycxx direct-syscall Linux PAL: futex synchronization, clocks/sleep, and clone threads.
 *
 * Clean-room implementation against the Linux kernel syscall ABI (x86_64 and aarch64).
 */
#include "syscall.h"

extern char ycxx_linux_single_threaded_flag;

enum {
  YCXX_CLONE_VM = 0x00000100,
  YCXX_CLONE_FS = 0x00000200,
  YCXX_CLONE_FILES = 0x00000400,
  YCXX_CLONE_SIGHAND = 0x00000800,
  YCXX_CLONE_THREAD = 0x00010000,
  YCXX_CLONE_SYSVSEM = 0x00040000,
  YCXX_CLONE_PARENT_SETTID = 0x00100000,
  YCXX_CLONE_CHILD_CLEARTID = 0x00200000,
  YCXX_DEFAULT_STACK_SIZE = 2 * 1024 * 1024
};

#if defined(__x86_64__)

#elif defined(__aarch64__)

#endif

/* ---- Futex wait/wake ----------------------------------------------------------------------- */

void ycxx_pal_wait(const ycxx_pal_u32* addr, ycxx_pal_u32 expected) {
  (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)addr,
                      _YCXX_FUTEX_WAIT | _YCXX_FUTEX_PRIVATE_FLAG, (__ycxx_sys_long)expected, 0, 0, 0);
}

void ycxx_pal_wake_one(const ycxx_pal_u32* addr) {
  (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)addr,
                      _YCXX_FUTEX_WAKE | _YCXX_FUTEX_PRIVATE_FLAG, 1, 0, 0, 0);
}

void ycxx_pal_wake_all(const ycxx_pal_u32* addr) {
  (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)addr,
                      _YCXX_FUTEX_WAKE | _YCXX_FUTEX_PRIVATE_FLAG, 0x7fffffff, 0, 0, 0);
}

int ycxx_pal_wait_until(const ycxx_pal_u32* addr, ycxx_pal_u32 expected, int clock,
                        ycxx_pal_i64 sec, ycxx_pal_i64 nsec) {
  __ycxx_sys_long op = _YCXX_FUTEX_WAIT_BITSET | _YCXX_FUTEX_PRIVATE_FLAG;
  if (clock == ycxx_pal_clock_realtime) op |= _YCXX_FUTEX_CLOCK_REALTIME;
  else if (clock != ycxx_pal_clock_monotonic) return _YCXX_EINVAL;

  struct __ycxx_linux_timespec ts;
  ts.__tv_sec = sec;
  ts.__tv_nsec = nsec;
  __ycxx_sys_long r = __ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)addr, op, (__ycxx_sys_long)expected,
                                  (__ycxx_sys_long)&ts, 0, _YCXX_FUTEX_BITSET_MATCH_ANY);
  int err = __ycxx_sys_err(r);
  return err == _YCXX_ETIMEDOUT ? _YCXX_ETIMEDOUT : 0;
}

void ycxx_pal_sleep_until(int clock, ycxx_pal_i64 sec, ycxx_pal_i64 nsec) {
  __ycxx_sys_long clk_id = (clock == ycxx_pal_clock_realtime) ? _YCXX_CLOCK_REALTIME : _YCXX_CLOCK_MONOTONIC;
  struct __ycxx_linux_timespec ts;
  ts.__tv_sec = sec;
  ts.__tv_nsec = nsec;
  for (;;) {
    __ycxx_sys_long r = __ycxx_syscall4(_YCXX_NR_clock_nanosleep, clk_id, _YCXX_TIMER_ABSTIME, (__ycxx_sys_long)&ts, 0);
    if (__ycxx_sys_err(r) != _YCXX_EINTR) break;
  }
}

void ycxx_pal_thread_yield(void) {
  (void)__ycxx_syscall0(_YCXX_NR_sched_yield);
}

unsigned ycxx_pal_hardware_concurrency(void) {
  unsigned long mask[16];
  for (ycxx_pal_size i = 0; i < 16; ++i) mask[i] = 0;
  __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_sched_getaffinity, 0, (__ycxx_sys_long)sizeof(mask), (__ycxx_sys_long)mask);
  if (__ycxx_sys_err(r) != 0 || r <= 0) return 0;
  unsigned count = 0;
  ycxx_pal_size words = (ycxx_pal_size)r / sizeof(unsigned long);
  if (words > 16) words = 16;
  for (ycxx_pal_size i = 0; i < words; ++i) {
    count += (unsigned)__builtin_popcountl(mask[i]);
  }
  return count;
}

ycxx_pal_handle ycxx_pal_thread_self(void) {
  return (ycxx_pal_handle)__ycxx_syscall0(_YCXX_NR_gettid);
}

void ycxx_pal_thread_set_name(const char* name) {
  if (!name) return;
  (void)__ycxx_syscall4(_YCXX_NR_prctl, _YCXX_PR_SET_NAME, (__ycxx_sys_long)name, 0, 0);
}

/* ---- Thread-exit callback lists (keyed by tid under a lightweight futex lock) -------------- */

struct ycxx_thread_cb {
  void (*fn)(void*);
  void* arg;
  ycxx_pal_handle tid;
  int is_end_action; /* 0: thread_atexit, 1: at_thread_end */
  struct ycxx_thread_cb* next;
};

static ycxx_pal_u32 cb_lock_word = 0;
static struct ycxx_thread_cb* cb_head = 0;

static void cb_lock(void) {
  for (;;) {
    ycxx_pal_u32 expected = 0;
    if (__atomic_compare_exchange_n(&cb_lock_word, &expected, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
    ycxx_pal_wait(&cb_lock_word, 1);
  }
}

static void cb_unlock(void) {
  __atomic_store_n(&cb_lock_word, 0, __ATOMIC_RELEASE);
  ycxx_pal_wake_one(&cb_lock_word);
}

static int register_thread_cb(void (*fn)(void*), void* arg, int is_end_action) {
  if (!fn) return _YCXX_EINVAL;
  struct ycxx_thread_cb* node = (struct ycxx_thread_cb*)ycxx_pal_allocate(sizeof(*node), _Alignof(*node));
  if (!node) return _YCXX_ENOMEM;
  node->fn = fn;
  node->arg = arg;
  node->tid = ycxx_pal_thread_self();
  node->is_end_action = is_end_action;
  cb_lock();
  node->next = cb_head;
  cb_head = node;
  cb_unlock();
  return 0;
}

static void run_thread_cbs(ycxx_pal_handle tid, int is_end_action) {
  for (;;) {
    struct ycxx_thread_cb* found = 0;
    cb_lock();
    struct ycxx_thread_cb** pp = &cb_head;
    while (*pp) {
      if ((*pp)->tid == tid && (*pp)->is_end_action == is_end_action) {
        found = *pp;
        *pp = found->next;
        break;
      }
      pp = &(*pp)->next;
    }
    cb_unlock();
    if (!found) break;
    void (*fn)(void*) = found->fn;
    void* arg = found->arg;
    ycxx_pal_deallocate(found, sizeof(*found), _Alignof(*found));
    fn(arg);
  }
}

int ycxx_pal_thread_atexit(void (*f)(void*), void* obj, void* dso) {
  (void)dso;
  return register_thread_cb(f, obj, 0);
}

int ycxx_pal_at_thread_end(void (*f)(void*), void* arg) {
  return register_thread_cb(f, arg, 1);
}

/* ---- Thread creation / join / detach via Linux clone --------------------------------------- */

struct ycxx_linux_thread {
  void* (*start)(void*);
  void* arg;
  void* stack_base;
  ycxx_pal_size stack_len;
  ycxx_pal_u32 join_futex; /* nonzero while alive; kernel clears to 0 + wakes on exit */
  ycxx_pal_u32 state;      /* 0: joinable, 1: detached, 2: finished */
};

static _Noreturn void thread_exit_unmap(void* base, ycxx_pal_size len) {
#if defined(__x86_64__)
  __asm__ volatile(
      "mov %0, %%rdi\n\t"
      "mov %1, %%rsi\n\t"
      "mov %2, %%rax\n\t"
      "syscall\n\t"
      "xor %%edi, %%edi\n\t"
      "mov %3, %%rax\n\t"
      "syscall\n\t"
      "ud2\n\t"
      :
      : "r"(base), "r"(len), "i"(_YCXX_NR_munmap), "i"(_YCXX_NR_exit)
      : "rax", "rdi", "rsi", "rcx", "r11", "memory");
#elif defined(__aarch64__)
  register void* x0 __asm__("x0") = base;
  register ycxx_pal_size x1 __asm__("x1") = len;
  __asm__ volatile(
      "mov x8, %2\n\t"
      "svc #0\n\t"
      "mov x0, #0\n\t"
      "mov x8, %3\n\t"
      "svc #0\n\t"
      "brk #0\n\t"
      :
      : "r"(x0), "r"(x1), "i"(_YCXX_NR_munmap), "i"(_YCXX_NR_exit)
      : "x8", "memory");
#endif
  __builtin_unreachable();
}

static _Noreturn void thread_trampoline(struct ycxx_linux_thread* t) {
  ycxx_pal_handle tid = ycxx_pal_thread_self();
  (void)t->start(t->arg);
  run_thread_cbs(tid, 0);
  run_thread_cbs(tid, 1);

  void* stack_base = t->stack_base;
  ycxx_pal_size stack_len = t->stack_len;
  ycxx_pal_u32 prev = __atomic_exchange_n(&t->state, 2u, __ATOMIC_ACQ_REL);
  if (prev == 1u) {
    /* Detached before exit: free TCB and unmap own stack without touching it after munmap. */
    ycxx_pal_deallocate(t, sizeof(*t), _Alignof(*t));
    thread_exit_unmap(stack_base, stack_len);
  }
  /* Joinable: exit thread; kernel clears t->join_futex and wakes joiner via CLONE_CHILD_CLEARTID. */
  (void)__ycxx_syscall1(_YCXX_NR_exit, 0);
  __builtin_unreachable();
}

static __ycxx_sys_long spawn_clone(__ycxx_sys_ulong flags, void* stack_top, ycxx_pal_u32* ctid,
                                 struct ycxx_linux_thread* t) {
  __ycxx_sys_ulong* sp = (__ycxx_sys_ulong*)stack_top;
  *--sp = (__ycxx_sys_ulong)t;
  *--sp = (__ycxx_sys_ulong)&thread_trampoline;
#if defined(__x86_64__)
  __ycxx_sys_long ret;
  register __ycxx_sys_long r10 __asm__("r10") = (__ycxx_sys_long)ctid;
  register __ycxx_sys_long r8 __asm__("r8") = 0;
  __asm__ volatile(
      "syscall\n\t"
      "test %%rax, %%rax\n\t"
      "jnz 1f\n\t"
      "xor %%ebp, %%ebp\n\t"
      "pop %%rax\n\t"
      "pop %%rdi\n\t"
      "call *%%rax\n\t"
      "ud2\n\t"
      "1:\n\t"
      : "=a"(ret)
      : "a"(_YCXX_NR_clone), "D"(flags), "S"(sp), "d"(ctid), "r"(r10), "r"(r8)
      : "rcx", "r11", "memory", "cc");
  return ret;
#elif defined(__aarch64__)
  register __ycxx_sys_long x0 __asm__("x0") = (__ycxx_sys_long)flags;
  register __ycxx_sys_long x1 __asm__("x1") = (__ycxx_sys_long)sp;
  register __ycxx_sys_long x2 __asm__("x2") = (__ycxx_sys_long)ctid;
  register __ycxx_sys_long x3 __asm__("x3") = 0;
  register __ycxx_sys_long x4 __asm__("x4") = (__ycxx_sys_long)ctid;
  register __ycxx_sys_long x8 __asm__("x8") = _YCXX_NR_clone;
  __asm__ volatile(
      "svc #0\n\t"
      "cbnz x0, 1f\n\t"
      "mov x29, #0\n\t"
      "ldp x9, x0, [sp], #16\n\t"
      "blr x9\n\t"
      "brk #0\n\t"
      "1:\n\t"
      : "+r"(x0)
      : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x8)
      : "x9", "memory", "cc");
  return x0;
#endif
}

int ycxx_pal_thread_create(ycxx_pal_handle* thread, void* (*start)(void*), void* arg,
                           ycxx_pal_size stack_size) {
  if (!thread || !start) return _YCXX_EINVAL;
  if (stack_size == 0) stack_size = YCXX_DEFAULT_STACK_SIZE;
  stack_size = (stack_size + 4095u) & ~(ycxx_pal_size)4095u;
  if (stack_size < 65536u) stack_size = 65536u;

  struct ycxx_linux_thread* t = (struct ycxx_linux_thread*)ycxx_pal_allocate(sizeof(*t), _Alignof(*t));
  if (!t) return _YCXX_ENOMEM;

  __ycxx_sys_long mem = __ycxx_syscall6(_YCXX_NR_mmap, 0, (__ycxx_sys_long)stack_size,
                                    _YCXX_PROT_READ | _YCXX_PROT_WRITE,
                                    _YCXX_MAP_PRIVATE | _YCXX_MAP_ANONYMOUS, -1, 0);
  if (__ycxx_sys_err(mem) != 0) {
    ycxx_pal_deallocate(t, sizeof(*t), _Alignof(*t));
    return _YCXX_ENOMEM;
  }

  t->start = start;
  t->arg = arg;
  t->stack_base = (void*)mem;
  t->stack_len = stack_size;
  t->join_futex = 1u;
  t->state = 0u;

  /* Clear the single-threaded hint before starting a second thread (pal.h). */
  __atomic_store_n(&ycxx_linux_single_threaded_flag, 0, __ATOMIC_RELEASE);

  unsigned char* stack_top = (unsigned char*)mem + stack_size;
  stack_top = (unsigned char*)((ycxx_pal_size)stack_top & ~(ycxx_pal_size)15u);

  const __ycxx_sys_ulong flags = YCXX_CLONE_VM | YCXX_CLONE_FS | YCXX_CLONE_FILES |
                               YCXX_CLONE_SIGHAND | YCXX_CLONE_THREAD | YCXX_CLONE_SYSVSEM |
                               YCXX_CLONE_PARENT_SETTID | YCXX_CLONE_CHILD_CLEARTID;
  __ycxx_sys_long r = spawn_clone(flags, stack_top, &t->join_futex, t);
  int err = __ycxx_sys_err(r);
  if (err != 0) {
    (void)__ycxx_syscall2(_YCXX_NR_munmap, (__ycxx_sys_long)t->stack_base, (__ycxx_sys_long)t->stack_len);
    ycxx_pal_deallocate(t, sizeof(*t), _Alignof(*t));
    return err;
  }
  *thread = (ycxx_pal_handle)t;
  return 0;
}

int ycxx_pal_thread_join(ycxx_pal_handle thread) {
  struct ycxx_linux_thread* t = (struct ycxx_linux_thread*)thread;
  if (!t) return _YCXX_EINVAL;
  for (;;) {
    ycxx_pal_u32 cur = __atomic_load_n(&t->join_futex, __ATOMIC_ACQUIRE);
    if (cur == 0u) break;
    /* Kernel CLONE_CHILD_CLEARTID wakes with shared FUTEX_WAKE, not FUTEX_WAKE_PRIVATE. */
    (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)&t->join_futex, _YCXX_FUTEX_WAIT, (__ycxx_sys_long)cur, 0, 0, 0);
  }
  (void)__ycxx_syscall2(_YCXX_NR_munmap, (__ycxx_sys_long)t->stack_base, (__ycxx_sys_long)t->stack_len);
  ycxx_pal_deallocate(t, sizeof(*t), _Alignof(*t));
  return 0;
}

int ycxx_pal_thread_detach(ycxx_pal_handle thread) {
  struct ycxx_linux_thread* t = (struct ycxx_linux_thread*)thread;
  if (!t) return _YCXX_EINVAL;
  ycxx_pal_u32 prev = __atomic_exchange_n(&t->state, 1u, __ATOMIC_ACQ_REL);
  if (prev == 2u) {
    /* Thread already finished before detach: wait for kernel CLONE_CHILD_CLEARTID then reclaim. */
    return ycxx_pal_thread_join(thread);
  }
  return 0;
}
