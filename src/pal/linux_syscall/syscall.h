/* libycxx direct-syscall Linux PAL: architecture syscall wrappers and kernel ABI constants.
 *
 * Clean-room implementation against the Linux kernel syscall ABI (x86_64 and aarch64).
 * Uses zero C library headers. All header identifiers are reserved (DECISIONS §2).
 */
#ifndef _YCXX_LINUX_SYSCALL_H
#define _YCXX_LINUX_SYSCALL_H

#include <ycxx/pal.h>

typedef long __ycxx_sys_long;
typedef unsigned long __ycxx_sys_ulong;

#if defined(__x86_64__)
enum {
  _YCXX_NR_read = 0,
  _YCXX_NR_write = 1,
  _YCXX_NR_close = 3,
  _YCXX_NR_lseek = 8,
  _YCXX_NR_mmap = 9,
  _YCXX_NR_munmap = 11,
  _YCXX_NR_ioctl = 16,
  _YCXX_NR_sched_yield = 24,
  _YCXX_NR_getpid = 39,
  _YCXX_NR_clone = 56,
  _YCXX_NR_exit = 60,
  _YCXX_NR_fsync = 74,
  _YCXX_NR_prctl = 157,
  _YCXX_NR_arch_prctl = 158,
  _YCXX_NR_gettid = 186,
  _YCXX_NR_futex = 202,
  _YCXX_NR_sched_getaffinity = 204,
  _YCXX_NR_clock_gettime = 228,
  _YCXX_NR_clock_nanosleep = 230,
  _YCXX_NR_exit_group = 231,
  _YCXX_NR_tgkill = 234,
  _YCXX_NR_openat = 257,
  _YCXX_NR_getrandom = 318
};

static inline __ycxx_sys_long __ycxx_syscall0(__ycxx_sys_long __n) {
  __ycxx_sys_long __ret;
  __asm__ volatile("syscall" : "=a"(__ret) : "a"(__n) : "rcx", "r11", "memory");
  return __ret;
}

static inline __ycxx_sys_long __ycxx_syscall1(__ycxx_sys_long __n, __ycxx_sys_long __a1) {
  __ycxx_sys_long __ret;
  __asm__ volatile("syscall" : "=a"(__ret) : "a"(__n), "D"(__a1) : "rcx", "r11", "memory");
  return __ret;
}

static inline __ycxx_sys_long __ycxx_syscall2(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2) {
  __ycxx_sys_long __ret;
  __asm__ volatile("syscall" : "=a"(__ret) : "a"(__n), "D"(__a1), "S"(__a2) : "rcx", "r11", "memory");
  return __ret;
}

static inline __ycxx_sys_long __ycxx_syscall3(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3) {
  __ycxx_sys_long __ret;
  __asm__ volatile("syscall" : "=a"(__ret) : "a"(__n), "D"(__a1), "S"(__a2), "d"(__a3) : "rcx", "r11", "memory");
  return __ret;
}

static inline __ycxx_sys_long __ycxx_syscall4(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3, __ycxx_sys_long __a4) {
  __ycxx_sys_long __ret;
  register __ycxx_sys_long __r10 __asm__("r10") = __a4;
  __asm__ volatile("syscall"
                   : "=a"(__ret)
                   : "a"(__n), "D"(__a1), "S"(__a2), "d"(__a3), "r"(__r10)
                   : "rcx", "r11", "memory");
  return __ret;
}

static inline __ycxx_sys_long __ycxx_syscall6(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3, __ycxx_sys_long __a4, __ycxx_sys_long __a5,
                                              __ycxx_sys_long __a6) {
  __ycxx_sys_long __ret;
  register __ycxx_sys_long __r10 __asm__("r10") = __a4;
  register __ycxx_sys_long __r8 __asm__("r8") = __a5;
  register __ycxx_sys_long __r9 __asm__("r9") = __a6;
  __asm__ volatile("syscall"
                   : "=a"(__ret)
                   : "a"(__n), "D"(__a1), "S"(__a2), "d"(__a3), "r"(__r10), "r"(__r8), "r"(__r9)
                   : "rcx", "r11", "memory");
  return __ret;
}

