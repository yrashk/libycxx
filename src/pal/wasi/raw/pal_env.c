// libycxx raw WASI preview 1 platform abstraction layer: environment layer (WASI errno 0..76
// descriptions and UTF-8 environment encoding).
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("environ_sizes_get")))
extern uint32_t wasi_environ_sizes_get(uint32_t environ_count_out, uint32_t environ_buf_size_out);

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("environ_get")))
extern uint32_t wasi_environ_get(uint32_t environ_out, uint32_t environ_buf_out);

__attribute__((__weak__, __visibility__("hidden")))
extern void* ycxx_pal_allocate(ycxx_pal_size size, ycxx_pal_size align);

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0xffffffffull - a;
}

static bool env_loaded = false;
static size_t env_count = 0;
static char** env_ptrs = NULL;

static void load_wasi_env(void) {
  static uint32_t wasi_count;
  static uint32_t wasi_buf_size;
  static uint32_t static_env32[128];
  static char* static_envp[129];
  static char static_envbuf[8192];

  env_loaded = true;
  env_count = 0;
  env_ptrs = static_envp;
  static_envp[0] = NULL;

  if (!fits_wasi32((uintptr_t)&wasi_count, sizeof wasi_count) ||
      !fits_wasi32((uintptr_t)&wasi_buf_size, sizeof wasi_buf_size))
    return;

  if (wasi_environ_sizes_get((uint32_t)(uintptr_t)&wasi_count,
                             (uint32_t)(uintptr_t)&wasi_buf_size) != 0u)
    return;

  if (wasi_count == 0u || wasi_count > 0x7fffffffu)
    return;

  uint32_t* env32 = NULL;
  char** envp = NULL;
  char* envbuf = NULL;

  if (wasi_count <= 128u && wasi_buf_size <= sizeof static_envbuf) {
    env32 = static_env32;
    envp = static_envp;
    envbuf = static_envbuf;
  } else {
    size_t count = (size_t)wasi_count;
    size_t buf_sz = wasi_buf_size == 0u ? 1u : (size_t)wasi_buf_size;
    if (count > ((size_t)-1 / sizeof(char*)) - 1u ||
        count > (size_t)-1 / sizeof(uint32_t))
      return;
    size_t envp_bytes = (count + 1u) * sizeof(char*);
    size_t env32_bytes = count * sizeof(uint32_t);
    if (ycxx_pal_allocate != NULL) {
      env32 = (uint32_t*)ycxx_pal_allocate(env32_bytes, _Alignof(uint32_t));
      envbuf = (char*)ycxx_pal_allocate(buf_sz, 1u);
      envp = (char**)ycxx_pal_allocate(envp_bytes, _Alignof(char*));
      if (env32 == NULL || envbuf == NULL || envp == NULL)
        return;
    } else {
      if (envp_bytes > (size_t)-1 - env32_bytes)
        return;
      size_t meta_bytes = envp_bytes + env32_bytes;
      if (meta_bytes > (size_t)-1 - buf_sz)
        return;
      size_t total = meta_bytes + buf_sz;
      const size_t page = 65536u;
      if (total > (size_t)-1 - (page - 1u))
        return;
      size_t pages = (total + (page - 1u)) / page;
      size_t cur_pages = __builtin_wasm_memory_size(0);
      if (pages >= 0x10000u || cur_pages >= 0x10000u - pages)
        return;
      size_t prev_pages = __builtin_wasm_memory_grow(0, pages);
      if (prev_pages == (size_t)-1 || prev_pages >= 0x10000u - pages)
        return;
      uintptr_t base = (uintptr_t)prev_pages * (uintptr_t)page;
      envp = (char**)base;
      env32 = (uint32_t*)(base + envp_bytes);
      envbuf = (char*)(base + meta_bytes);
    }
  }

  size_t env32_bytes = (size_t)wasi_count * sizeof(uint32_t);
  size_t envbuf_bytes = (size_t)wasi_buf_size;
  if (!fits_wasi32((uintptr_t)env32, env32_bytes) ||
      !fits_wasi32((uintptr_t)envbuf, envbuf_bytes))
    return;

  if (wasi_environ_get((uint32_t)(uintptr_t)env32, (uint32_t)(uintptr_t)envbuf) != 0u)
    return;

  for (uint32_t i = 0; i < wasi_count; ++i)
    envp[i] = (char*)(uintptr_t)env32[i];
  envp[wasi_count] = NULL;

  env_ptrs = envp;
  env_count = (size_t)wasi_count;
}

