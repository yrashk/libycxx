// libycxx raw WASI preview 1 platform abstraction layer: environment layer (WASI errno 0..76
// descriptions and UTF-8 environment encoding).
#include <ycxx/pal.h>

#include <stddef.h>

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
