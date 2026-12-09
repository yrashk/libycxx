/* libycxx direct-syscall Linux PAL: process termination, console I/O, single-threaded hint. */
#include "syscall.h"

/* Single-threaded hint flag (pal.h): defaults to 1 until a second thread is created. */
[[__gnu__::__visibility__("hidden")]] char ycxx_linux_single_threaded_flag = 1;
const char* const ycxx_pal_single_threaded = &ycxx_linux_single_threaded_flag;

void ycxx_pal_exit(int status) {
  for (;;) {
    __ycxx_syscall1(_YCXX_NR_exit_group, (__ycxx_sys_long)status);
  }
}

void ycxx_pal_abort(const char* msg) {
  if (msg && msg[0] != '\0') {
    ycxx_pal_size len = __ycxx_str_len(msg);
    ycxx_pal_size off = 0;
    while (off < len) {
      __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_write, (__ycxx_sys_long)ycxx_pal_stderr,
                                      (__ycxx_sys_long)(msg + off), (__ycxx_sys_long)(len - off));
      if (r <= 0) {
        if (r == -_YCXX_EINTR) continue;
        break;
      }
      off += (ycxx_pal_size)r;
    }
    if (msg[len - 1] != '\n') {
      char nl = '\n';
      (void)__ycxx_syscall3(_YCXX_NR_write, (__ycxx_sys_long)ycxx_pal_stderr, (__ycxx_sys_long)&nl, 1);
    }
  }
  __ycxx_sys_long pid = __ycxx_syscall0(_YCXX_NR_getpid);
  __ycxx_sys_long tid = __ycxx_syscall0(_YCXX_NR_gettid);
  (void)__ycxx_syscall3(_YCXX_NR_tgkill, pid, tid, _YCXX_SIGABRT);
  __builtin_trap();
}

int ycxx_pal_write(ycxx_pal_handle fd, const void* data, ycxx_pal_size n, ycxx_pal_size* written) {
  if (written) *written = 0;
  if (n == 0) return 0;
  for (;;) {
    __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_write, (__ycxx_sys_long)fd, (__ycxx_sys_long)data, (__ycxx_sys_long)n);
    int err = __ycxx_sys_err(r);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    if (written) *written = (ycxx_pal_size)r;
    return 0;
  }
}

int ycxx_pal_read(ycxx_pal_handle fd, void* data, ycxx_pal_size n, ycxx_pal_size* got) {
  if (got) *got = 0;
  if (n == 0) return 0;
  for (;;) {
    __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_read, (__ycxx_sys_long)fd, (__ycxx_sys_long)data, (__ycxx_sys_long)n);
    int err = __ycxx_sys_err(r);
    if (err == _YCXX_EINTR) continue;
    if (err != 0) return err;
    if (got) *got = (ycxx_pal_size)r;
    return 0;
  }
}

int ycxx_pal_is_terminal(ycxx_pal_handle fd) {
  /* Kernel struct termios is at most 64 bytes on x86_64/aarch64; 128 bytes gives ample margin. */
  unsigned char termios_buf[128];
  __ycxx_sys_long r = __ycxx_syscall3(_YCXX_NR_ioctl, (__ycxx_sys_long)fd, _YCXX_TCGETS, (__ycxx_sys_long)termios_buf);
  return __ycxx_sys_err(r) == 0 ? 1 : 0;
}
