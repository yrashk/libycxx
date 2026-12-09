/* libycxx direct-syscall Linux PAL: debugger presence and read-only file mapping (layer 'debug'). */
#include "syscall.h"

int ycxx_pal_debugger_present(void) {
  __ycxx_sys_long fd = __ycxx_syscall4(_YCXX_NR_openat, _YCXX_AT_FDCWD, (__ycxx_sys_long)"/proc/self/status",
                                   _YCXX_O_RDONLY | _YCXX_O_CLOEXEC, 0);
  if (__ycxx_sys_err(fd) != 0) return 0;

  char buf[4096];
  ycxx_pal_size total = 0;
  while (total < sizeof(buf)) {
    __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_read, fd, (__ycxx_sys_long)(buf + total),
                                    (__ycxx_sys_long)(sizeof(buf) - total));
    if (r == -_YCXX_EINTR) continue;
    if (r <= 0) break;
    total += (ycxx_pal_size)r;
  }
  (void)__ycxx_syscall1(_YCXX_NR_close, fd);

  const char* key = "TracerPid:";
  const ycxx_pal_size klen = 10;
  for (ycxx_pal_size i = 0; i + klen < total; ++i) {
    if (i > 0 && buf[i - 1] != '\n') continue;
    ycxx_pal_size j = 0;
    while (j < klen && buf[i + j] == key[j]) ++j;
    if (j != klen) continue;
    ycxx_pal_size p = i + klen;
    while (p < total && (buf[p] == ' ' || buf[p] == '\t')) ++p;
    long pid = 0;
    while (p < total && buf[p] >= '0' && buf[p] <= '9') {
      pid = pid * 10 + (buf[p] - '0');
      ++p;
    }
    return pid > 0 ? 1 : 0;
  }
  return 0;
}

int ycxx_pal_object_of(ycxx_pal_handle pc, char* path, ycxx_pal_size n, ycxx_pal_handle* bias) {
  (void)pc;
  if (path && n > 0) path[0] = '\0';
  if (bias) *bias = 0;
  return _YCXX_ENOSYS;
}

int ycxx_pal_dynamic_symbol(ycxx_pal_handle pc, const char** name, ycxx_pal_handle* start) {
  (void)pc;
  if (name) *name = 0;
  if (start) *start = 0;
  return _YCXX_ENOSYS;
}

int ycxx_pal_map_file(const char* path, const void** data, ycxx_pal_size* size) {
  if (!path || !data || !size) return _YCXX_EINVAL;
  *data = 0;
  *size = 0;
  __ycxx_sys_long fd = __ycxx_syscall4(_YCXX_NR_openat, _YCXX_AT_FDCWD, (__ycxx_sys_long)path,
                                   _YCXX_O_RDONLY | _YCXX_O_CLOEXEC, 0);
  int err = __ycxx_sys_err(fd);
  if (err != 0) return err;

  __ycxx_sys_long end = __ycxx_syscall3(_YCXX_NR_lseek, fd, 0, 2);
  err = __ycxx_sys_err(end);
  if (err != 0) {
    (void)__ycxx_syscall1(_YCXX_NR_close, fd);
    return err;
  }
  if (end <= 0) {
    (void)__ycxx_syscall1(_YCXX_NR_close, fd);
    return 0;
  }
  __ycxx_sys_long mapped = __ycxx_syscall6(_YCXX_NR_mmap, 0, end, _YCXX_PROT_READ, _YCXX_MAP_PRIVATE, fd, 0);
  (void)__ycxx_syscall1(_YCXX_NR_close, fd);
  err = __ycxx_sys_err(mapped);
  if (err != 0) return err;
  *data = (const void*)mapped;
  *size = (ycxx_pal_size)end;
  return 0;
}

void ycxx_pal_unmap_file(const void* data, ycxx_pal_size size) {
  if (!data || size == 0) return;
  (void)__ycxx_syscall2(_YCXX_NR_munmap, (__ycxx_sys_long)data, (__ycxx_sys_long)size);
}
