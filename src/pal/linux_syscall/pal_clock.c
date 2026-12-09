/* libycxx direct-syscall Linux PAL: clocks. */
#include "syscall.h"

int ycxx_pal_clock_now(int clock, ycxx_pal_i64* sec, ycxx_pal_i64* nsec) {
  __ycxx_sys_long clk_id;
  if (clock == ycxx_pal_clock_realtime) clk_id = _YCXX_CLOCK_REALTIME;
  else if (clock == ycxx_pal_clock_monotonic) clk_id = _YCXX_CLOCK_MONOTONIC;
  else return _YCXX_EINVAL;

  struct __ycxx_linux_timespec ts;
  __ycxx_sys_long r = __ycxx_syscall2(_YCXX_NR_clock_gettime, clk_id, (__ycxx_sys_long)&ts);
  int err = __ycxx_sys_err(r);
  if (err != 0) return err;
  if (sec) *sec = ts.__tv_sec;
  if (nsec) *nsec = ts.__tv_nsec;
  return 0;
}
