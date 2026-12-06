// libycxx raw WASI preview 1 platform abstraction layer: minimal C stdio implementation backed
// by ycxx_pal_write (used by _YCXX_WASI_RAW builds without an external C sysroot).
#include <ycxx/pal.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct __ycxx_wasi_file {
  uint32_t fd;
};
typedef struct __ycxx_wasi_file FILE;

static FILE wasi_stdin_obj = {ycxx_pal_stdin};
static FILE wasi_stdout_obj = {ycxx_pal_stdout};
static FILE wasi_stderr_obj = {ycxx_pal_stderr};

__attribute__((__visibility__("default"))) FILE* stdin = &wasi_stdin_obj;
__attribute__((__visibility__("default"))) FILE* stdout = &wasi_stdout_obj;
__attribute__((__visibility__("default"))) FILE* stderr = &wasi_stderr_obj;

static bool write_all_fd(uint32_t fd, const char* data, size_t len) {
  while (len != 0u) {
    ycxx_pal_size written = 0;
    if (ycxx_pal_write(fd, data, len, &written) != 0 || written == 0u)
      return false;
    data += written;
    len -= written;
  }
  return true;
}

static size_t c_strlen(const char* s) {
  size_t n = 0;
  while (s[n] != '\0')
    ++n;
  return n;
}

__attribute__((__visibility__("default")))
int fflush(FILE* stream) {
  (void)stream;
  return 0;
}

__attribute__((__visibility__("default")))
size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream) {
  if (stream == NULL || size == 0u || nmemb == 0u)
    return 0u;
  if (nmemb > (size_t)-1 / size)
    nmemb = (size_t)-1 / size;
  size_t total = size * nmemb;
  const char* p = (const char*)ptr;
  size_t done = 0;
  while (done < total) {
    ycxx_pal_size written = 0;
    if (ycxx_pal_write(stream->fd, p + done, total - done, &written) != 0 || written == 0u)
      break;
    done += written;
  }
  return done / size;
}

__attribute__((__visibility__("default")))
int fputc(int ch, FILE* stream) {
  if (stream == NULL)
    return -1;
  char c = (char)(unsigned char)ch;
  if (!write_all_fd(stream->fd, &c, 1u))
    return -1;
  return (unsigned char)c;
}

__attribute__((__visibility__("default")))
int putchar(int ch) {
  return fputc(ch, stdout);
}

__attribute__((__visibility__("default")))
int fputs(const char* s, FILE* stream) {
  if (stream == NULL || s == NULL)
    return -1;
  size_t len = c_strlen(s);
  return write_all_fd(stream->fd, s, len) ? 0 : -1;
}

__attribute__((__visibility__("default")))
int puts(const char* s) {
  if (fputs(s, stdout) < 0)
    return -1;
  return fputc('\n', stdout) < 0 ? -1 : 0;
}

// ---- Formatter sink ----

struct fmt_sink {
  bool is_stream;
  uint32_t fd;
  char* buf;
  size_t cap;
  size_t used;
  size_t total;
  bool err;
  char tmp[512];
};

static void sink_flush(struct fmt_sink* sk) {
  if (!sk->is_stream || sk->used == 0u)
    return;
  if (!sk->err && !write_all_fd(sk->fd, sk->tmp, sk->used))
    sk->err = true;
  sk->used = 0u;
}

static void sink_putc(struct fmt_sink* sk, char c) {
  if (sk->is_stream) {
    if (sk->used == sizeof sk->tmp)
      sink_flush(sk);
    sk->tmp[sk->used++] = c;
  } else if (sk->buf != NULL && sk->cap > 1u && sk->total < sk->cap - 1u) {
    sk->buf[sk->total] = c;
  }
  ++sk->total;
}

static void sink_puts(struct fmt_sink* sk, const char* s, size_t n) {
  for (size_t i = 0; i < n; ++i)
    sink_putc(sk, s[i]);
}

static void sink_repeat(struct fmt_sink* sk, char c, size_t n) {
  for (size_t i = 0; i < n; ++i)
    sink_putc(sk, c);
}