#elif defined(__aarch64__)
enum {
  _YCXX_NR_ioctl = 29,
  _YCXX_NR_openat = 56,
  _YCXX_NR_close = 57,
  _YCXX_NR_lseek = 62,
  _YCXX_NR_read = 63,
  _YCXX_NR_write = 64,
  _YCXX_NR_fsync = 82,
  _YCXX_NR_exit = 93,
  _YCXX_NR_exit_group = 94,
  _YCXX_NR_futex = 98,
  _YCXX_NR_clock_gettime = 113,
  _YCXX_NR_clock_nanosleep = 115,
  _YCXX_NR_sched_getaffinity = 123,
  _YCXX_NR_sched_yield = 124,
  _YCXX_NR_tgkill = 131,
  _YCXX_NR_prctl = 167,
  _YCXX_NR_getpid = 172,
  _YCXX_NR_gettid = 178,
  _YCXX_NR_munmap = 215,
  _YCXX_NR_clone = 220,
  _YCXX_NR_mmap = 222,
  _YCXX_NR_getrandom = 278
};

static inline __ycxx_sys_long __ycxx_syscall0(__ycxx_sys_long __n) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0");
  __asm__ volatile("svc #0" : "=r"(__x0) : "r"(__x8) : "memory", "cc");
  return __x0;
}

static inline __ycxx_sys_long __ycxx_syscall1(__ycxx_sys_long __n, __ycxx_sys_long __a1) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0") = __a1;
  __asm__ volatile("svc #0" : "+r"(__x0) : "r"(__x8) : "memory", "cc");
  return __x0;
}

static inline __ycxx_sys_long __ycxx_syscall2(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0") = __a1;
  register __ycxx_sys_long __x1 __asm__("x1") = __a2;
  __asm__ volatile("svc #0" : "+r"(__x0) : "r"(__x8), "r"(__x1) : "memory", "cc");
  return __x0;
}

static inline __ycxx_sys_long __ycxx_syscall3(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0") = __a1;
  register __ycxx_sys_long __x1 __asm__("x1") = __a2;
  register __ycxx_sys_long __x2 __asm__("x2") = __a3;
  __asm__ volatile("svc #0" : "+r"(__x0) : "r"(__x8), "r"(__x1), "r"(__x2) : "memory", "cc");
  return __x0;
}

static inline __ycxx_sys_long __ycxx_syscall4(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3, __ycxx_sys_long __a4) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0") = __a1;
  register __ycxx_sys_long __x1 __asm__("x1") = __a2;
  register __ycxx_sys_long __x2 __asm__("x2") = __a3;
  register __ycxx_sys_long __x3 __asm__("x3") = __a4;
  __asm__ volatile("svc #0" : "+r"(__x0) : "r"(__x8), "r"(__x1), "r"(__x2), "r"(__x3) : "memory", "cc");
  return __x0;
}

static inline __ycxx_sys_long __ycxx_syscall6(__ycxx_sys_long __n, __ycxx_sys_long __a1, __ycxx_sys_long __a2,
                                              __ycxx_sys_long __a3, __ycxx_sys_long __a4, __ycxx_sys_long __a5,
                                              __ycxx_sys_long __a6) {
  register __ycxx_sys_long __x8 __asm__("x8") = __n;
  register __ycxx_sys_long __x0 __asm__("x0") = __a1;
  register __ycxx_sys_long __x1 __asm__("x1") = __a2;
  register __ycxx_sys_long __x2 __asm__("x2") = __a3;
  register __ycxx_sys_long __x3 __asm__("x3") = __a4;
  register __ycxx_sys_long __x4 __asm__("x4") = __a5;
  register __ycxx_sys_long __x5 __asm__("x5") = __a6;
  __asm__ volatile("svc #0"
                   : "+r"(__x0)
                   : "r"(__x8), "r"(__x1), "r"(__x2), "r"(__x3), "r"(__x4), "r"(__x5)
                   : "memory", "cc");
  return __x0;
}
#else
#  error "YCXX_PAL=linux_syscall currently supports x86_64 and aarch64 Linux"
#endif

