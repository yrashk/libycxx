// libycxx WASI preview 1 platform abstraction layer: environment layer (error messages and
// environment encoding). Kept separate so YCXX_HOSTED_LAYERS without 'environment' uses the
// fallbacks in src/pal/fallback/ without duplicate symbols.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

int ycxx_pal_error_message(int ev, char* buf, ycxx_pal_size n) {
  if (n == 0)
    return EINVAL;
  const int saved = errno; // [syserr.general]/2: errno stays unchanged
  char tmp[64];
  int r = strerror_r(ev, buf, n);
  // wasi-libc's strerror_r returns 0 with "Success" for unknown errnos and ERANGE with a valid
  // truncated string when the buffer is too small for a known errno.
  if ((r != 0 && r != ERANGE) ||
      (ev != 0 &&
       (ev < 0 || (n >= 8 ? (r == 0 && strcmp(buf, "Success") == 0)
                          : (strerror_r(ev, tmp, sizeof tmp) == 0 && strcmp(tmp, "Success") == 0))))) {
    snprintf(buf, n, "Unknown error %d", ev);
  } else {
    buf[n - 1] = '\0';
  }
  errno = saved;
  return 0;
}

int ycxx_pal_environment_encoding(char* buf, ycxx_pal_size n) {
  if (n == 0)
    return EINVAL;
  static const char utf8[] = "UTF-8";
  ycxx_pal_size len = sizeof utf8 - 1;
  if (len >= n)
    len = n - 1;
  if (len)
    memcpy(buf, utf8, len);
  buf[len] = '\0';
  return 0;
}