enum {
  FLAG_LEFT = 1u << 0,
  FLAG_PLUS = 1u << 1,
  FLAG_SPACE = 1u << 2,
  FLAG_ALT = 1u << 3,
  FLAG_ZERO = 1u << 4,
};

enum len_mod {
  LEN_NONE,
  LEN_HH,
  LEN_H,
  LEN_L,
  LEN_LL,
  LEN_Z,
  LEN_T,
  LEN_J,
  LEN_CAP_L,
};

// Pure-integer IEEE-754 binary128 -> binary64 narrowing so formatting %Lf never needs __trunctfdf2.
static double ld_to_double(long double x) {
  if (sizeof(long double) == sizeof(double)) {
    union {
      long double ld;
      double d;
    } u;
    u.ld = x;
    return u.d;
  }
  union {
    long double ld;
    struct {
      uint64_t lo;
      uint64_t hi;
    } parts;
  } in;
  in.ld = x;
  uint64_t sign = in.parts.hi >> 63;
  uint64_t exp128 = (in.parts.hi >> 48) & 0x7fffu;
  uint64_t mant_hi = in.parts.hi & 0x0000ffffffffffffull;
  uint64_t mant_lo = in.parts.lo;
  union {
    double d;
    uint64_t u;
  } out;

  if (exp128 == 0x7fffu) {
    if (mant_hi == 0u && mant_lo == 0u)
      out.u = (sign << 63) | (0x7ffull << 52);
    else
      out.u = (sign << 63) | (0x7ff8000000000000ull) | (mant_hi << 4);
    return out.d;
  }
  if (exp128 == 0u) {
    out.u = sign << 63;
    return out.d;
  }
  int64_t exp64 = (int64_t)exp128 - 16383 + 1023;
  if (exp64 >= 2047) {
    out.u = (sign << 63) | (0x7ffull << 52);
    return out.d;
  }
  if (exp64 <= 0) {
    if (exp64 < -53) {
      out.u = sign << 63;
      return out.d;
    }
    uint64_t sig53 = (1ull << 52) | (mant_hi << 4) | (mant_lo >> 60);
    unsigned shift = (unsigned)(1 - exp64);
    uint64_t low_mask = (1ull << shift) - 1u;
    uint64_t lost_hi = sig53 & low_mask;
    uint64_t half = 1ull << (shift - 1u);
    uint64_t frac = sig53 >> shift;
    bool sticky = (mant_lo & ((1ull << 60) - 1u)) != 0u;
    if (lost_hi > half || (lost_hi == half && (sticky || (frac & 1u) != 0u)))
      ++frac;
    out.u = (sign << 63) | frac;
    return out.d;
  }
  uint64_t frac52 = (mant_hi << 4) | (mant_lo >> 60);
  bool round_bit = ((mant_lo >> 59) & 1u) != 0u;
  bool sticky = (mant_lo & ((1ull << 59) - 1u)) != 0u;
  if (round_bit && (sticky || (frac52 & 1u) != 0u)) {
    ++frac52;
    if (frac52 == (1ull << 52)) {
      frac52 = 0u;
      ++exp64;
      if (exp64 >= 2047) {
        out.u = (sign << 63) | (0x7ffull << 52);
        return out.d;
      }
    }
  }
  out.u = (sign << 63) | ((uint64_t)exp64 << 52) | frac52;
  return out.d;
}

static void fmt_padded_number(struct fmt_sink* sk, unsigned flags, int width,
                              const char* prefix, size_t prefix_len,
                              const char* body, size_t body_len,
                              size_t extra_zeros) {
  size_t total = prefix_len + extra_zeros + body_len;
  size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0u;
  bool left = (flags & FLAG_LEFT) != 0u;
  bool zero = (flags & FLAG_ZERO) != 0u && !left;
  if (!left && !zero)
    sink_repeat(sk, ' ', pad);
  sink_puts(sk, prefix, prefix_len);
  if (zero)
    sink_repeat(sk, '0', pad);
  sink_repeat(sk, '0', extra_zeros);
  sink_puts(sk, body, body_len);
  if (left)
    sink_repeat(sk, ' ', pad);
}

