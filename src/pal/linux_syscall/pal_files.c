/* libycxx direct-syscall Linux PAL: file operations (layer 'files'). */
#include "syscall.h"

int ycxx_pal_file_open(const char* name, int flags, ycxx_pal_handle* h) {
  if (!name || !h) return _YCXX_EINVAL;
  int r = (flags & ycxx_pal_file_read_access) != 0;
  int w = (flags & ycxx_pal_file_write_access) != 0;
  int oflags = _YCXX_O_CLOEXEC;
  if (r && w) oflags |= _YCXX_O_RDWR;
  else if (w) oflags |= _YCXX_O_WRONLY;
  else if (r) oflags |= _YCXX_O_RDONLY;
  else return _YCXX_EINVAL;

  if (flags & ycxx_pal_file_append) oflags |= _YCXX_O_APPEND;
  if (flags & ycxx_pal_file_create) oflags |= _YCXX_O_CREAT;
  if (flags & ycxx_pal_file_truncate) oflags |= _YCXX_O_TRUNC;
  if (flags & ycxx_pal_file_exclusive) oflags |= _YCXX_O_EXCL;

  for (;;) {
    __ycxx_sys_long fd = __ycxx_syscall4(_YCXX_NR_openat, _YCXX_AT_FDCWD, (__ycxx_sys_long)name, oflags, 0666);
    int err = __ycxx_sys_err(fd);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    *h = (ycxx_pal_handle)(fd + 1);
    return 0;
  }
}

int ycxx_pal_file_close(ycxx_pal_handle h) {
  if (h == 0) return _YCXX_EBADF;
  __ycxx_sys_long r = __ycxx_syscall1(_YCXX_NR_close, (__ycxx_sys_long)(h - 1));
  return __ycxx_sys_err(r);
}

int ycxx_pal_file_read(ycxx_pal_handle h, void* data, ycxx_pal_size n, ycxx_pal_size* got) {
  if (h == 0) return _YCXX_EBADF;
  return ycxx_pal_read(h - 1, data, n, got);
}

int ycxx_pal_file_write(ycxx_pal_handle h, const void* data, ycxx_pal_size n, ycxx_pal_size* written) {
  if (h == 0) return _YCXX_EBADF;
  return ycxx_pal_write(h - 1, data, n, written);
}

int ycxx_pal_file_seek(ycxx_pal_handle h, ycxx_pal_i64 off, int whence, ycxx_pal_i64* pos) {
  if (h == 0) return _YCXX_EBADF;
  if (whence < 0 || whence > 2) return _YCXX_EINVAL;
  __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_lseek, (__ycxx_sys_long)(h - 1), (__ycxx_sys_long)off, (__ycxx_sys_long)whence);
  int err = __ycxx_sys_err(r);
  if (err != 0) return err;
  if (pos) *pos = (ycxx_pal_i64)r;
  return 0;
}

int ycxx_pal_file_flush(ycxx_pal_handle h) {
  if (h == 0) return _YCXX_EBADF;
  for (;;) {
    __ycxx_sys_long r = __ycxx_syscall1(_YCXX_NR_fsync, (__ycxx_sys_long)(h - 1));
    int err = __ycxx_sys_err(r);
    if (err == _YCXX_EINTR) continue;
    /* Pipes/character devices return EINVAL/EROFS on fsync; treat as flushed. */
    if (err == _YCXX_EINVAL || err == _YCXX_EROFS) return 0;
    return err;
  }
}
