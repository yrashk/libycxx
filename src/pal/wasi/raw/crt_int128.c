// libycxx raw WASI preview 1 CRT: 128-bit integer compiler-rt helpers required on WebAssembly
// without an external libclang_rt.builtins.a (used by floating-point <charconv>, <print>, and
// consumer __int128 arithmetic). All bit manipulations operate on unsigned types (UB-free).
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef __int128 i128;
typedef unsigned __int128 u128;

static u128 make_u128(uint64_t hi, uint64_t lo) {
  return ((u128)hi << 64) | (u128)lo;
}

static uint64_t u128_lo(u128 x) { return (uint64_t)x; }
static uint64_t u128_hi(u128 x) { return (uint64_t)(x >> 64); }

static u128 shl128(u128 x, unsigned int s) {
  s &= 127u;
  if (s == 0u)
    return x;
  uint64_t lo = u128_lo(x);
  uint64_t hi = u128_hi(x);
  if (s >= 64u)
    return make_u128(lo << (s - 64u), 0u);
  return make_u128((hi << s) | (lo >> (64u - s)), lo << s);
}

static u128 shr128(u128 x, unsigned int s) {
  s &= 127u;
  if (s == 0u)
    return x;
  uint64_t lo = u128_lo(x);
  uint64_t hi = u128_hi(x);
  if (s >= 64u)
    return make_u128(0u, hi >> (s - 64u));
  return make_u128(hi >> s, (lo >> s) | (hi << (64u - s)));
}

static unsigned int clz128(u128 x) {
  uint64_t hi = u128_hi(x);
  if (hi != 0u)
    return (unsigned int)__builtin_clzll(hi);
  uint64_t lo = u128_lo(x);
  if (lo != 0u)
    return 64u + (unsigned int)__builtin_clzll(lo);
  return 128u;
}

static u128 udivmod128(u128 n, u128 d, u128* rem_out) {
  if (d == 0)
    __builtin_trap();
  if (n < d) {
    if (rem_out != NULL)
      *rem_out = n;
    return 0;
  }
  if (n == d) {
    if (rem_out != NULL)
      *rem_out = 0;
    return 1;
  }
  if (u128_hi(n) == 0u) {
    uint64_t nl = u128_lo(n);
    uint64_t dl = u128_lo(d);
    if (rem_out != NULL)
      *rem_out = (u128)(nl % dl);
    return (u128)(nl / dl);
  }

  unsigned int shift = clz128(d) - clz128(n);
  u128 denom = shl128(d, shift);
  u128 quot = 0;
  u128 rem = n;
  for (unsigned int i = 0; i <= shift; ++i) {
    quot = shl128(quot, 1u);
    if (rem >= denom) {
      rem -= denom;
      quot |= (u128)1u;
    }
    denom = shr128(denom, 1u);
  }
  if (rem_out != NULL)
    *rem_out = rem;
  return quot;
}

i128 __multi3(i128 a, i128 b) {
  u128 ua = (u128)a;
  u128 ub = (u128)b;
  uint64_t alo = u128_lo(ua);
  uint64_t ahi = u128_hi(ua);
  uint64_t blo = u128_lo(ub);
  uint64_t bhi = u128_hi(ub);
  uint64_t a0 = alo & 0xffffffffull;
  uint64_t a1 = alo >> 32;
  uint64_t b0 = blo & 0xffffffffull;
  uint64_t b1 = blo >> 32;
  uint64_t p00 = a0 * b0;
  uint64_t p01 = a0 * b1;
  uint64_t p10 = a1 * b0;
  uint64_t p11 = a1 * b1;
  uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffull) + (p10 & 0xffffffffull);
  uint64_t lo = (p00 & 0xffffffffull) | (mid << 32);
  uint64_t hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32) + alo * bhi + ahi * blo;
  return (i128)make_u128(hi, lo);
}

i128 __ashlti3(i128 a, int b) {
  return (i128)shl128((u128)a, (unsigned int)b);
}

i128 __lshrti3(i128 a, int b) {
  return (i128)shr128((u128)a, (unsigned int)b);
}

i128 __ashrti3(i128 a, int b) {
  unsigned int s = (unsigned int)b & 127u;
  if (s == 0u)
    return a;
  u128 ua = (u128)a;
  uint64_t lo = u128_lo(ua);
  uint64_t hi = u128_hi(ua);
  uint64_t sign_fill = (hi >> 63) != 0u ? ~(uint64_t)0 : 0u;
  if (s >= 64u) {
    uint64_t new_lo = (hi >> (s - 64u)) | (s == 64u ? 0u : (sign_fill << (128u - s)));
    return (i128)make_u128(sign_fill, new_lo);
  }
  uint64_t new_lo = (lo >> s) | (hi << (64u - s));
  uint64_t new_hi = (hi >> s) | (sign_fill << (64u - s));
  return (i128)make_u128(new_hi, new_lo);
}