static void fmt_uint(struct fmt_sink* sk, uint64_t val, unsigned base, bool upper,
                     bool is_signed, bool neg, unsigned flags, int width, int prec) {
  const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  char rev[32];
  size_t len = 0;
  if (val == 0u) {
    if (prec != 0)
      rev[len++] = '0';
  } else {
    uint64_t tmp = val;
    while (tmp != 0u) {
      rev[len++] = digits[tmp % base];
      tmp /= base;
    }
  }
  char body[32];
  for (size_t i = 0; i < len; ++i)
    body[i] = rev[len - 1u - i];

  char prefix[4];
  size_t prefix_len = 0;
  if (is_signed) {
    if (neg)
      prefix[prefix_len++] = '-';
    else if ((flags & FLAG_PLUS) != 0u)
      prefix[prefix_len++] = '+';
    else if ((flags & FLAG_SPACE) != 0u)
      prefix[prefix_len++] = ' ';
  } else if ((flags & FLAG_ALT) != 0u && val != 0u) {
    if (base == 16u) {
      prefix[prefix_len++] = '0';
      prefix[prefix_len++] = upper ? 'X' : 'x';
    } else if (base == 8u) {
      prefix[prefix_len++] = '0';
    }
  } else if ((flags & FLAG_ALT) != 0u && base == 8u && prec == 0 && val == 0u) {
    body[len++] = '0';
  }

  size_t extra_zeros = 0;
  if (prec > 0 && (size_t)prec > len) {
    extra_zeros = (size_t)prec - len;
    if (base == 8u && prefix_len == 1u && prefix[0] == '0')
      prefix_len = 0u;
  }
  if (prec >= 0)
    flags &= ~FLAG_ZERO;

  fmt_padded_number(sk, flags, width, prefix, prefix_len, body, len, extra_zeros);
}

static int normalize_double(double* val) {
  double x = *val;
  if (x == 0.0)
    return 0;
  int exp10 = 0;
  static const double pos_pows[] = {1e256, 1e128, 1e64, 1e32, 1e16, 1e8, 1e4, 1e2, 1e1};
  static const double neg_pows[] = {1e-256, 1e-128, 1e-64, 1e-32, 1e-16, 1e-8, 1e-4, 1e-2, 1e-1};
  static const int steps[] = {256, 128, 64, 32, 16, 8, 4, 2, 1};
  if (x >= 10.0) {
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
      if (x >= pos_pows[i]) {
        x *= neg_pows[i];
        exp10 += steps[i];
      }
    }
    while (x >= 10.0) {
      x *= 0.1;
      ++exp10;
    }
  } else if (x < 1.0) {
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
      if (x < neg_pows[i]) {
        x *= pos_pows[i];
        exp10 -= steps[i];
      }
    }
    while (x < 1.0) {
      x *= 10.0;
      --exp10;
    }
  }
  *val = x;
  return exp10;
}

static bool extract_and_round_digits(double m, int count, char* out) {
  int limit = count > 22 ? 22 : count;
  for (int i = 0; i < limit; ++i) {
    int d = (int)m;
    if (d < 0)
      d = 0;
    if (d > 9)
      d = 9;
    out[i] = (char)('0' + d);
    m = (m - (double)d) * 10.0;
  }
  int guard = (int)m;
  if (guard >= 5) {
    int i = limit - 1;
    while (i >= 0) {
      if (out[i] < '9') {
        ++out[i];
        return false;
      }
      out[i] = '0';
      --i;
    }
    return true;
  }
  return false;
}

