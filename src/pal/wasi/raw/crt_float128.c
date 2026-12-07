// libycxx raw WASI preview 1 CRT: IEEE-754 binary128 (TFmode / long double) and float/double <->
// 128-bit integer soft-float compiler-rt helpers required on WebAssembly without an external
// libclang_rt.builtins.a. Compiled with -fno-builtin; binary128 parameters and returns use
// unsigned __int128 (which shares the exact WebAssembly Basic C ABI with binary128 long double:
// (i64, i64) direct arguments and prepended 16-byte sret pointer return) so the compiler can
// never fold bit-level IEEE-754 tests back into recursive fp128 soft-float libcalls.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef __int128 i128;
typedef unsigned __int128 u128;

_Static_assert(sizeof(long double) == sizeof(u128) && _Alignof(long double) == _Alignof(u128),
               "expected 128-bit IEEE-754 binary128 long double matching u128 ABI");
_Static_assert(sizeof(float) == 4 && sizeof(double) == 8, "expected IEEE-754 binary32/binary64");

// ---- 128-bit integer bit helpers (no external __ashlti3 / __lshrti3 / __multi3 calls) ----

static u128 make_u128(uint64_t hi, uint64_t lo) {
  return ((u128)hi << 64) | (u128)lo;
}

static uint64_t u128_lo(u128 x) { return (uint64_t)x; }
static uint64_t u128_hi(u128 x) { return (uint64_t)(x >> 64); }

static u128 shl128(u128 x, unsigned int s) {
  if (s == 0u)
    return x;
  if (s >= 128u)
    return (u128)0u;
  uint64_t lo = u128_lo(x);
  uint64_t hi = u128_hi(x);
  if (s >= 64u)
    return make_u128(lo << (s - 64u), 0u);
  return make_u128((hi << s) | (lo >> (64u - s)), lo << s);
}

static u128 shr128(u128 x, unsigned int s) {
  if (s == 0u)
    return x;
  if (s >= 128u)
    return (u128)0u;
  uint64_t lo = u128_lo(x);
  uint64_t hi = u128_hi(x);
  if (s >= 64u)
    return make_u128(0u, hi >> (s - 64u));
  return make_u128(hi >> s, (lo >> s) | (hi << (64u - s)));
}

static u128 shr128_sticky(u128 x, unsigned int s, bool* sticky) {
  if (s == 0u)
    return x;
  if (s >= 128u) {
    if (x != (u128)0u)
      *sticky = true;
    return (u128)0u;
  }
  uint64_t lo = u128_lo(x);
  uint64_t hi = u128_hi(x);
  bool dropped = false;
  if (s < 64u) {
    dropped = (lo & ((1ull << s) - 1ull)) != 0ull;
  } else if (s == 64u) {
    dropped = lo != 0ull;
  } else {
    dropped = (lo != 0ull) || ((hi & ((1ull << (s - 64u)) - 1ull)) != 0ull);
  }
  if (dropped)
    *sticky = true;
  return shr128(x, s);
}

static unsigned int clz128(u128 x) {
  uint64_t hi = u128_hi(x);
  if (hi != 0ull)
    return (unsigned int)__builtin_clzll(hi);
  uint64_t lo = u128_lo(x);
  if (lo != 0ull)
    return 64u + (unsigned int)__builtin_clzll(lo);
  return 128u;
}

static u128 mul64_to_128(uint64_t a, uint64_t b) {
  uint64_t a0 = a & 0xffffffffull;
  uint64_t a1 = a >> 32;
  uint64_t b0 = b & 0xffffffffull;
  uint64_t b1 = b >> 32;
  uint64_t p00 = a0 * b0;
  uint64_t p01 = a0 * b1;
  uint64_t p10 = a1 * b0;
  uint64_t p11 = a1 * b1;
  uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffull) + (p10 & 0xffffffffull);
  uint64_t lo = (p00 & 0xffffffffull) | (mid << 32);
  uint64_t hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
  return make_u128(hi, lo);
}

// ---- IEEE-754 bit-casting and binary128 field helpers ----

