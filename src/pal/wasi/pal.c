// libycxx WASI preview 1 platform abstraction layer: abort layer and single-threaded flag, on top
// of wasi-libc. Written in C: the PAL is the boundary between libycxx and the OS and needs no C++.
// Per DECISIONS §18, 'abort' (always selected) and 'console' share ycxx_pal_write.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Single-threaded WASI preview 1: the process always has one thread of execution.
static const char ycxx_pal_always_single_threaded = 1;
const char* const ycxx_pal_single_threaded = &ycxx_pal_always_single_threaded;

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