static void fmt_double(struct fmt_sink* sk, double x, char spec,
                       unsigned flags, int width, int prec) {
  union {
    double d;
    uint64_t u;
  } bits;
  bits.d = x;
  bool neg = (bits.u >> 63) != 0u;
  uint64_t exp_bits = (bits.u >> 52) & 0x7ffu;
  uint64_t mant = bits.u & ((1ull << 52) - 1u);
  bool upper = (spec == 'F' || spec == 'E' || spec == 'G');

  char prefix[2];
  size_t prefix_len = 0;
  if (neg)
    prefix[prefix_len++] = '-';
  else if ((flags & FLAG_PLUS) != 0u)
    prefix[prefix_len++] = '+';
  else if ((flags & FLAG_SPACE) != 0u)
    prefix[prefix_len++] = ' ';

  if (exp_bits == 0x7ffu) {
    const char* s = (mant != 0u) ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
    fmt_padded_number(sk, flags & ~FLAG_ZERO, width, prefix, prefix_len, s, 3u, 0u);
    return;
  }

  bits.u &= ~(1ull << 63);
  double ax = bits.d;
  if (prec < 0)
    prec = 6;

  bool trim_zeros = false;
  char mode = (spec == 'F') ? 'f' : (spec == 'E') ? 'e' : (spec == 'G') ? 'g' : spec;
  if (mode == 'g') {
    if (prec == 0)
      prec = 1;
    double m = ax;
    int exp10 = normalize_double(&m);
    if (ax != 0.0) {
      char probe[24];
      if (extract_and_round_digits(m, prec, probe))
        ++exp10;
    }
    trim_zeros = (flags & FLAG_ALT) == 0u;
    if (exp10 < -4 || exp10 >= prec) {
      mode = 'e';
      prec = prec - 1;
    } else {
      mode = 'f';
      prec = prec - 1 - exp10;
    }
  }

  if (mode == 'e') {
    double m = ax;
    int exp10 = normalize_double(&m);
    char sig[24];
    int nsig = prec + 1;
    int cap_sig = nsig > 22 ? 22 : nsig;
    bool carry = extract_and_round_digits(m, cap_sig, sig);
    if (carry) {
      sig[0] = '1';
      for (int i = 1; i < cap_sig; ++i)
        sig[i] = '0';
      if (ax != 0.0)
        ++exp10;
    }
    int frac_len = prec;
    if (trim_zeros) {
      if (frac_len > cap_sig - 1)
        frac_len = cap_sig - 1;
      while (frac_len > 0 && sig[frac_len] == '0')
        --frac_len;
    }
    char ebuf[8];
    size_t elen = 0;
    ebuf[elen++] = upper ? 'E' : 'e';
    ebuf[elen++] = exp10 < 0 ? '-' : '+';
    unsigned ae = exp10 < 0 ? (unsigned)(-exp10) : (unsigned)exp10;
    if (ae >= 100u) {
      ebuf[elen++] = (char)('0' + (ae / 100u));
      ae %= 100u;
      ebuf[elen++] = (char)('0' + (ae / 10u));
      ebuf[elen++] = (char)('0' + (ae % 10u));
    } else {
      ebuf[elen++] = (char)('0' + (ae / 10u));
      ebuf[elen++] = (char)('0' + (ae % 10u));
    }
    bool dot = frac_len > 0 || (flags & FLAG_ALT) != 0u;
    int sig_frac = (cap_sig > 1) ? (cap_sig - 1) : 0;
    if (sig_frac > frac_len)
      sig_frac = frac_len;
    size_t trail_zeros = (size_t)(frac_len - sig_frac);
    size_t total = prefix_len + 1u + (dot ? 1u : 0u) + (size_t)frac_len + elen;
    size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0u;
    bool left = (flags & FLAG_LEFT) != 0u;
    bool zero = (flags & FLAG_ZERO) != 0u && !left;
    if (!left && !zero)
      sink_repeat(sk, ' ', pad);
    sink_puts(sk, prefix, prefix_len);
    if (zero)
      sink_repeat(sk, '0', pad);
    sink_putc(sk, sig[0]);
    if (dot)
      sink_putc(sk, '.');
    if (sig_frac > 0)
      sink_puts(sk, sig + 1, (size_t)sig_frac);
    sink_repeat(sk, '0', trail_zeros);
    sink_puts(sk, ebuf, elen);
    if (left)
      sink_repeat(sk, ' ', pad);
    return;
  }

  // Fixed ('f' / 'F')
  if (ax < 1e18) {
    uint64_t ipart = (uint64_t)ax;
    double frac = ax - (double)ipart;
    char fdigs[24];
    int cap_f = prec > 22 ? 22 : prec;
    if (cap_f > 0) {
      if (extract_and_round_digits(frac * 10.0, cap_f, fdigs)) {
        ++ipart;
        for (int i = 0; i < cap_f; ++i)
          fdigs[i] = '0';
      }
    } else if (frac >= 0.5) {
      if (frac > 0.5 || (ipart & 1u) != 0u)
        ++ipart;
    }
    char irev[24];
    size_t ilen = 0;
    do {
      irev[ilen++] = (char)('0' + (ipart % 10u));
      ipart /= 10u;
    } while (ipart != 0u);
    char ibuf[24];
    for (size_t i = 0; i < ilen; ++i)
      ibuf[i] = irev[ilen - 1u - i];
    int frac_len = prec;
    if (trim_zeros) {
      if (frac_len > cap_f)
        frac_len = cap_f;
      while (frac_len > 0 && fdigs[frac_len - 1] == '0')
        --frac_len;
    }
    bool dot = frac_len > 0 || (flags & FLAG_ALT) != 0u;
    int sig_frac = frac_len < cap_f ? frac_len : cap_f;
    size_t trail_zeros = (size_t)(frac_len - sig_frac);
    size_t total = prefix_len + ilen + (dot ? 1u : 0u) + (size_t)frac_len;
    size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0u;
    bool left = (flags & FLAG_LEFT) != 0u;
    bool zero = (flags & FLAG_ZERO) != 0u && !left;
    if (!left && !zero)
      sink_repeat(sk, ' ', pad);
    sink_puts(sk, prefix, prefix_len);
    if (zero)
      sink_repeat(sk, '0', pad);
    sink_puts(sk, ibuf, ilen);
    if (dot)
      sink_putc(sk, '.');
    if (sig_frac > 0)
      sink_puts(sk, fdigs, (size_t)sig_frac);
    sink_repeat(sk, '0', trail_zeros);
    if (left)
      sink_repeat(sk, ' ', pad);
    return;
  }

  // Large fixed value (ax >= 1e18): normalize and emit integer digits + zero tail.
  double m = ax;
  int exp10 = normalize_double(&m);
  char sig[24];
  int cap_sig = 18;
  if (extract_and_round_digits(m, cap_sig, sig)) {
    sig[0] = '1';
    for (int i = 1; i < cap_sig; ++i)
      sig[i] = '0';
    ++exp10;
  }
  int int_digits = exp10 + 1;
  int frac_len = trim_zeros ? 0 : prec;
  bool dot = frac_len > 0 || (flags & FLAG_ALT) != 0u;
  size_t total = prefix_len + (size_t)int_digits + (dot ? 1u : 0u) + (size_t)frac_len;
  size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0u;
  bool left = (flags & FLAG_LEFT) != 0u;
  bool zero = (flags & FLAG_ZERO) != 0u && !left;
  if (!left && !zero)
    sink_repeat(sk, ' ', pad);
  sink_puts(sk, prefix, prefix_len);
  if (zero)
    sink_repeat(sk, '0', pad);
  for (int i = 0; i < int_digits; ++i)
    sink_putc(sk, i < cap_sig ? sig[i] : '0');
  if (dot)
    sink_putc(sk, '.');
  sink_repeat(sk, '0', (size_t)frac_len);
  if (left)
    sink_repeat(sk, ' ', pad);
}