static uint32_t f32_to_bits(float x) {
  union {
    float f;
    uint32_t u;
  } v;
  v.f = x;
  return v.u;
}

static float bits_to_f32(uint32_t u) {
  union {
    float f;
    uint32_t u;
  } v;
  v.u = u;
  return v.f;
}

static uint64_t f64_to_bits(double x) {
  union {
    double f;
    uint64_t u;
  } v;
  v.f = x;
  return v.u;
}

static double bits_to_f64(uint64_t u) {
  union {
    double f;
    uint64_t u;
  } v;
  v.u = u;
  return v.f;
}

static u128 f128_sign_mask(void) { return make_u128(0x8000000000000000ull, 0ull); }
static u128 f128_abs_mask(void) { return make_u128(0x7fffffffffffffffull, 0xffffffffffffffffull); }
static u128 f128_frac_mask(void) { return make_u128(0x0000ffffffffffffull, 0xffffffffffffffffull); }
static u128 f128_implicit_bit(void) { return make_u128(0x0001000000000000ull, 0ull); }
static u128 f128_qnan_bit(void) { return make_u128(0x0000800000000000ull, 0ull); }
static u128 f128_canonical_qnan(void) { return make_u128(0x7fff800000000000ull, 0ull); }

static uint64_t f128_sign(u128 bits) { return u128_hi(bits) >> 63; }
static uint32_t f128_exp(u128 bits) { return (uint32_t)((u128_hi(bits) >> 48) & 0x7fffu); }
static u128 f128_frac(u128 bits) { return bits & f128_frac_mask(); }

static bool f128_is_nan(u128 bits) {
  return f128_exp(bits) == 0x7fffu && f128_frac(bits) != (u128)0u;
}

static u128 make_f128_zero(uint64_t sign) {
  return make_u128(sign << 63, 0ull);
}

static u128 make_f128_inf(uint64_t sign) {
  return make_u128((sign << 63) | (0x7fffull << 48), 0ull);
}

static u128 pack_raw_f128(uint64_t sign, uint32_t exp, u128 frac) {
  return make_u128((sign << 63) | ((uint64_t)exp << 48), 0ull) | (frac & f128_frac_mask());
}

// Normalize a finite, non-zero binary128 significand so its leading 1 sits at bit 112.
static u128 unpack_norm_f128(uint32_t exp, u128 frac, int32_t* out_exp) {
  if (exp != 0u) {
    *out_exp = (int32_t)exp;
    return frac | f128_implicit_bit();
  }
  unsigned int lz = clz128(frac);
  unsigned int shift = lz - 15u;
  *out_exp = 1 - (int32_t)shift;
  return shl128(frac, shift);
}

// ---- Shared IEEE-754 round-to-nearest-ties-to-even packers ----

// Packs a non-zero significand `sig` whose normal leading 1 sits at bit 113 (bits 113..1 = 113-bit
// significand, bit 0 = halfway round bit, `sticky` = any non-zero bit below bit 0).
static u128 pack_and_round_f128(uint64_t sign, int32_t exp, u128 sig, bool sticky) {
  if (sig == (u128)0u)
    return make_f128_zero(sign);

  if (exp <= 0) {
    uint32_t shift = (uint32_t)(1 - exp);
    if (shift >= 114u)
      return make_f128_zero(sign);
    sig = shr128_sticky(sig, shift, &sticky);
    u128 q = shr128(sig, 1u);
    bool round_bit = (u128_lo(sig) & 1ull) != 0ull;
    if (round_bit && (sticky || (u128_lo(q) & 1ull) != 0ull))
      q += (u128)1u;
    // If subnormal rounding carries into bit 112, bit 112 is exponent LSB = 1 (smallest normal).
    return make_u128(sign << 63, 0ull) | q;
  }

  u128 q = shr128(sig, 1u);
  bool round_bit = (u128_lo(sig) & 1ull) != 0ull;
  if (round_bit && (sticky || (u128_lo(q) & 1ull) != 0ull)) {
    q += (u128)1u;
    if (q == shl128((u128)1u, 113u)) {
      q = shr128(q, 1u);
      ++exp;
    }
  }
  if (exp >= 0x7fff)
    return make_f128_inf(sign);
  return pack_raw_f128(sign, (uint32_t)exp, q);
}

