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

static void fmt_hexfloat_parts(struct fmt_sink* sk, bool neg, bool is_inf, bool is_nan,
                               unsigned lead, uint8_t* nibs, int nnibs, int exp2,
                               bool upper, unsigned flags, int width, int prec) {
  char sign_prefix[2];
  size_t sign_len = 0;
  if (neg)
    sign_prefix[sign_len++] = '-';
  else if ((flags & FLAG_PLUS) != 0u)
    sign_prefix[sign_len++] = '+';
  else if ((flags & FLAG_SPACE) != 0u)
    sign_prefix[sign_len++] = ' ';

  if (is_inf || is_nan) {
    const char* s = is_nan ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
    fmt_padded_number(sk, flags & ~FLAG_ZERO, width, sign_prefix, sign_len, s, 3u, 0u);
    return;
  }

  const char* hex = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  int emit_nibs = nnibs;
  size_t trail_zeros = 0;

  if (prec < 0) {
    while (emit_nibs > 0 && nibs[emit_nibs - 1] == 0u)
      --emit_nibs;
  } else if (prec < nnibs) {
    uint8_t guard = nibs[prec];
    bool sticky = false;
    for (int k = prec + 1; k < nnibs; ++k) {
      if (nibs[k] != 0u) {
        sticky = true;
        break;
      }
    }
    unsigned last = (prec > 0) ? (unsigned)nibs[prec - 1] : lead;
    if (guard > 8u || (guard == 8u && (sticky || (last & 1u) != 0u))) {
      bool carry = true;
      for (int i = prec - 1; i >= 0 && carry; --i) {
        if (nibs[i] < 15u) {
          ++nibs[i];
          carry = false;
        } else {
          nibs[i] = 0u;
        }
      }
      if (carry)
        ++lead;
    }
    emit_nibs = prec;
  } else {
    emit_nibs = nnibs;
    trail_zeros = (size_t)(prec - nnibs);
  }

  char prefix[4];
  size_t prefix_len = 0;
  for (size_t i = 0; i < sign_len; ++i)
    prefix[prefix_len++] = sign_prefix[i];
  prefix[prefix_len++] = '0';
  prefix[prefix_len++] = upper ? 'X' : 'x';

  char ebuf[16];
  size_t elen = 0;
  ebuf[elen++] = upper ? 'P' : 'p';
  ebuf[elen++] = exp2 < 0 ? '-' : '+';
  unsigned ae = exp2 < 0 ? (unsigned)(-exp2) : (unsigned)exp2;
  char erev[12];
  size_t erlen = 0;
  do {
    erev[erlen++] = (char)('0' + (ae % 10u));
    ae /= 10u;
  } while (ae != 0u);
  for (size_t i = 0; i < erlen; ++i)
    ebuf[elen++] = erev[erlen - 1u - i];

  size_t frac_len = (size_t)emit_nibs + trail_zeros;
  bool dot = frac_len > 0u || (flags & FLAG_ALT) != 0u;
  size_t total = prefix_len + 1u + (dot ? 1u : 0u) + frac_len + elen;
  size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0u;
  bool left = (flags & FLAG_LEFT) != 0u;
  bool zero = (flags & FLAG_ZERO) != 0u && !left;

  if (!left && !zero)
    sink_repeat(sk, ' ', pad);
  sink_puts(sk, prefix, prefix_len);
  if (zero)
    sink_repeat(sk, '0', pad);
  sink_putc(sk, hex[lead & 15u]);
  if (dot)
    sink_putc(sk, '.');
  for (int i = 0; i < emit_nibs; ++i)
    sink_putc(sk, hex[nibs[i] & 15u]);
  sink_repeat(sk, '0', trail_zeros);
  sink_puts(sk, ebuf, elen);
  if (left)
    sink_repeat(sk, ' ', pad);
}

static void fmt_hexfloat_d(struct fmt_sink* sk, double x, bool upper,
                           unsigned flags, int width, int prec) {
  union {
    double d;
    uint64_t u;
  } bits;
  bits.d = x;
  bool neg = (bits.u >> 63) != 0u;
  uint64_t exp_bits = (bits.u >> 52) & 0x7ffu;
  uint64_t mant = bits.u & ((1ull << 52) - 1u);
  if (exp_bits == 0x7ffu) {
    uint8_t dummy[1] = {0};
    fmt_hexfloat_parts(sk, neg, mant == 0u, mant != 0u, 0u, dummy, 0, 0, upper, flags, width, prec);
    return;
  }
  uint8_t nibs[13];
  for (int i = 0; i < 13; ++i)
    nibs[i] = (uint8_t)((mant >> (48 - i * 4)) & 0xfu);
  unsigned lead = 0u;
  int exp2 = 0;
  if (exp_bits == 0u) {
    lead = 0u;
    exp2 = (mant == 0u) ? 0 : -1022;
  } else {
    lead = 1u;
    exp2 = (int)exp_bits - 1023;
  }
  fmt_hexfloat_parts(sk, neg, false, false, lead, nibs, 13, exp2, upper, flags, width, prec);
}