static void vformat_to_sink(struct fmt_sink* sk, const char* fmt, va_list ap) {
  while (*fmt != '\0') {
    if (*fmt != '%') {
      sink_putc(sk, *fmt++);
      continue;
    }
    ++fmt;
    if (*fmt == '%') {
      sink_putc(sk, '%');
      ++fmt;
      continue;
    }
    unsigned flags = 0u;
    for (;;) {
      if (*fmt == '-')
        flags |= FLAG_LEFT;
      else if (*fmt == '+')
        flags |= FLAG_PLUS;
      else if (*fmt == ' ')
        flags |= FLAG_SPACE;
      else if (*fmt == '#')
        flags |= FLAG_ALT;
      else if (*fmt == '0')
        flags |= FLAG_ZERO;
      else
        break;
      ++fmt;
    }
    int width = 0;
    if (*fmt == '*') {
      width = va_arg(ap, int);
      if (width < 0) {
        flags |= FLAG_LEFT;
        width = (width == (-2147483647 - 1)) ? 2147483647 : -width;
      }
      ++fmt;
    } else {
      while (*fmt >= '0' && *fmt <= '9') {
        if (width < 1000000)
          width = width * 10 + (*fmt - '0');
        ++fmt;
      }
    }
    int prec = -1;
    if (*fmt == '.') {
      ++fmt;
      if (*fmt == '*') {
        prec = va_arg(ap, int);
        if (prec < 0)
          prec = -1;
        ++fmt;
      } else {
        prec = 0;
        while (*fmt >= '0' && *fmt <= '9') {
          if (prec < 1000000)
            prec = prec * 10 + (*fmt - '0');
          ++fmt;
        }
      }
    }
    enum len_mod lm = LEN_NONE;
    if (*fmt == 'h') {
      ++fmt;
      if (*fmt == 'h') {
        lm = LEN_HH;
        ++fmt;
      } else {
        lm = LEN_H;
      }
    } else if (*fmt == 'l') {
      ++fmt;
      if (*fmt == 'l') {
        lm = LEN_LL;
        ++fmt;
      } else {
        lm = LEN_L;
      }
    } else if (*fmt == 'z') {
      lm = LEN_Z;
      ++fmt;
    } else if (*fmt == 't') {
      lm = LEN_T;
      ++fmt;
    } else if (*fmt == 'j') {
      lm = LEN_J;
      ++fmt;
    } else if (*fmt == 'L') {
      lm = LEN_CAP_L;
      ++fmt;
    }

    char spec = *fmt;
    if (spec == '\0')
      break;
    ++fmt;

    switch (spec) {
    case 'c': {
      char c = (char)va_arg(ap, int);
      size_t pad = width > 1 ? (size_t)(width - 1) : 0u;
      if ((flags & FLAG_LEFT) == 0u)
        sink_repeat(sk, ' ', pad);
      sink_putc(sk, c);
      if ((flags & FLAG_LEFT) != 0u)
        sink_repeat(sk, ' ', pad);
      break;
    }
    case 's': {
      const char* s = va_arg(ap, const char*);
      if (s == NULL)
        s = "(null)";
      size_t len = 0;
      if (prec >= 0) {
        while (len < (size_t)prec && s[len] != '\0')
          ++len;
      } else {
        len = c_strlen(s);
      }
      size_t pad = (width > 0 && (size_t)width > len) ? (size_t)width - len : 0u;
      if ((flags & FLAG_LEFT) == 0u)
        sink_repeat(sk, ' ', pad);
      sink_puts(sk, s, len);
      if ((flags & FLAG_LEFT) != 0u)
        sink_repeat(sk, ' ', pad);
      break;
    }
    case 'd':
    case 'i': {
      int64_t sv = 0;
      switch (lm) {
      case LEN_HH: sv = (signed char)va_arg(ap, int); break;
      case LEN_H: sv = (short)va_arg(ap, int); break;
      case LEN_L: sv = (int64_t)va_arg(ap, long); break;
      case LEN_LL: sv = (int64_t)va_arg(ap, long long); break;
      case LEN_Z: sv = (int64_t)va_arg(ap, ptrdiff_t); break;
      case LEN_T: sv = (int64_t)va_arg(ap, ptrdiff_t); break;
      case LEN_J: sv = (int64_t)va_arg(ap, intmax_t); break;
      default: sv = (int64_t)va_arg(ap, int); break;
      }
      bool neg = sv < 0;
      uint64_t mag = neg ? (0ull - (uint64_t)sv) : (uint64_t)sv;
      fmt_uint(sk, mag, 10u, false, true, neg, flags, width, prec);
      break;
    }
    case 'u':
    case 'o':
    case 'x':
    case 'X': {
      uint64_t uv = 0;
      switch (lm) {
      case LEN_HH: uv = (unsigned char)va_arg(ap, unsigned int); break;
      case LEN_H: uv = (unsigned short)va_arg(ap, unsigned int); break;
      case LEN_L: uv = (uint64_t)va_arg(ap, unsigned long); break;
      case LEN_LL: uv = (uint64_t)va_arg(ap, unsigned long long); break;
      case LEN_Z: uv = (uint64_t)va_arg(ap, size_t); break;
      case LEN_T: uv = (uint64_t)va_arg(ap, size_t); break;
      case LEN_J: uv = (uint64_t)va_arg(ap, uintmax_t); break;
      default: uv = (uint64_t)va_arg(ap, unsigned int); break;
      }
      unsigned base = (spec == 'o') ? 8u : (spec == 'u') ? 10u : 16u;
      fmt_uint(sk, uv, base, spec == 'X', false, false, flags, width, prec);
      break;
    }
    case 'p': {
      uintptr_t ptr = (uintptr_t)va_arg(ap, void*);
      char hex[20];
      size_t len = 0;
      if (ptr == 0u) {
        hex[len++] = '0';
      } else {
        const char* digits = "0123456789abcdef";
        char rev[20];
        uintptr_t tmp = ptr;
        while (tmp != 0u) {
          rev[len++] = digits[tmp & 15u];
          tmp >>= 4;
        }
        for (size_t i = 0; i < len; ++i)
          hex[i] = rev[len - 1u - i];
      }
      fmt_padded_number(sk, flags, width, "0x", 2u, hex, len, 0u);
      break;
    }
    case 'f':
    case 'F':
    case 'e':
    case 'E':
    case 'g':
    case 'G': {
      double dv = (lm == LEN_CAP_L) ? ld_to_double(va_arg(ap, long double)) : va_arg(ap, double);
      fmt_double(sk, dv, spec, flags, width, prec);
      break;
    }
    default:
      sink_putc(sk, '%');
      sink_putc(sk, spec);
      break;
    }
  }
}

