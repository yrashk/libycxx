// libycxx WASI preview 1 platform abstraction layer: random layer (DECISIONS §18).
// Compiled only when 'random' is in YCXX_HOSTED_LAYERS.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <errno.h>
#include <string.h>
#include <sys/random.h>

int ycxx_pal_random(void* data, ycxx_pal_size n) {
  unsigned char* p = (unsigned char*)data;
  while (n) {
    ycxx_pal_size chunk = n > 256 ? 256 : n;
    if (getentropy(p, chunk) != 0)
      return errno != 0 ? errno : EIO;
    p += chunk;
    n -= chunk;
  }
  return 0;
}

int ycxx_pal_random_open(const char* token, ycxx_pal_size len, ycxx_pal_handle* h) {
  if ((len == 7 && memcmp(token, "default", 7) == 0) || (len == 9 && memcmp(token, "getrandom", 9) == 0)) {
    *h = 0;
    return 0;
  }
  return EINVAL;
}

int ycxx_pal_random_read(ycxx_pal_handle h, void* data, ycxx_pal_size n) {
  if (h != 0)
    return EINVAL;
  return ycxx_pal_random(data, n);
}

void ycxx_pal_random_close(ycxx_pal_handle h) { (void)h; }
