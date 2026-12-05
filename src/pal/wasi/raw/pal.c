// libycxx raw WASI preview 1 platform abstraction layer: abort layer, single-threaded flag, and
// raw fd_write / proc_exit calls with zero C library dependency.
// Per DECISIONS §18, 'abort' (always selected) and 'console' share ycxx_pal_write.
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t buf;
  uint32_t buf_len;
} wasi_ciovec_t;

_Static_assert(sizeof(wasi_ciovec_t) == 8, "WASI ciovec is 8 bytes");
_Static_assert(offsetof(wasi_ciovec_t, buf) == 0, "WASI ciovec buf offset");
_Static_assert(offsetof(wasi_ciovec_t, buf_len) == 4, "WASI ciovec buf_len offset");

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("fd_write")))
extern uint32_t wasi_fd_write(uint32_t fd, uint32_t iovs, uint32_t iovs_len, uint32_t nwritten);

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("proc_exit")))
_Noreturn extern void wasi_proc_exit(uint32_t rval);

// Single-threaded WASI preview 1: the process always has one thread of execution.
static const char ycxx_pal_always_single_threaded = 1;
const char* const ycxx_pal_single_threaded = &ycxx_pal_always_single_threaded;

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0x100000000ull - a;
}

static void write_all_stderr(const char* p, ycxx_pal_size n) {
  while (n != 0) {
    ycxx_pal_size written = 0;
    if (ycxx_pal_write(ycxx_pal_stderr, p, n, &written) != 0 || written == 0)
      break;
    p += written;
    n -= written;
  }
}

void ycxx_pal_abort(const char* msg) {
  if (msg != NULL) {
    ycxx_pal_size len = 0;
    while (msg[len] != '\0')
      ++len;
    write_all_stderr(msg, len);
    write_all_stderr("\n", 1);
  }
  __builtin_trap();
}

void ycxx_pal_exit(int status) {
  wasi_proc_exit((uint32_t)status);
  __builtin_trap();
}

int ycxx_pal_write(ycxx_pal_handle fd, const void* data, ycxx_pal_size n, ycxx_pal_size* written) {
  if (n == 0) {
    *written = 0;
    return 0;
  }
  if ((uint64_t)fd > 0xffffffffull)
    return 8; // WASI EBADF

  static wasi_ciovec_t ciov;
  static uint32_t nwritten;
  static unsigned char bounce[4096];

  if (!fits_wasi32((uintptr_t)&ciov, sizeof ciov) ||
      !fits_wasi32((uintptr_t)&nwritten, sizeof nwritten))
    return 21; // WASI EFAULT

  uint64_t addr = (uint64_t)(uintptr_t)data;
  if (addr <= 0xffffffffull) {
    uint64_t avail = 0x100000000ull - addr;
    uint64_t chunk = (uint64_t)n;
    if (chunk > avail)
      chunk = avail;
    if (chunk > 0x7fffffffu)
      chunk = 0x7fffffffu;
    ciov.buf = (uint32_t)addr;
    ciov.buf_len = (uint32_t)chunk;
  } else {
    if (!fits_wasi32((uintptr_t)bounce, sizeof bounce))
      return 21; // WASI EFAULT
    size_t chunk = n < sizeof bounce ? n : sizeof bounce;
    const unsigned char* src = (const unsigned char*)data;
    for (size_t i = 0; i < chunk; ++i)
      bounce[i] = src[i];
    ciov.buf = (uint32_t)(uintptr_t)bounce;
    ciov.buf_len = (uint32_t)chunk;
  }

  nwritten = 0;
  uint32_t rc;
  do
    rc = wasi_fd_write((uint32_t)fd, (uint32_t)(uintptr_t)&ciov, 1u, (uint32_t)(uintptr_t)&nwritten);
  while (rc == 27u); // WASI EINTR

  if (rc != 0u)
    return (int)rc;
  *written = (ycxx_pal_size)nwritten;
  return 0;
}