__attribute__((__visibility__("default")))
int vsnprintf(char* buf, size_t n, const char* fmt, va_list ap) {
  struct fmt_sink sk = {
      .is_stream = false,
      .fd = 0u,
      .buf = buf,
      .cap = n,
      .used = 0u,
      .total = 0u,
      .err = false,
  };
  vformat_to_sink(&sk, fmt, ap);
  if (buf != NULL && n > 0u) {
    size_t pos = sk.total < n - 1u ? sk.total : n - 1u;
    buf[pos] = '\0';
  }
  return (int)sk.total;
}

__attribute__((__visibility__("default")))
int snprintf(char* buf, size_t n, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int rc = vsnprintf(buf, n, fmt, ap);
  va_end(ap);
  return rc;
}

__attribute__((__visibility__("default")))
int vsprintf(char* buf, const char* fmt, va_list ap) {
  return vsnprintf(buf, (size_t)-1, fmt, ap);
}

__attribute__((__visibility__("default")))
int sprintf(char* buf, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int rc = vsnprintf(buf, (size_t)-1, fmt, ap);
  va_end(ap);
  return rc;
}

__attribute__((__visibility__("default")))
int vfprintf(FILE* stream, const char* fmt, va_list ap) {
  if (stream == NULL)
    return -1;
  struct fmt_sink sk = {
      .is_stream = true,
      .fd = stream->fd,
      .buf = NULL,
      .cap = 0u,
      .used = 0u,
      .total = 0u,
      .err = false,
  };
  vformat_to_sink(&sk, fmt, ap);
  sink_flush(&sk);
  return sk.err ? -1 : (int)sk.total;
}

__attribute__((__visibility__("default")))
int fprintf(FILE* stream, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int rc = vfprintf(stream, fmt, ap);
  va_end(ap);
  return rc;
}

__attribute__((__visibility__("default")))
int vprintf(const char* fmt, va_list ap) {
  return vfprintf(stdout, fmt, ap);
}

__attribute__((__visibility__("default")))
int printf(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int rc = vfprintf(stdout, fmt, ap);
  va_end(ap);
  return rc;
}
