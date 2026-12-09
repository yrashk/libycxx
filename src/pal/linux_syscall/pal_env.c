/* libycxx direct-syscall Linux PAL: error messages and environment encoding (layer 'environment'). */
#include "syscall.h"

static void copy_truncated(const char* src, char* dst, ycxx_pal_size n) {
  if (!dst || n == 0) return;
  ycxx_pal_size i = 0;
  while (i + 1 < n && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static const char* linux_errno_text(int ev) {
  switch (ev) {
    case 0: return "Success";
    case _YCXX_EPERM: return "Operation not permitted";
    case _YCXX_ENOENT: return "No such file or directory";
    case _YCXX_ESRCH: return "No such process";
    case _YCXX_EINTR: return "Interrupted system call";
    case _YCXX_EIO: return "Input/output error";
    case _YCXX_EBADF: return "Bad file descriptor";
    case _YCXX_EAGAIN: return "Resource temporarily unavailable";
    case _YCXX_ENOMEM: return "Cannot allocate memory";
    case _YCXX_EACCES: return "Permission denied";
    case _YCXX_EFAULT: return "Bad address";
    case _YCXX_EBUSY: return "Device or resource busy";
    case _YCXX_EEXIST: return "File exists";
    case _YCXX_ENODEV: return "No such device";
    case _YCXX_ENOTDIR: return "Not a directory";
    case _YCXX_EISDIR: return "Is a directory";
    case _YCXX_EINVAL: return "Invalid argument";
    case _YCXX_EMFILE: return "Too many open files";
    case _YCXX_ENOSPC: return "No space left on device";
    case _YCXX_ESPIPE: return "Illegal seek";
    case _YCXX_EROFS: return "Read-only file system";
    case _YCXX_EPIPE: return "Broken pipe";
    case _YCXX_ERANGE: return "Numerical result out of range";
    case _YCXX_EDEADLK: return "Resource deadlock avoided";
    case _YCXX_ENAMETOOLONG: return "File name too long";
    case _YCXX_ENOSYS: return "Function not implemented";
    case _YCXX_ENOTEMPTY: return "Directory not empty";
    case _YCXX_ETIMEDOUT: return "Connection timed out";
    default: return 0;
  }
}

int ycxx_pal_error_message(int ev, char* buf, ycxx_pal_size n) {
  const char* msg = linux_errno_text(ev);
  if (msg) {
    copy_truncated(msg, buf, n);
    return 0;
  }
  /* Format "Unknown error <N>" without C stdio. */
  char tmp[48];
  const char* prefix = "Unknown error ";
  ycxx_pal_size pos = 0;
  while (prefix[pos] != '\0') {
    tmp[pos] = prefix[pos];
    ++pos;
  }
  unsigned int u;
  if (ev < 0) {
    tmp[pos++] = '-';
    u = (unsigned int)(-(ev + 1)) + 1u;
  } else {
    u = (unsigned int)ev;
  }
  char digits[16];
  ycxx_pal_size d = 0;
  do {
    digits[d++] = (char)('0' + (u % 10u));
    u /= 10u;
  } while (u != 0);
  while (d > 0) tmp[pos++] = digits[--d];
  tmp[pos] = '\0';
  copy_truncated(tmp, buf, n);
  return 0;
}

int ycxx_pal_environment_encoding(char* buf, ycxx_pal_size n) {
  copy_truncated("UTF-8", buf, n);
  return 0;
}