u128 __udivti3(u128 a, u128 b) {
  return udivmod128(a, b, NULL);
}

u128 __umodti3(u128 a, u128 b) {
  u128 rem = 0;
  (void)udivmod128(a, b, &rem);
  return rem;
}

i128 __divti3(i128 a, i128 b) {
  u128 ua = (u128)a;
  u128 ub = (u128)b;
  bool neg_a = (u128_hi(ua) >> 63) != 0u;
  bool neg_b = (u128_hi(ub) >> 63) != 0u;
  if (neg_a)
    ua = (u128)0 - ua;
  if (neg_b)
    ub = (u128)0 - ub;
  u128 q = udivmod128(ua, ub, NULL);
  if (neg_a != neg_b)
    q = (u128)0 - q;
  return (i128)q;
}

i128 __modti3(i128 a, i128 b) {
  u128 ua = (u128)a;
  u128 ub = (u128)b;
  bool neg_a = (u128_hi(ua) >> 63) != 0u;
  bool neg_b = (u128_hi(ub) >> 63) != 0u;
  if (neg_a)
    ua = (u128)0 - ua;
  if (neg_b)
    ub = (u128)0 - ub;
  u128 rem = 0;
  (void)udivmod128(ua, ub, &rem);
  if (neg_a)
    rem = (u128)0 - rem;
  return (i128)rem;
}

static void umul64_full(uint64_t a, uint64_t b, uint64_t* hi_out, uint64_t* lo_out) {
  uint64_t a0 = a & 0xffffffffull;
  uint64_t a1 = a >> 32;
  uint64_t b0 = b & 0xffffffffull;
  uint64_t b1 = b >> 32;
  uint64_t p00 = a0 * b0;
  uint64_t p01 = a0 * b1;
  uint64_t p10 = a1 * b0;
  uint64_t p11 = a1 * b1;
  uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffull) + (p10 & 0xffffffffull);
  *lo_out = (p00 & 0xffffffffull) | (mid << 32);
  *hi_out = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

i128 __muloti4(i128 a, i128 b, int* overflow) {
  u128 ua = (u128)a;
  u128 ub = (u128)b;
  if (ua == 0 || ub == 0) {
    *overflow = 0;
    return 0;
  }
  bool neg_a = (u128_hi(ua) >> 63) != 0u;
  bool neg_b = (u128_hi(ub) >> 63) != 0u;
  u128 mag_a = neg_a ? ((u128)0 - ua) : ua;
  u128 mag_b = neg_b ? ((u128)0 - ub) : ub;

  uint64_t alo = u128_lo(mag_a);
  uint64_t ahi = u128_hi(mag_a);
  uint64_t blo = u128_lo(mag_b);
  uint64_t bhi = u128_hi(mag_b);

  uint64_t p0_hi = 0, p0_lo = 0;
  uint64_t p1_hi = 0, p1_lo = 0;
  uint64_t p2_hi = 0, p2_lo = 0;
  umul64_full(alo, blo, &p0_hi, &p0_lo);
  umul64_full(alo, bhi, &p1_hi, &p1_lo);
  umul64_full(ahi, blo, &p2_hi, &p2_lo);

  uint64_t w1 = p0_hi + p1_lo;
  uint64_t c1 = (w1 < p0_hi) ? 1ull : 0ull;
  uint64_t w1b = w1 + p2_lo;
  uint64_t c2 = (w1b < w1) ? 1ull : 0ull;
  uint64_t res_lo = p0_lo;
  uint64_t res_hi = w1b;

  bool hi_nonzero = (ahi != 0u && bhi != 0u) || (p1_hi != 0u) || (p2_hi != 0u) || (c1 != 0u) || (c2 != 0u);
  bool neg_res = (neg_a != neg_b);
  bool ov = hi_nonzero;
  if (!ov) {
    if (!neg_res) {
      ov = (res_hi >> 63) != 0u;
    } else {
      ov = (res_hi > (1ull << 63)) || (res_hi == (1ull << 63) && res_lo != 0u);
    }
  }
  *overflow = ov ? 1 : 0;

  u128 prod = make_u128(res_hi, res_lo);
  if (neg_res)
    prod = (u128)0 - prod;
  return (i128)prod;
}