// Packs a non-zero binary32 significand `sig25` whose normal leading 1 sits at bit 24
// (bits 24..1 = 24-bit significand, bit 0 = round bit, `sticky` = any bit below bit 0).
static float pack_and_round_f32(uint32_t sign, int32_t exp, uint32_t sig25, bool sticky) {
  if (sig25 == 0u)
    return bits_to_f32(sign << 31);

  if (exp <= 0) {
    uint32_t shift = (uint32_t)(1 - exp);
    if (shift >= 25u)
      return bits_to_f32(sign << 31);
    if ((sig25 & ((1u << shift) - 1u)) != 0u)
      sticky = true;
    sig25 >>= shift;
    uint32_t q = sig25 >> 1;
    if ((sig25 & 1u) != 0u && (sticky || (q & 1u) != 0u))
      ++q;
    return bits_to_f32((sign << 31) | q);
  }

  uint32_t q = sig25 >> 1;
  if ((sig25 & 1u) != 0u && (sticky || (q & 1u) != 0u)) {
    ++q;
    if (q == (1u << 24)) {
      q >>= 1;
      ++exp;
    }
  }
  if (exp >= 255)
    return bits_to_f32((sign << 31) | 0x7f800000u);
  return bits_to_f32((sign << 31) | ((uint32_t)exp << 23) | (q & 0x7fffffu));
}

// Packs a non-zero binary64 significand `sig54` whose normal leading 1 sits at bit 53
// (bits 53..1 = 53-bit significand, bit 0 = round bit, `sticky` = any bit below bit 0).
static double pack_and_round_f64(uint64_t sign, int32_t exp, uint64_t sig54, bool sticky) {
  if (sig54 == 0ull)
    return bits_to_f64(sign << 63);

  if (exp <= 0) {
    uint32_t shift = (uint32_t)(1 - exp);
    if (shift >= 54u)
      return bits_to_f64(sign << 63);
    if ((sig54 & ((1ull << shift) - 1ull)) != 0ull)
      sticky = true;
    sig54 >>= shift;
    uint64_t q = sig54 >> 1;
    if ((sig54 & 1ull) != 0ull && (sticky || (q & 1ull) != 0ull))
      ++q;
    return bits_to_f64((sign << 63) | q);
  }

  uint64_t q = sig54 >> 1;
  if ((sig54 & 1ull) != 0ull && (sticky || (q & 1ull) != 0ull)) {
    ++q;
    if (q == (1ull << 53)) {
      q >>= 1;
      ++exp;
    }
  }
  if (exp >= 2047)
    return bits_to_f64((sign << 63) | (0x7ffull << 52));
  return bits_to_f64((sign << 63) | ((uint64_t)exp << 52) | (q & 0x000fffffffffffffull));
}

// ---- 1. Binary128 Arithmetic (5) ----