static void fmt_hexfloat_ld(struct fmt_sink* sk, long double x, bool upper,
                            unsigned flags, int width, int prec) {
  if (sizeof(long double) == sizeof(double)) {
    fmt_hexfloat_d(sk, (double)x, upper, flags, width, prec);
    return;
  }
  union {
    long double ld;
    struct {
      uint64_t lo;
      uint64_t hi;
    } parts;
  } in;
  in.ld = x;
  bool neg = (in.parts.hi >> 63) != 0u;
  uint64_t exp_bits = (in.parts.hi >> 48) & 0x7fffu;
  uint64_t mant_hi = in.parts.hi & 0x0000ffffffffffffull;
  uint64_t mant_lo = in.parts.lo;
  if (exp_bits == 0x7fffu) {
    bool is_zero_mant = (mant_hi == 0u && mant_lo == 0u);
    uint8_t dummy[1] = {0};
    fmt_hexfloat_parts(sk, neg, is_zero_mant, !is_zero_mant, 0u, dummy, 0, 0, upper, flags, width, prec);
    return;
  }
  uint8_t nibs[28];
  for (int i = 0; i < 12; ++i)
    nibs[i] = (uint8_t)((mant_hi >> (44 - i * 4)) & 0xfu);
  for (int i = 0; i < 16; ++i)
    nibs[12 + i] = (uint8_t)((mant_lo >> (60 - i * 4)) & 0xfu);
  unsigned lead = 0u;
  int exp2 = 0;
  if (exp_bits == 0u) {
    lead = 0u;
    exp2 = (mant_hi == 0u && mant_lo == 0u) ? 0 : -16382;
  } else {
    lead = 1u;
    exp2 = (int)exp_bits - 16383;
  }
  fmt_hexfloat_parts(sk, neg, false, false, lead, nibs, 28, exp2, upper, flags, width, prec);
}

// Exact integer decimal helpers for IEEE-754 binary64 (ties-to-even rounding).
struct bin64_exact {
  uint64_t sig;  // odd significand, or 0 if value is 0
  int exp2;      // exact value is sig * 2^exp2
};

static struct bin64_exact decompose_bin64(uint64_t exp_bits, uint64_t mant) {
  struct bin64_exact r = {0u, 0};
  if (exp_bits == 0u) {
    if (mant == 0u)
      return r;
    r.sig = mant;
    r.exp2 = -1074;
  } else {
    r.sig = (1ull << 52) | mant;
    r.exp2 = (int)exp_bits - 1023 - 52;
  }
  while ((r.sig & 1u) == 0u) {
    r.sig >>= 1;
    ++r.exp2;
  }
  return r;
}

// Compute exact base-10 digits of sig * 2^exp2 (exp2 >= 0) into out (at most 310 digits).
static int exact_int_digits(uint64_t sig, int exp2, char* out) {
  uint32_t limbs[38];
  const uint32_t base = 1000000000u;
  int nlimbs = 0;
  limbs[nlimbs++] = (uint32_t)(sig % base);
  if (sig >= base)
    limbs[nlimbs++] = (uint32_t)(sig / base);

  int rem = exp2;
  while (rem > 0) {
    int s = rem > 29 ? 29 : rem;
    uint64_t mul = 1ull << s;
    uint64_t carry = 0u;
    for (int i = 0; i < nlimbs; ++i) {
      uint64_t v = (uint64_t)limbs[i] * mul + carry;
      limbs[i] = (uint32_t)(v % base);
      carry = v / base;
    }
    while (carry != 0u) {
      limbs[nlimbs++] = (uint32_t)(carry % base);
      carry /= base;
    }
    rem -= s;
  }

  int pos = 0;
  char top[12];
  int tlen = 0;
  uint32_t tv = limbs[nlimbs - 1];
  do {
    top[tlen++] = (char)('0' + (tv % 10u));
    tv /= 10u;
  } while (tv != 0u);
  for (int i = tlen - 1; i >= 0; --i)
    out[pos++] = top[i];

  for (int li = nlimbs - 2; li >= 0; --li) {
    uint32_t v = limbs[li];
    for (int d = 8; d >= 0; --d) {
      out[pos + d] = (char)('0' + (v % 10u));
      v /= 10u;
    }
    pos += 9;
  }
  return pos;
}

struct frac_state {
  uint32_t words[36];
  int top;
  int bit;
  int nwords;
};

