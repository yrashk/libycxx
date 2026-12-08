// libycxx WASI preview 1 platform abstraction layer: clock layer (DECISIONS §18).
// Compiled only when 'clock' is in YCXX_HOSTED_LAYERS.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <time.h>

int ycxx_pal_clock_now(int clock, ycxx_pal_i64* sec, ycxx_pal_i64* nsec) {
  struct timespec ts;
  if (clock_gettime(clock == ycxx_pal_clock_monotonic ? CLOCK_MONOTONIC : CLOCK_REALTIME, &ts) != 0)
    return errno != 0 ? errno : EINVAL;
  *sec = (ycxx_pal_i64)ts.tv_sec;
  *nsec = (ycxx_pal_i64)ts.tv_nsec;
  return 0;
}
