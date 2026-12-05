// libycxx WASI preview 1 platform abstraction layer: console layer (DECISIONS §18).
// Compiled only when 'console' is in YCXX_HOSTED_LAYERS; ycxx_pal_write is shared with the
// always-present 'abort' layer in pal.c.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <unistd.h>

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