static u128 add_sub_f128(u128 a, u128 b, bool sub) {
  uint64_t sign_a = f128_sign(a);
  uint32_t exp_a = f128_exp(a);
  u128 frac_a = f128_frac(a);

  uint64_t sign_b = f128_sign(b);
  uint32_t exp_b = f128_exp(b);
  u128 frac_b = f128_frac(b);

  if (exp_a == 0x7fffu && frac_a != (u128)0u)
    return a | f128_qnan_bit();
  if (exp_b == 0x7fffu && frac_b != (u128)0u)
    return b | f128_qnan_bit();

  if (sub)
    sign_b ^= 1ull;

  bool a_inf = exp_a == 0x7fffu;
  bool b_inf = exp_b == 0x7fffu;
  if (a_inf && b_inf) {
    if (sign_a == sign_b)
      return make_f128_inf(sign_a);
    return f128_canonical_qnan();
  }
  if (a_inf)
    return make_f128_inf(sign_a);
  if (b_inf)
    return make_f128_inf(sign_b);

  bool a_zero = exp_a == 0u && frac_a == (u128)0u;
  bool b_zero = exp_b == 0u && frac_b == (u128)0u;
  if (a_zero && b_zero)
    return make_f128_zero(sign_a & sign_b);
  if (a_zero)
    return (b & f128_abs_mask()) | make_u128(sign_b << 63, 0ull);
  if (b_zero)
    return a;

  int32_t ea = 0;
  int32_t eb = 0;
  u128 sig_a = unpack_norm_f128(exp_a, frac_a, &ea);
  u128 sig_b = unpack_norm_f128(exp_b, frac_b, &eb);

  if (ea < eb || (ea == eb && sig_a < sig_b)) {
    uint64_t ts = sign_a;
    sign_a = sign_b;
    sign_b = ts;
    int32_t te = ea;
    ea = eb;
    eb = te;
    u128 tg = sig_a;
    sig_a = sig_b;
    sig_b = tg;
  }

  // Shift left by 3 bits (leading 1 at bit 115) for guard/round headroom and carry-out safety.
  sig_a = shl128(sig_a, 3u);
  sig_b = shl128(sig_b, 3u);

  uint32_t diff = (uint32_t)(ea - eb);
  bool sticky = false;
  sig_b = shr128_sticky(sig_b, diff, &sticky);

  u128 sig = 0u;
  if (sign_a == sign_b) {
    sig = sig_a + sig_b;
  } else {
    sig = sig_a - sig_b;
    if (sticky)
      sig -= (u128)1u;
  }

  if (sig == (u128)0u)
    return make_f128_zero(0ull);

  unsigned int msb = 127u - clz128(sig);
  ea += (int32_t)msb - 115;
  if (msb > 113u) {
    sig = shr128_sticky(sig, msb - 113u, &sticky);
  } else if (msb < 113u) {
    sig = shl128(sig, 113u - msb);
  }
  return pack_and_round_f128(sign_a, ea, sig, sticky);
}

u128 __addtf3(u128 a, u128 b) {
  return add_sub_f128(a, b, false);
}

u128 __subtf3(u128 a, u128 b) {
  return add_sub_f128(a, b, true);
}

u128 __multf3(u128 ab, u128 bb) {
  uint64_t sign_a = f128_sign(ab);
  uint32_t exp_a = f128_exp(ab);
  u128 frac_a = f128_frac(ab);

  uint64_t sign_b = f128_sign(bb);
  uint32_t exp_b = f128_exp(bb);
  u128 frac_b = f128_frac(bb);

  if (exp_a == 0x7fffu && frac_a != (u128)0u)
    return ab | f128_qnan_bit();
  if (exp_b == 0x7fffu && frac_b != (u128)0u)
    return bb | f128_qnan_bit();

  uint64_t sign = sign_a ^ sign_b;
  bool a_inf = exp_a == 0x7fffu;
  bool b_inf = exp_b == 0x7fffu;
  bool a_zero = exp_a == 0u && frac_a == (u128)0u;
  bool b_zero = exp_b == 0u && frac_b == (u128)0u;

  if ((a_inf && b_zero) || (b_inf && a_zero))
    return f128_canonical_qnan();
  if (a_inf || b_inf)
    return make_f128_inf(sign);
  if (a_zero || b_zero)
    return make_f128_zero(sign);

  int32_t ea = 0;
  int32_t eb = 0;
  u128 sig_a = unpack_norm_f128(exp_a, frac_a, &ea);
  u128 sig_b = unpack_norm_f128(exp_b, frac_b, &eb);

  uint64_t a_lo = u128_lo(sig_a);
  uint64_t a_hi = u128_hi(sig_a);
  uint64_t b_lo = u128_lo(sig_b);
  uint64_t b_hi = u128_hi(sig_b);

  u128 p00 = mul64_to_128(a_lo, b_lo);
  u128 p01 = mul64_to_128(a_lo, b_hi);
  u128 p10 = mul64_to_128(a_hi, b_lo);
  u128 p11 = mul64_to_128(a_hi, b_hi);

  uint64_t w0 = u128_lo(p00);
  u128 mid1 = (u128)u128_hi(p00) + (u128)u128_lo(p01) + (u128)u128_lo(p10);
  uint64_t w1 = u128_lo(mid1);
  u128 mid2 = (u128)u128_hi(mid1) + (u128)u128_hi(p01) + (u128)u128_hi(p10) + (u128)u128_lo(p11);
  uint64_t w2 = u128_lo(mid2);
  uint64_t w3 = u128_hi(mid2) + u128_hi(p11);

  u128 hi128 = make_u128(w3, w2);
  u128 lo128 = make_u128(w1, w0);

  int32_t exp = ea + eb - 16383;
  u128 sig = 0u;
  bool sticky = false;
  if ((w3 >> 33) != 0ull) {
    // Product is in [2^225, 2^226): shift right by 112 so bit 225 lands at bit 113.
    ++exp;
    sig = shl128(hi128, 16u) | shr128(lo128, 112u);
    sticky = (lo128 & f128_frac_mask()) != (u128)0u;
  } else {
    // Product is in [2^224, 2^225): shift right by 111 so bit 224 lands at bit 113.
    sig = shl128(hi128, 17u) | shr128(lo128, 111u);
    sticky = (lo128 & make_u128(0x00007fffffffffffull, 0xffffffffffffffffull)) != (u128)0u;
  }
  return pack_and_round_f128(sign, exp, sig, sticky);
}

