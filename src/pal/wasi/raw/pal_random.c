// libycxx raw WASI preview 1 platform abstraction layer: random layer (random_get).
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("random_get")))
extern uint32_t wasi_random_get(uint32_t buf, uint32_t buf_len);

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0x100000000ull - a;
}

static bool token_eq(const char* token, ycxx_pal_size len, const char* lit, ycxx_pal_size lit_len) {
  if (len != lit_len)
    return false;
  for (ycxx_pal_size i = 0; i < len; ++i)
    if (token[i] != lit[i])
      return false;
  return true;
}

int ycxx_pal_random(void* data, ycxx_pal_size n) {
  if (n == 0)
    return 0;

  static unsigned char bounce[4096];
  unsigned char* dst = (unsigned char*)data;

  while (n > 0) {
    uint64_t addr = (uint64_t)(uintptr_t)dst;
    if (addr <= 0xffffffffull) {
      uint64_t avail = 0x100000000ull - addr;
      uint64_t chunk = (uint64_t)n;
      if (chunk > avail)
        chunk = avail;
      if (chunk > 0x7fffffffu)
        chunk = 0x7fffffffu;
      uint32_t rc = wasi_random_get((uint32_t)addr, (uint32_t)chunk);
      if (rc != 0u)
        return (int)rc;
      dst += (size_t)chunk;
      n -= (size_t)chunk;
    } else {
      if (!fits_wasi32((uintptr_t)bounce, sizeof bounce))
        return 21; // WASI EFAULT
      size_t chunk = n < sizeof bounce ? n : sizeof bounce;
      uint32_t rc = wasi_random_get((uint32_t)(uintptr_t)bounce, (uint32_t)chunk);
      if (rc != 0u)
        return (int)rc;
      for (size_t i = 0; i < chunk; ++i)
        dst[i] = bounce[i];
      dst += chunk;
      n -= chunk;
    }
  }
  return 0;
}

int ycxx_pal_random_open(const char* token, ycxx_pal_size len, ycxx_pal_handle* h) {
  if (token_eq(token, len, "default", 7) || token_eq(token, len, "getrandom", 9)) {
    *h = 0;
    return 0;
  }
  return 28; // WASI EINVAL
}

int ycxx_pal_random_read(ycxx_pal_handle h, void* data, ycxx_pal_size n) {
  if (h != 0)
    return 28; // WASI EINVAL
  return ycxx_pal_random(data, n);
}

void ycxx_pal_random_close(ycxx_pal_handle h) { (void)h; }
