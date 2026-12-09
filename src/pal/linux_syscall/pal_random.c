/* libycxx direct-syscall Linux PAL: non-deterministic randomness. */
#include "syscall.h"

enum { ycxx_random_handle_getrandom = (ycxx_pal_handle)(~((ycxx_pal_handle)0)) };

static int read_fd_all(__ycxx_sys_long fd, void* data, ycxx_pal_size n) {
  unsigned char* out = (unsigned char*)data;
  ycxx_pal_size done = 0;
  while (done < n) {
    __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_read, fd, (__ycxx_sys_long)(out + done), (__ycxx_sys_long)(n - done));
    int err = __ycxx_sys_err(r);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    if (r == 0) return _YCXX_EIO;
    done += (ycxx_pal_size)r;
  }
  return 0;
}

int ycxx_pal_random(void* data, ycxx_pal_size n) {
  unsigned char* out = (unsigned char*)data;
  ycxx_pal_size done = 0;
  while (done < n) {
    __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_getrandom, (__ycxx_sys_long)(out + done), (__ycxx_sys_long)(n - done), 0);
    int err = __ycxx_sys_err(r);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    done += (ycxx_pal_size)r;
  }
  return 0;
}

int ycxx_pal_random_open(const char* token, ycxx_pal_size len, ycxx_pal_handle* h) {
  if (!h) return _YCXX_EINVAL;
  if (len == 0 || __ycxx_str_eq_n(token, len, "default") || __ycxx_str_eq_n(token, len, "getrandom")) {
    *h = ycxx_random_handle_getrandom;
    return 0;
  }
  const char* path = 0;
  if (__ycxx_str_eq_n(token, len, "/dev/urandom")) path = "/dev/urandom";
  else if (__ycxx_str_eq_n(token, len, "/dev/random")) path = "/dev/random";
  else return _YCXX_EINVAL;

  for (;;) {
    __ycxx_sys_long fd = __ycxx_syscall4(_YCXX_NR_openat, _YCXX_AT_FDCWD, (__ycxx_sys_long)path,
                                     _YCXX_O_RDONLY | _YCXX_O_CLOEXEC, 0);
    int err = __ycxx_sys_err(fd);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    *h = (ycxx_pal_handle)(fd + 1);
    return 0;
  }
}

int ycxx_pal_random_read(ycxx_pal_handle h, void* data, ycxx_pal_size n) {
  if (h == ycxx_random_handle_getrandom) return ycxx_pal_random(data, n);
  if (h == 0) return _YCXX_EBADF;
  return read_fd_all((__ycxx_sys_long)(h - 1), data, n);
}

void ycxx_pal_random_close(ycxx_pal_handle h) {
  if (h == 0 || h == ycxx_random_handle_getrandom) return;
  (void)__ycxx_syscall1(_YCXX_NR_close, (__ycxx_sys_long)(h - 1));
}