u128 __divtf3(u128 ab, u128 bb) {
  uint64_t sign_a = f128_sign(ab);
  uint32_t exp_a = f128_exp(ab);
  u128 frac_a = f128_frac(ab);

  uint64_t sign_b = f128_sign(bb);
  uint32_t exp_b = f128_exp(bb);
  u128 frac_b = f128_frac(bb);

  if (exp_a == 0x7fffu && frac_a != (u128)0u)
    return ab | f128_qnan_bit();
  if (exp_b == 0x7fffu && frac_b != (u128)0u)
    return bb | f128_qnan_bit();

  uint64_t sign = sign_a ^ sign_b;
  bool a_inf = exp_a == 0x7fffu;
  bool b_inf = exp_b == 0x7fffu;
  bool a_zero = exp_a == 0u && frac_a == (u128)0u;
  bool b_zero = exp_b == 0u && frac_b == (u128)0u;

  if ((a_inf && b_inf) || (a_zero && b_zero))
    return f128_canonical_qnan();
  if (a_inf || b_zero)
    return make_f128_inf(sign);
  if (a_zero || b_inf)
    return make_f128_zero(sign);

  int32_t ea = 0;
  int32_t eb = 0;
  u128 sig_a = unpack_norm_f128(exp_a, frac_a, &ea);
  u128 sig_b = unpack_norm_f128(exp_b, frac_b, &eb);

  int32_t exp = ea - eb + 16383;
  if (sig_a < sig_b) {
    sig_a = shl128(sig_a, 1u);
    --exp;
  }

  // Exact 114-bit restoring binary division (bit 113 = implicit 1, bits 112..1 = frac, bit 0 = round).
  u128 rem = sig_a;
  u128 quot = 0u;
  for (unsigned int i = 0u; i < 114u; ++i) {
    quot = shl128(quot, 1u);
    if (rem >= sig_b) {
      rem -= sig_b;
      quot |= (u128)1u;
    }
    rem = shl128(rem, 1u);
  }
  bool sticky = rem != (u128)0u;
  return pack_and_round_f128(sign, exp, quot, sticky);
}

u128 __negtf2(u128 a) {
  return a ^ f128_sign_mask();
}

// ---- 2. Binary128 Comparisons (8) ----

static int cmp_f128(u128 ab, u128 bb, int unordered_ret) {
  if (f128_is_nan(ab) || f128_is_nan(bb))
    return unordered_ret;

  u128 a_abs = ab & f128_abs_mask();
  u128 b_abs = bb & f128_abs_mask();
  if (a_abs == (u128)0u && b_abs == (u128)0u)
    return 0;
  if (ab == bb)
    return 0;

  uint64_t sign_a = f128_sign(ab);
  uint64_t sign_b = f128_sign(bb);
  if (sign_a != sign_b)
    return sign_a != 0ull ? -1 : 1;
  if (sign_a == 0ull)
    return a_abs < b_abs ? -1 : 1;
  return a_abs > b_abs ? -1 : 1;
}

