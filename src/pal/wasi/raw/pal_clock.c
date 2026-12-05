// libycxx raw WASI preview 1 platform abstraction layer: clock layer (clock_time_get).
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("clock_time_get")))
extern uint32_t wasi_clock_time_get(uint32_t id, uint64_t precision, uint32_t time_out);

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0x100000000ull - a;
}

int ycxx_pal_clock_now(int clock, ycxx_pal_i64* sec, ycxx_pal_i64* nsec) {
  static uint64_t ns;
  if (!fits_wasi32((uintptr_t)&ns, sizeof ns))
    return 21; // WASI EFAULT
  uint32_t id = (clock == ycxx_pal_clock_monotonic) ? 1u : 0u;
  uint32_t rc = wasi_clock_time_get(id, 0ull, (uint32_t)(uintptr_t)&ns);
  if (rc != 0u)
    return (int)rc;
  *sec = (ycxx_pal_i64)(ns / 1000000000ull);
  *nsec = (ycxx_pal_i64)(ns % 1000000000ull);
  return 0;
}
