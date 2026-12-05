// libycxx WASI preview 1 platform abstraction layer, on top of wasi-libc.
// Written in C: the PAL is the boundary between libycxx and the OS and needs no C++.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <stdalign.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <time.h>
#include <unistd.h>

// Single-threaded WASI preview 1: the process always has one thread of execution.
static const char ycxx_pal_always_single_threaded = 1;
const char* const ycxx_pal_single_threaded = &ycxx_pal_always_single_threaded;

enum { pal_malloc_align = alignof(max_align_t) };

void* ycxx_pal_allocate(ycxx_pal_size size, ycxx_pal_size align) {
  if (align == 0 || (align & (align - 1)) != 0)
    return NULL;
  if (align <= pal_malloc_align)
    return malloc(size);
  void* p = NULL;
  if (align < sizeof(void*))
    align = sizeof(void*);
  return posix_memalign(&p, align, size) == 0 ? p : NULL;
}

void ycxx_pal_deallocate(void* p, ycxx_pal_size size, ycxx_pal_size align) {
  (void)size;
  (void)align;
  free(p);
}

void ycxx_pal_abort(const char* msg) {
  if (msg) {
    (void)!write(2, msg, strlen(msg));
    (void)!write(2, "\n", 1);
  }
  abort();
}

void ycxx_pal_exit(int status) { exit(status); }

int ycxx_pal_write(ycxx_pal_handle fd, const void* data, ycxx_pal_size n, ycxx_pal_size* written) {
  if (n == 0) {
    *written = 0;
    return 0;
  }
  ssize_t r;
  do
    r = write((int)fd, data, n);
  while (r < 0 && errno == EINTR);
  if (r < 0)
    return errno != 0 ? errno : EIO;
  *written = (ycxx_pal_size)r;
  return 0;
}

int ycxx_pal_read(ycxx_pal_handle fd, void* data, ycxx_pal_size n, ycxx_pal_size* got) {
  // WASI fd_read with zero length can fail with EINTR; short-circuit before calling read().
  if (n == 0) {
    *got = 0;
    return 0;
  }
  ssize_t r;
  do
    r = read((int)fd, data, n);
  while (r < 0 && errno == EINTR);
  if (r < 0)
    return errno != 0 ? errno : EIO;
  *got = (ycxx_pal_size)r;
  return 0;
}

int ycxx_pal_is_terminal(ycxx_pal_handle fd) {
  const int saved = errno;
  int r = isatty((int)fd);
  errno = saved;
  return r;
}

int ycxx_pal_clock_now(int clock, ycxx_pal_i64* sec, ycxx_pal_i64* nsec) {
  struct timespec ts;
  if (clock_gettime(clock == ycxx_pal_clock_monotonic ? CLOCK_MONOTONIC : CLOCK_REALTIME, &ts) != 0)
    return errno != 0 ? errno : EINVAL;
  *sec = (ycxx_pal_i64)ts.tv_sec;
  *nsec = (ycxx_pal_i64)ts.tv_nsec;
  return 0;
}

int ycxx_pal_random(void* data, ycxx_pal_size n) {
  unsigned char* p = (unsigned char*)data;
  while (n) {
    ycxx_pal_size chunk = n > 256 ? 256 : n;
    if (getentropy(p, chunk) != 0)
      return errno != 0 ? errno : EIO;
    p += chunk;
    n -= chunk;
  }
  return 0;
}

int ycxx_pal_random_open(const char* token, ycxx_pal_size len, ycxx_pal_handle* h) {
  if ((len == 7 && memcmp(token, "default", 7) == 0) || (len == 9 && memcmp(token, "getrandom", 9) == 0)) {
    *h = 0;
    return 0;
  }
  return EINVAL;
}

int ycxx_pal_random_read(ycxx_pal_handle h, void* data, ycxx_pal_size n) {
  if (h != 0)
    return EINVAL;
  return ycxx_pal_random(data, n);
}

void ycxx_pal_random_close(ycxx_pal_handle h) { (void)h; }