int __eqtf2(u128 a, u128 b) { return cmp_f128(a, b, 1); }
int __netf2(u128 a, u128 b) { return cmp_f128(a, b, 1); }
int __lttf2(u128 a, u128 b) { return cmp_f128(a, b, 1); }
int __letf2(u128 a, u128 b) { return cmp_f128(a, b, 1); }
int __cmptf2(u128 a, u128 b) { return cmp_f128(a, b, 1); }
int __gttf2(u128 a, u128 b) { return cmp_f128(a, b, -1); }
int __getf2(u128 a, u128 b) { return cmp_f128(a, b, -1); }

int __unordtf2(u128 a, u128 b) {
  return (f128_is_nan(a) || f128_is_nan(b)) ? 1 : 0;
}

// ---- 3. Binary128 <-> Float / Double Conversions (4) ----

static u128 extend_f32_to_f128_bits(float a) {
  uint32_t bits = f32_to_bits(a);
  uint64_t sign = (uint64_t)(bits >> 31);
  uint32_t exp = (bits >> 23) & 0xffu;
  uint32_t frac = bits & 0x7fffffu;

  if (exp == 0xffu) {
    if (frac == 0u)
      return make_f128_inf(sign);
    return pack_raw_f128(sign, 0x7fffu, shl128((u128)(frac | (1u << 22)), 89u));
  }
  if (exp == 0u) {
    if (frac == 0u)
      return make_f128_zero(sign);
    unsigned int lz = (unsigned int)__builtin_clz(frac);
    unsigned int shift = lz - 8u;
    uint32_t norm_frac = (frac << shift) & 0x7fffffu;
    uint32_t exp128 = 16257u - shift;
    return pack_raw_f128(sign, exp128, shl128((u128)norm_frac, 89u));
  }
  return pack_raw_f128(sign, exp + 16256u, shl128((u128)frac, 89u));
}

static u128 extend_f64_to_f128_bits(double a) {
  uint64_t bits = f64_to_bits(a);
  uint64_t sign = bits >> 63;
  uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffu);
  uint64_t frac = bits & 0x000fffffffffffffull;

  if (exp == 0x7ffu) {
    if (frac == 0ull)
      return make_f128_inf(sign);
    return pack_raw_f128(sign, 0x7fffu, shl128((u128)(frac | (1ull << 51)), 60u));
  }
  if (exp == 0u) {
    if (frac == 0ull)
      return make_f128_zero(sign);
    unsigned int lz = (unsigned int)__builtin_clzll(frac);
    unsigned int shift = lz - 11u;
    uint64_t norm_frac = (frac << shift) & 0x000fffffffffffffull;
    uint32_t exp128 = 15361u - shift;
    return pack_raw_f128(sign, exp128, shl128((u128)norm_frac, 60u));
  }
  return pack_raw_f128(sign, exp + 15360u, shl128((u128)frac, 60u));
}

u128 __extendsftf2(float a) {
  return extend_f32_to_f128_bits(a);
}

u128 __extenddftf2(double a) {
  return extend_f64_to_f128_bits(a);
}

float __trunctfsf2(u128 bits) {
  uint32_t sign = (uint32_t)f128_sign(bits);
  uint32_t exp = f128_exp(bits);
  u128 frac = f128_frac(bits);

  if (exp == 0x7fffu) {
    if (frac == (u128)0u)
      return bits_to_f32((sign << 31) | 0x7f800000u);
    uint32_t payload = (uint32_t)u128_lo(shr128(frac, 89u));
    return bits_to_f32((sign << 31) | 0x7fc00000u | payload);
  }
  if (exp == 0u)
    return bits_to_f32(sign << 31);

  int32_t exp32 = (int32_t)exp - 16383 + 127;
  uint32_t sig25 = (1u << 24) | (uint32_t)u128_lo(shr128(frac, 88u));
  bool sticky = (frac & make_u128(0x0000000000ffffffull, 0xffffffffffffffffull)) != (u128)0u;
  return pack_and_round_f32(sign, exp32, sig25, sticky);
}

