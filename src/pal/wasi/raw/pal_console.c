// libycxx raw WASI preview 1 platform abstraction layer: console layer (raw fd_read and
// fd_fdstat_get for terminal detection). ycxx_pal_write lives in raw/pal.c.
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t buf;
  uint32_t buf_len;
} wasi_iovec_t;

typedef struct {
  uint8_t fs_filetype;
  uint8_t pad0;
  uint16_t fs_flags;
  uint32_t pad1;
  uint64_t fs_rights_base;
  uint64_t fs_rights_inheriting;
} wasi_fdstat_t;

_Static_assert(sizeof(wasi_iovec_t) == 8, "WASI iovec is 8 bytes");
_Static_assert(offsetof(wasi_iovec_t, buf) == 0, "WASI iovec buf offset");
_Static_assert(offsetof(wasi_iovec_t, buf_len) == 4, "WASI iovec buf_len offset");

_Static_assert(sizeof(wasi_fdstat_t) == 24, "WASI fdstat is 24 bytes");
_Static_assert(offsetof(wasi_fdstat_t, fs_filetype) == 0, "WASI fdstat fs_filetype offset");
_Static_assert(offsetof(wasi_fdstat_t, fs_flags) == 2, "WASI fdstat fs_flags offset");
_Static_assert(offsetof(wasi_fdstat_t, fs_rights_base) == 8, "WASI fdstat fs_rights_base offset");
_Static_assert(offsetof(wasi_fdstat_t, fs_rights_inheriting) == 16, "WASI fdstat fs_rights_inheriting offset");

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("fd_read")))
extern uint32_t wasi_fd_read(uint32_t fd, uint32_t iovs, uint32_t iovs_len, uint32_t nread);

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("fd_fdstat_get")))
extern uint32_t wasi_fd_fdstat_get(uint32_t fd, uint32_t stat_out);

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0x100000000ull - a;
}

int ycxx_pal_read(ycxx_pal_handle fd, void* data, ycxx_pal_size n, ycxx_pal_size* got) {
  if (n == 0) {
    *got = 0;
    return 0;
  }
  if ((uint64_t)fd > 0xffffffffull)
    return 8; // WASI EBADF

  static wasi_iovec_t iov;
  static uint32_t nread;
  static unsigned char bounce[4096];

  if (!fits_wasi32((uintptr_t)&iov, sizeof iov) ||
      !fits_wasi32((uintptr_t)&nread, sizeof nread))
    return 21; // WASI EFAULT

  bool bounced = false;
  size_t chunk = 0;
  uint64_t addr = (uint64_t)(uintptr_t)data;
  if (addr <= 0xffffffffull) {
    uint64_t avail = 0x100000000ull - addr;
    uint64_t c = (uint64_t)n;
    if (c > avail)
      c = avail;
    if (c > 0x7fffffffu)
      c = 0x7fffffffu;
    chunk = (size_t)c;
    iov.buf = (uint32_t)addr;
    iov.buf_len = (uint32_t)c;
  } else {
    if (!fits_wasi32((uintptr_t)bounce, sizeof bounce))
      return 21; // WASI EFAULT
    bounced = true;
    chunk = n < sizeof bounce ? n : sizeof bounce;
    iov.buf = (uint32_t)(uintptr_t)bounce;
    iov.buf_len = (uint32_t)chunk;
  }

  nread = 0;
  uint32_t rc;
  do
    rc = wasi_fd_read((uint32_t)fd, (uint32_t)(uintptr_t)&iov, 1u, (uint32_t)(uintptr_t)&nread);
  while (rc == 27u); // WASI EINTR

  if (rc != 0u)
    return (int)rc;

  size_t count = (size_t)nread;
  if (count > chunk)
    count = chunk;
  if (bounced) {
    unsigned char* dst = (unsigned char*)data;
    for (size_t i = 0; i < count; ++i)
      dst[i] = bounce[i];
  }
  *got = (ycxx_pal_size)count;
  return 0;
}

int ycxx_pal_is_terminal(ycxx_pal_handle fd) {
  if ((uint64_t)fd > 0xffffffffull)
    return 0;
  static wasi_fdstat_t st;
  if (!fits_wasi32((uintptr_t)&st, sizeof st))
    return 0;
  uint32_t rc = wasi_fd_fdstat_get((uint32_t)fd, (uint32_t)(uintptr_t)&st);
  // WASI character_device (2) without fd_seek (bit 2) or fd_tell (bit 5) rights.
  const uint64_t seek_tell = (1ull << 2) | (1ull << 5);
  return rc == 0u && st.fs_filetype == 2u && (st.fs_rights_base & seek_tell) == 0ull ? 1 : 0;
}