/* Linux errno values (identical on x86_64 & aarch64). */
enum {
  _YCXX_EPERM = 1,
  _YCXX_ENOENT = 2,
  _YCXX_ESRCH = 3,
  _YCXX_EINTR = 4,
  _YCXX_EIO = 5,
  _YCXX_EBADF = 9,
  _YCXX_EAGAIN = 11,
  _YCXX_ENOMEM = 12,
  _YCXX_EACCES = 13,
  _YCXX_EFAULT = 14,
  _YCXX_EBUSY = 16,
  _YCXX_EEXIST = 17,
  _YCXX_ENODEV = 19,
  _YCXX_ENOTDIR = 20,
  _YCXX_EISDIR = 21,
  _YCXX_EINVAL = 22,
  _YCXX_EMFILE = 24,
  _YCXX_ENOSPC = 28,
  _YCXX_ESPIPE = 29,
  _YCXX_EROFS = 30,
  _YCXX_EPIPE = 32,
  _YCXX_ERANGE = 34,
  _YCXX_EDEADLK = 35,
  _YCXX_ENAMETOOLONG = 36,
  _YCXX_ENOSYS = 38,
  _YCXX_ENOTEMPTY = 39,
  _YCXX_ETIMEDOUT = 110
};

/* Linux open/mmap/clock/futex/signal/ioctl constants (identical on x86_64 & aarch64). */
enum {
  _YCXX_AT_FDCWD = -100,
  _YCXX_O_RDONLY = 0,
  _YCXX_O_WRONLY = 1,
  _YCXX_O_RDWR = 2,
  _YCXX_O_CREAT = 0100,
  _YCXX_O_EXCL = 0200,
  _YCXX_O_TRUNC = 01000,
  _YCXX_O_APPEND = 02000,
  _YCXX_O_CLOEXEC = 02000000,

  _YCXX_PROT_READ = 1,
  _YCXX_PROT_WRITE = 2,
  _YCXX_MAP_PRIVATE = 0x02,
  _YCXX_MAP_ANONYMOUS = 0x20,

  _YCXX_CLOCK_REALTIME = 0,
  _YCXX_CLOCK_MONOTONIC = 1,
  _YCXX_TIMER_ABSTIME = 1,

  _YCXX_FUTEX_WAIT = 0,
  _YCXX_FUTEX_WAKE = 1,
  _YCXX_FUTEX_WAIT_BITSET = 9,
  _YCXX_FUTEX_PRIVATE_FLAG = 128,
  _YCXX_FUTEX_CLOCK_REALTIME = 256,
  _YCXX_FUTEX_BITSET_MATCH_ANY = -1,

  _YCXX_TCGETS = 0x5401,
  _YCXX_SIGABRT = 6,
  _YCXX_PR_SET_NAME = 15
};

struct __ycxx_linux_timespec {
  ycxx_pal_i64 __tv_sec;
  ycxx_pal_i64 __tv_nsec;
};

static inline int __ycxx_sys_err(__ycxx_sys_long __r) {
  if (__r < 0 && __r >= -4095) return (int)(-__r);
  return 0;
}

static inline ycxx_pal_size __ycxx_str_len(const char* __s) {
  ycxx_pal_size __n = 0;
  if (!__s) return 0;
  while (__s[__n] != '\0') ++__n;
  return __n;
}

static inline int __ycxx_str_eq_n(const char* __a, ycxx_pal_size __n, const char* __b) {
  ycxx_pal_size __i = 0;
  for (; __i < __n; ++__i) {
    if (__b[__i] == '\0' || __a[__i] != __b[__i]) return 0;
  }
  return __b[__n] == '\0';
}

#endif /* _YCXX_LINUX_SYSCALL_H */