static void frac_init(struct frac_state* st, uint64_t fnum, int k) {
  st->top = k >> 5;
  st->bit = k & 31;
  st->nwords = st->top + (st->bit != 0 ? 1 : 0);
  for (int i = 0; i < st->nwords; ++i)
    st->words[i] = 0u;
  if (st->nwords > 0)
    st->words[0] = (uint32_t)fnum;
  if (st->nwords > 1)
    st->words[1] = (uint32_t)(fnum >> 32);
}

static int frac_next_digit(struct frac_state* st) {
  uint64_t carry = 0u;
  for (int i = 0; i < st->nwords; ++i) {
    uint64_t v = (uint64_t)st->words[i] * 10u + carry;
    st->words[i] = (uint32_t)v;
    carry = v >> 32;
  }
  if (st->bit == 0)
    return (int)carry;
  uint32_t digit = (uint32_t)((carry << (32 - st->bit)) | (st->words[st->top] >> st->bit));
  st->words[st->top] &= (1u << st->bit) - 1u;
  return (int)digit;
}

static bool frac_nonzero(const struct frac_state* st) {
  for (int i = 0; i < st->nwords; ++i) {
    if (st->words[i] != 0u)
      return true;
  }
  return false;
}

static bool round_digits_ties_even(char* digs, int len, int guard, bool sticky) {
  bool last_odd = len > 0 && (((digs[len - 1] - '0') & 1) != 0);
  if (guard < 5 || (guard == 5 && !sticky && !last_odd))
    return false;
  for (int i = len - 1; i >= 0; --i) {
    if (digs[i] < '9') {
      ++digs[i];
      return false;
    }
    digs[i] = '0';
  }
  return true;
}