double __trunctfdf2(u128 bits) {
  uint64_t sign = f128_sign(bits);
  uint32_t exp = f128_exp(bits);
  u128 frac = f128_frac(bits);

  if (exp == 0x7fffu) {
    if (frac == (u128)0u)
      return bits_to_f64((sign << 63) | (0x7ffull << 52));
    uint64_t payload = u128_lo(shr128(frac, 60u));
    return bits_to_f64((sign << 63) | 0x7ff8000000000000ull | payload);
  }
  if (exp == 0u)
    return bits_to_f64(sign << 63);

  int32_t exp64 = (int32_t)exp - 16383 + 1023;
  uint64_t sig54 = (1ull << 53) | u128_lo(shr128(frac, 59u));
  bool sticky = (u128_lo(frac) & ((1ull << 59) - 1ull)) != 0ull;
  return pack_and_round_f64(sign, exp64, sig54, sticky);
}

// ---- 4. Integer <-> Binary128 Conversions (12) ----

static u128 u128_to_f128_bits(u128 mag, uint64_t sign) {
  if (mag == (u128)0u)
    return make_f128_zero(0ull);
  unsigned int msb = 127u - clz128(mag);
  int32_t exp = 16383 + (int32_t)msb;
  bool sticky = false;
  u128 sig = 0u;
  if (msb <= 113u) {
    sig = shl128(mag, 113u - msb);
  } else {
    sig = shr128_sticky(mag, msb - 113u, &sticky);
  }
  return pack_and_round_f128(sign, exp, sig, sticky);
}

u128 __floatunsitf(uint32_t a) {
  return u128_to_f128_bits((u128)a, 0ull);
}

u128 __floatsitf(int32_t a) {
  uint32_t ua = (uint32_t)a;
  uint64_t sign = (uint64_t)(ua >> 31);
  if (sign != 0ull)
    ua = (uint32_t)0u - ua;
  return u128_to_f128_bits((u128)ua, sign);
}

u128 __floatunditf(uint64_t a) {
  return u128_to_f128_bits((u128)a, 0ull);
}

u128 __floatditf(int64_t a) {
  uint64_t ua = (uint64_t)a;
  uint64_t sign = ua >> 63;
  if (sign != 0ull)
    ua = 0ull - ua;
  return u128_to_f128_bits((u128)ua, sign);
}

u128 __floatuntitf(u128 a) {
  return u128_to_f128_bits(a, 0ull);
}

u128 __floattitf(i128 a) {
  u128 ua = (u128)a;
  uint64_t sign = u128_hi(ua) >> 63;
  if (sign != 0ull)
    ua = (u128)0u - ua;
  return u128_to_f128_bits(ua, sign);
}

static u128 f128_bits_to_unsigned(u128 bits, unsigned int max_bits) {
  uint64_t sign = f128_sign(bits);
  uint32_t exp = f128_exp(bits);
  u128 frac = f128_frac(bits);
  u128 max_val = (max_bits == 128u) ? ~(u128)0u : (shl128((u128)1u, max_bits) - (u128)1u);

  if (exp == 0x7fffu) {
    if (frac != (u128)0u)
      return (u128)0u;
    return sign != 0ull ? (u128)0u : max_val;
  }
  if (sign != 0ull)
    return (u128)0u;

  int32_t e = (int32_t)exp - 16383;
  if (e < 0)
    return (u128)0u;
  if ((uint32_t)e >= max_bits)
    return max_val;

  u128 sig = frac | f128_implicit_bit();
  if (e >= 112)
    return shl128(sig, (uint32_t)(e - 112));
  return shr128(sig, (uint32_t)(112 - e));
}