static void copy_trunc(char* dst, ycxx_pal_size cap, const char* src) {
  ycxx_pal_size i = 0;
  while (i + 1 < cap && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

// Official WASI preview 1 errno descriptions (0..76), matching include/ycxx/core/errc.hpp.
static const char* const wasi_error_names[77] = {
    "Success",                            // 0
    "Argument list too long",             // 1  E2BIG
    "Permission denied",                  // 2  EACCES
    "Address in use",                     // 3  EADDRINUSE
    "Address not available",              // 4  EADDRNOTAVAIL
    "Address family not supported",       // 5  EAFNOSUPPORT
    "Resource temporarily unavailable",   // 6  EAGAIN
    "Connection already in progress",     // 7  EALREADY
    "Bad file descriptor",                // 8  EBADF
    "Bad message",                        // 9  EBADMSG
    "Resource busy",                      // 10 EBUSY
    "Operation canceled",                 // 11 ECANCELED
    "No child processes",                 // 12 ECHILD
    "Connection aborted",                 // 13 ECONNABORTED
    "Connection refused",                 // 14 ECONNREFUSED
    "Connection reset by peer",           // 15 ECONNRESET
    "Resource deadlock would occur",      // 16 EDEADLK
    "Destination address required",       // 17 EDESTADDRREQ
    "Domain error",                       // 18 EDOM
    "Disk quota exceeded",                // 19 EDQUOT
    "File exists",                        // 20 EEXIST
    "Bad address",                        // 21 EFAULT
    "File too large",                     // 22 EFBIG
    "Host is unreachable",                // 23 EHOSTUNREACH
    "Identifier removed",                 // 24 EIDRM
    "Illegal byte sequence",              // 25 EILSEQ
    "Operation in progress",              // 26 EINPROGRESS
    "Interrupted system call",            // 27 EINTR
    "Invalid argument",                   // 28 EINVAL
    "I/O error",                          // 29 EIO
    "Socket is connected",                // 30 EISCONN
    "Is a directory",                     // 31 EISDIR
    "Too many levels of symbolic links",  // 32 ELOOP
    "Too many open files",                // 33 EMFILE
    "Too many links",                     // 34 EMLINK
    "Message too large",                  // 35 EMSGSIZE
    "Multihop attempted",                 // 36 EMULTIHOP
    "Filename too long",                  // 37 ENAMETOOLONG
    "Network is down",                    // 38 ENETDOWN
    "Connection reset by network",        // 39 ENETRESET
    "Network is unreachable",             // 40 ENETUNREACH
    "Too many open files in system",      // 41 ENFILE
    "No buffer space available",          // 42 ENOBUFS
    "No such device",                     // 43 ENODEV
    "No such file or directory",          // 44 ENOENT
    "Executable format error",            // 45 ENOEXEC
    "No locks available",                 // 46 ENOLCK
    "Link has been severed",              // 47 ENOLINK
    "Out of memory",                      // 48 ENOMEM
    "No message of desired type",         // 49 ENOMSG
    "Protocol not available",             // 50 ENOPROTOOPT
    "No space left on device",            // 51 ENOSPC
    "Function not supported",             // 52 ENOSYS
    "Socket not connected",               // 53 ENOTCONN
    "Not a directory",                    // 54 ENOTDIR
    "Directory not empty",                // 55 ENOTEMPTY
    "State not recoverable",              // 56 ENOTRECOVERABLE
    "Not a socket",                       // 57 ENOTSOCK
    "Not supported",                      // 58 ENOTSUP
    "Not a tty",                          // 59 ENOTTY
    "No such device or address",          // 60 ENXIO
    "Value too large for data type",      // 61 EOVERFLOW
    "Owner dead",                         // 62 EOWNERDEAD
    "Operation not permitted",            // 63 EPERM
    "Broken pipe",                        // 64 EPIPE
    "Protocol error",                     // 65 EPROTO
    "Protocol not supported",             // 66 EPROTONOSUPPORT
    "Protocol wrong type for socket",     // 67 EPROTOTYPE
    "Result not representable",           // 68 ERANGE
    "Read-only file system",              // 69 EROFS
    "Invalid seek",                       // 70 ESPIPE
    "No such process",                    // 71 ESRCH
    "Stale file handle",                  // 72 ESTALE
    "Operation timed out",                // 73 ETIMEDOUT
    "Text file busy",                     // 74 ETXTBSY
    "Cross-device link",                  // 75 EXDEV
    "Capabilities insufficient",          // 76 ENOTCAPABLE
};

_Static_assert(sizeof(wasi_error_names) / sizeof(wasi_error_names[0]) == 77,
               "WASI preview 1 defines errnos 0..76");

int ycxx_pal_error_message(int ev, char* buf, ycxx_pal_size n) {
  if (n == 0)
    return 28; // WASI EINVAL
  if (ev >= 0 && ev < 77) {
    copy_trunc(buf, n, wasi_error_names[ev]);
    return 0;
  }
  char text[40] = "Unknown error ";
  ycxx_pal_size len = 14;
  // Unsigned magnitude avoids signed overflow on INT_MIN.
  unsigned u = ev < 0 ? 0u - (unsigned)ev : (unsigned)ev;
  char digits[16];
  int nd = 0;
  do {
    digits[nd++] = (char)('0' + (u % 10u));
    u /= 10u;
  } while (u != 0u);
  if (ev < 0)
    text[len++] = '-';
  while (nd != 0)
    text[len++] = digits[--nd];
  text[len] = '\0';
  copy_trunc(buf, n, text);
  return 0;
}

int ycxx_pal_environment_encoding(char* buf, ycxx_pal_size n) {
  if (n == 0)
    return 28; // WASI EINVAL
  copy_trunc(buf, n, "UTF-8");
  return 0;
}

__attribute__((__visibility__("default")))
char* getenv(const char* name) {
  if (name == NULL || name[0] == '\0')
    return NULL;
  size_t name_len = 0;
  while (name[name_len] != '\0') {
    if (name[name_len] == '=')
      return NULL;
    ++name_len;
  }
  if (!env_loaded)
    load_wasi_env();
  for (size_t i = 0; i < env_count; ++i) {
    char* entry = env_ptrs[i];
    if (entry == NULL)
      continue;
    size_t j = 0;
    while (j < name_len && entry[j] != '\0' && entry[j] == name[j])
      ++j;
    if (j == name_len && entry[name_len] == '=')
      return entry + name_len + 1u;
  }
  return NULL;
}