// Extract exact rounded scientific digits (up to `nsig` digits, exact count in *out_len)
// and exact base-10 exponent into *out_exp10 for non-zero bin64_exact.
static void bin64_extract_sci(struct bin64_exact bx, int nsig,
                              char* out, int out_cap, int* out_len, int* out_exp10) {
  int cap = nsig < out_cap ? nsig : out_cap;
  if (bx.sig == 0u) {
    for (int i = 0; i < cap; ++i)
      out[i] = '0';
    *out_len = cap;
    *out_exp10 = 0;
    return;
  }
  if (bx.exp2 >= 0) {
    char idigs[320];
    int n = exact_int_digits(bx.sig, bx.exp2, idigs);
    int exp10 = n - 1;
    int take = cap < n ? cap : n;
    for (int i = 0; i < take; ++i)
      out[i] = idigs[i];
    if (nsig < n) {
      int guard = idigs[nsig] - '0';
      bool sticky = false;
      for (int i = nsig + 1; i < n; ++i) {
        if (idigs[i] != '0') {
          sticky = true;
          break;
        }
      }
      if (round_digits_ties_even(out, take, guard, sticky)) {
        out[0] = '1';
        for (int i = 1; i < take; ++i)
          out[i] = '0';
        ++exp10;
      }
    }
    *out_len = take;
    *out_exp10 = exp10;
    return;
  }

  int k = -bx.exp2;
  uint64_t ipart = (k < 64) ? (bx.sig >> k) : 0ull;
  uint64_t fnum = (k < 64) ? (bx.sig & ((1ull << k) - 1ull)) : bx.sig;
  struct frac_state fst;
  frac_init(&fst, fnum, k);

  if (ipart != 0u) {
    char irev[24];
    int ilen = 0;
    uint64_t tmp = ipart;
    do {
      irev[ilen++] = (char)('0' + (tmp % 10u));
      tmp /= 10u;
    } while (tmp != 0u);
    char idigs[24];
    for (int i = 0; i < ilen; ++i)
      idigs[i] = irev[ilen - 1 - i];
    int exp10 = ilen - 1;
    int total_exact = ilen + k;
    int take = cap < total_exact ? cap : total_exact;
    int from_int = take < ilen ? take : ilen;
    for (int i = 0; i < from_int; ++i)
      out[i] = idigs[i];
    for (int i = from_int; i < take; ++i)
      out[i] = (char)('0' + frac_next_digit(&fst));
    if (nsig < total_exact) {
      int guard = 0;
      bool sticky = false;
      if (nsig < ilen) {
        guard = idigs[nsig] - '0';
        for (int i = nsig + 1; i < ilen; ++i) {
          if (idigs[i] != '0') {
            sticky = true;
            break;
          }
        }
        if (fnum != 0u)
          sticky = true;
      } else {
        guard = frac_next_digit(&fst);
        sticky = frac_nonzero(&fst);
      }
      if (round_digits_ties_even(out, take, guard, sticky)) {
        out[0] = '1';
        for (int i = 1; i < take; ++i)
          out[i] = '0';
        ++exp10;
      }
    }
    *out_len = take;
    *out_exp10 = exp10;
    return;
  }

  int exp10 = -1;
  int first = frac_next_digit(&fst);
  while (first == 0) {
    --exp10;
    first = frac_next_digit(&fst);
  }
  int remaining = k + exp10;
  int total_exact = 1 + (remaining > 0 ? remaining : 0);
  int take = cap < total_exact ? cap : total_exact;
  out[0] = (char)('0' + first);
  for (int i = 1; i < take; ++i)
    out[i] = (char)('0' + frac_next_digit(&fst));
  if (nsig < total_exact) {
    int guard = frac_next_digit(&fst);
    bool sticky = frac_nonzero(&fst);
    if (round_digits_ties_even(out, take, guard, sticky)) {
      out[0] = '1';
      for (int i = 1; i < take; ++i)
        out[i] = '0';
      ++exp10;
    }
  }
  *out_len = take;
  *out_exp10 = exp10;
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

  struct bin64_exact bx = decompose_bin64(exp_bits, mant);
  if (prec < 0)
    prec = 6;

  bool trim_zeros = false;
  char mode = (spec == 'F') ? 'f' : (spec == 'E') ? 'e' : (spec == 'G') ? 'g' : spec;
  if (mode == 'g') {
    if (prec == 0)
      prec = 1;
    char probe[1100];
    int plen = 0;
    int exp10 = 0;
    if (bx.sig != 0u)
      bin64_extract_sci(bx, prec, probe, (int)sizeof probe, &plen, &exp10);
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
    char sig[1100];
    int slen = 0;
    int exp10 = 0;
    int nsig = prec + 1;
    bin64_extract_sci(bx, nsig, sig, (int)sizeof sig, &slen, &exp10);
    int frac_len = prec;
    int sig_frac = slen > 1 ? slen - 1 : 0;
    if (trim_zeros) {
      if (frac_len > sig_frac)
        frac_len = sig_frac;
      while (frac_len > 0 && sig[frac_len] == '0')
        --frac_len;
      if (sig_frac > frac_len)
        sig_frac = frac_len;
    } else if (sig_frac > frac_len) {
      sig_frac = frac_len;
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
    sink_putc(sk, slen > 0 ? sig[0] : '0');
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
  if (bx.sig == 0u || bx.exp2 >= 0) {
    char ibuf[320];
    size_t ilen = 0;
    if (bx.sig == 0u) {
      ibuf[ilen++] = '0';
    } else {
      ilen = (size_t)exact_int_digits(bx.sig, bx.exp2, ibuf);
    }
    int frac_len = trim_zeros ? 0 : prec;
    bool dot = frac_len > 0 || (flags & FLAG_ALT) != 0u;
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
    sink_repeat(sk, '0', (size_t)frac_len);
    if (left)
      sink_repeat(sk, ' ', pad);
    return;
  }

  int k = -bx.exp2;
  uint64_t ipart = (k < 64) ? (bx.sig >> k) : 0ull;
  uint64_t fnum = (k < 64) ? (bx.sig & ((1ull << k) - 1ull)) : bx.sig;
  struct frac_state fst;
  frac_init(&fst, fnum, k);

  char fdigs[1100];
  int cap_f = prec < k ? prec : k;
  if (cap_f > (int)sizeof fdigs)
    cap_f = (int)sizeof fdigs;

  if (prec == 0) {
    int guard = frac_next_digit(&fst);
    bool sticky = frac_nonzero(&fst);
    if (guard > 5 || (guard == 5 && (sticky || (ipart & 1u) != 0u)))
      ++ipart;
  } else {
    for (int i = 0; i < cap_f; ++i)
      fdigs[i] = (char)('0' + frac_next_digit(&fst));
    if (prec < k) {
      int guard = frac_next_digit(&fst);
      bool sticky = frac_nonzero(&fst);
      if (round_digits_ties_even(fdigs, cap_f, guard, sticky))
        ++ipart;
    }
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
  int sig_frac = frac_len < cap_f ? frac_len : cap_f;
  if (trim_zeros) {
    if (frac_len > cap_f)
      frac_len = cap_f;
    while (frac_len > 0 && fdigs[frac_len - 1] == '0')
      --frac_len;
    sig_frac = frac_len;
  }
  bool dot = frac_len > 0 || (flags & FLAG_ALT) != 0u;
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
        else if (prec > 1000000)
          prec = 1000000;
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
    case 'a':
    case 'A': {
      if (lm == LEN_CAP_L)
        fmt_hexfloat_ld(sk, va_arg(ap, long double), spec == 'A', flags, width, prec);
      else
        fmt_hexfloat_d(sk, va_arg(ap, double), spec == 'A', flags, width, prec);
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