static u128 f128_bits_to_signed(u128 bits, unsigned int max_bits) {
  uint64_t sign = f128_sign(bits);
  uint32_t exp = f128_exp(bits);
  u128 frac = f128_frac(bits);
  u128 min_mag = shl128((u128)1u, max_bits - 1u);
  u128 max_pos = min_mag - (u128)1u;
  u128 min_bits = (u128)0u - min_mag;

  if (exp == 0x7fffu) {
    if (frac != (u128)0u)
      return (u128)0u;
    return sign != 0ull ? min_bits : max_pos;
  }

  int32_t e = (int32_t)exp - 16383;
  if (e < 0)
    return (u128)0u;
  if ((uint32_t)e >= max_bits - 1u)
    return sign != 0ull ? min_bits : max_pos;

  u128 sig = frac | f128_implicit_bit();
  u128 mag = (e >= 112) ? shl128(sig, (uint32_t)(e - 112)) : shr128(sig, (uint32_t)(112 - e));
  return sign != 0ull ? ((u128)0u - mag) : mag;
}

uint32_t __fixunstfsi(u128 a) {
  return (uint32_t)u128_lo(f128_bits_to_unsigned(a, 32u));
}

int32_t __fixtfsi(u128 a) {
  return (int32_t)(uint32_t)u128_lo(f128_bits_to_signed(a, 32u));
}

uint64_t __fixunstfdi(u128 a) {
  return u128_lo(f128_bits_to_unsigned(a, 64u));
}

int64_t __fixtfdi(u128 a) {
  return (int64_t)u128_lo(f128_bits_to_signed(a, 64u));
}

u128 __fixunstfti(u128 a) {
  return f128_bits_to_unsigned(a, 128u);
}

i128 __fixtfti(u128 a) {
  return (i128)f128_bits_to_signed(a, 128u);
}

// ---- 5. Float / Double <-> 128-bit Integer Conversions (8) ----

i128 __fixsfti(float a) {
  return (i128)f128_bits_to_signed(extend_f32_to_f128_bits(a), 128u);
}

i128 __fixdfti(double a) {
  return (i128)f128_bits_to_signed(extend_f64_to_f128_bits(a), 128u);
}

u128 __fixunssfti(float a) {
  return f128_bits_to_unsigned(extend_f32_to_f128_bits(a), 128u);
}

u128 __fixunsdfti(double a) {
  return f128_bits_to_unsigned(extend_f64_to_f128_bits(a), 128u);
}

static float u128_to_f32(u128 mag, uint32_t sign) {
  if (mag == (u128)0u)
    return bits_to_f32(0u);
  unsigned int msb = 127u - clz128(mag);
  int32_t exp32 = 127 + (int32_t)msb;
  bool sticky = false;
  uint32_t sig25 = 0u;
  if (msb <= 24u) {
    sig25 = (uint32_t)u128_lo(mag) << (24u - msb);
  } else {
    sig25 = (uint32_t)u128_lo(shr128_sticky(mag, msb - 24u, &sticky));
  }
  return pack_and_round_f32(sign, exp32, sig25, sticky);
}

static double u128_to_f64(u128 mag, uint64_t sign) {
  if (mag == (u128)0u)
    return bits_to_f64(0ull);
  unsigned int msb = 127u - clz128(mag);
  int32_t exp64 = 1023 + (int32_t)msb;
  bool sticky = false;
  uint64_t sig54 = 0ull;
  if (msb <= 53u) {
    sig54 = u128_lo(mag) << (53u - msb);
  } else {
    sig54 = u128_lo(shr128_sticky(mag, msb - 53u, &sticky));
  }
  return pack_and_round_f64(sign, exp64, sig54, sticky);
}

float __floatuntisf(u128 a) {
  return u128_to_f32(a, 0u);
}

float __floattisf(i128 a) {
  u128 ua = (u128)a;
  uint32_t sign = (uint32_t)(u128_hi(ua) >> 63);
  if (sign != 0u)
    ua = (u128)0u - ua;
  return u128_to_f32(ua, sign);
}

double __floatuntidf(u128 a) {
  return u128_to_f64(a, 0ull);
}

double __floattidf(i128 a) {
  u128 ua = (u128)a;
  uint64_t sign = u128_hi(ua) >> 63;
  if (sign != 0ull)
    ua = (u128)0u - ua;
  return u128_to_f64(ua, sign);
}
