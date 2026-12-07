// wasm64-wasip1 runtime test: IEEE-754 binary128 (long double) and float/double <-> 128-bit
// integer soft-float builtins (crt_float128.c). Volatile inputs prevent constant folding so all
// runtime helpers execute under wasmtime.
#include <ycxx/pal.h>

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>

static_assert(sizeof(long double) == 16);
static_assert(std::numeric_limits<long double>::digits == 113);

using i128 = __int128;
using u128 = unsigned __int128;

extern "C" {
int __eqtf2(long double, long double);
int __netf2(long double, long double);
int __lttf2(long double, long double);
int __letf2(long double, long double);
int __cmptf2(long double, long double);
int __gttf2(long double, long double);
int __getf2(long double, long double);
int __unordtf2(long double, long double);
long double __negtf2(long double);
}

static void check(bool cond, int code) {
  if (!cond)
    ycxx_pal_exit(code);
}

static u128 make_u128(std::uint64_t hi, std::uint64_t lo) {
  return (static_cast<u128>(hi) << 64) | static_cast<u128>(lo);
}

static u128 ld_bits(long double x) {
  u128 u = 0;
  std::memcpy(&u, &x, sizeof u);
  return u;
}

static long double bits_ld(u128 u) {
  long double x = 0.0L;
  std::memcpy(&x, &u, sizeof x);
  return x;
}

static std::uint32_t f32_bits(float x) {
  std::uint32_t u = 0;
  std::memcpy(&u, &x, sizeof u);
  return u;
}

static float bits_f32(std::uint32_t u) {
  float x = 0.0f;
  std::memcpy(&x, &u, sizeof x);
  return x;
}

static std::uint64_t f64_bits(double x) {
  std::uint64_t u = 0;
  std::memcpy(&u, &x, sizeof u);
  return u;
}

static double bits_f64(std::uint64_t u) {
  double x = 0.0;
  std::memcpy(&x, &u, sizeof x);
  return x;
}

static bool is_ld_nan(long double x) {
  u128 b = ld_bits(x);
  std::uint64_t hi = static_cast<std::uint64_t>(b >> 64);
  std::uint64_t lo = static_cast<std::uint64_t>(b);
  std::uint32_t exp = static_cast<std::uint32_t>((hi >> 48) & 0x7fffu);
  return exp == 0x7fffu && ((hi & 0x0000ffffffffffffull) != 0ull || lo != 0ull);
}

// Volatile wrappers prevent compile-time folding.
static long double v_add(long double a, long double b) {
  volatile long double va = a, vb = b;
  return va + vb;
}
static long double v_sub(long double a, long double b) {
  volatile long double va = a, vb = b;
  return va - vb;
}
static long double v_mul(long double a, long double b) {
  volatile long double va = a, vb = b;
  return va * vb;
}
static long double v_div(long double a, long double b) {
  volatile long double va = a, vb = b;
  return va / vb;
}

int main() {
  const long double pos0 = bits_ld(make_u128(0x0000000000000000ull, 0ull));
  const long double neg0 = bits_ld(make_u128(0x8000000000000000ull, 0ull));
  const long double pos_inf = bits_ld(make_u128(0x7fff000000000000ull, 0ull));
  const long double neg_inf = bits_ld(make_u128(0xffff000000000000ull, 0ull));
  const long double qnan = bits_ld(make_u128(0x7fff800000000000ull, 0ull));
  const long double one = bits_ld(make_u128(0x3fff000000000000ull, 0ull));
  const long double two = bits_ld(make_u128(0x4000000000000000ull, 0ull));
  const long double min_sub = bits_ld(make_u128(0ull, 1ull));
  const long double max_sub = bits_ld(make_u128(0x0000ffffffffffffull, 0xffffffffffffffffull));
  const long double min_norm = bits_ld(make_u128(0x0001000000000000ull, 0ull));
  const long double max_fin = bits_ld(make_u128(0x7ffeffffffffffffull, 0xffffffffffffffffull));

  // 1. Signed zero, Inf, NaN, and negation arithmetic
  {
    check(ld_bits(v_add(pos0, pos0)) == ld_bits(pos0), 1);
    check(ld_bits(v_add(neg0, neg0)) == ld_bits(neg0), 2);
    check(ld_bits(v_add(pos0, neg0)) == ld_bits(pos0), 3);
    check(ld_bits(v_add(neg0, pos0)) == ld_bits(pos0), 4);
    check(ld_bits(v_sub(pos0, neg0)) == ld_bits(pos0), 5);
    check(ld_bits(v_sub(neg0, pos0)) == ld_bits(neg0), 6);
    check(ld_bits(v_sub(neg0, neg0)) == ld_bits(pos0), 7);
    check(ld_bits(v_sub(one, one)) == ld_bits(pos0), 8);
    check(ld_bits(v_add(-one, one)) == ld_bits(pos0), 9);

    check(ld_bits(v_add(pos_inf, one)) == ld_bits(pos_inf), 10);
    check(ld_bits(v_add(pos_inf, pos_inf)) == ld_bits(pos_inf), 11);
    check(is_ld_nan(v_add(pos_inf, neg_inf)), 12);
    check(is_ld_nan(v_sub(pos_inf, pos_inf)), 13);
    check(is_ld_nan(v_add(qnan, one)), 14);
    check(is_ld_nan(v_sub(one, qnan)), 15);

    check(ld_bits(v_mul(neg0, one)) == ld_bits(neg0), 16);
    check(ld_bits(v_mul(neg0, -one)) == ld_bits(pos0), 17);
    check(is_ld_nan(v_mul(pos0, pos_inf)), 18);
    check(is_ld_nan(v_mul(neg_inf, neg0)), 19);
    check(ld_bits(v_mul(pos_inf, -two)) == ld_bits(neg_inf), 20);
    check(ld_bits(v_mul(max_fin, two)) == ld_bits(pos_inf), 21);

    check(ld_bits(v_div(one, pos0)) == ld_bits(pos_inf), 22);
    check(ld_bits(v_div(one, neg0)) == ld_bits(neg_inf), 23);
    check(ld_bits(v_div(neg0, one)) == ld_bits(neg0), 24);
    check(ld_bits(v_div(neg0, -one)) == ld_bits(pos0), 25);
    check(is_ld_nan(v_div(pos0, pos0)), 26);
    check(is_ld_nan(v_div(pos_inf, neg_inf)), 27);
    check(ld_bits(v_div(one, neg_inf)) == ld_bits(neg0), 28);

    volatile long double v_one = one;
    check(ld_bits(__negtf2(v_one)) == make_u128(0xbfff000000000000ull, 0ull), 29);
    volatile long double v_pos0 = pos0;
    check(ld_bits(__negtf2(v_pos0)) == ld_bits(neg0), 30);
  }

  // 2. Binary128 exact rounding (ties-to-even), subtraction borrow-on-sticky, and subnormals
  {
    // 1.0L + 2^-113 = exact halfway between 1.0L (even) and 1.0L + 2^-112 (odd) -> 1.0L
    const long double eps_half = bits_ld(make_u128(0x3f8e000000000000ull, 0ull)); // 2^-113
    const long double eps_tiny = bits_ld(make_u128(0x3f37000000000000ull, 0ull)); // 2^-200
    const long double one_plus_ulp = bits_ld(make_u128(0x3fff000000000000ull, 1ull));
    const long double one_minus_ulp = bits_ld(make_u128(0x3ffeffffffffffffull, 0xffffffffffffffffull));

    check(ld_bits(v_add(one, eps_half)) == ld_bits(one), 40);
    check(ld_bits(v_add(one_plus_ulp, eps_half)) == make_u128(0x3fff000000000000ull, 2ull), 41);
    check(ld_bits(v_add(one, v_add(eps_half, eps_tiny))) == ld_bits(one_plus_ulp), 42);

    // Subtraction borrow-on-sticky at 1.0L - 2^-114 (exact halfway to 1 - 2^-113):
    const long double half_below = bits_ld(make_u128(0x3f8d000000000000ull, 0ull)); // 2^-114
    check(ld_bits(v_sub(one, half_below)) == ld_bits(one), 43); // ties to even (1.0L)
    check(ld_bits(v_sub(one, v_add(half_below, eps_tiny))) == ld_bits(one_minus_ulp), 44);
    check(ld_bits(v_sub(one, v_sub(half_below, eps_tiny))) == ld_bits(one), 45);

    // Subnormal add/sub/mul/div & ties-to-even
    check(ld_bits(v_add(min_sub, min_sub)) == make_u128(0ull, 2ull), 46);
    check(ld_bits(v_add(max_sub, min_sub)) == ld_bits(min_norm), 47);
    check(ld_bits(v_sub(min_norm, min_sub)) == ld_bits(max_sub), 48);
    check(ld_bits(v_div(min_sub, two)) == ld_bits(pos0), 49);
    check(ld_bits(v_div(bits_ld(make_u128(0ull, 3ull)), two)) == make_u128(0ull, 2ull), 50);
    check(ld_bits(v_div(bits_ld(make_u128(0ull, 5ull)), two)) == make_u128(0ull, 2ull), 51);
    check(ld_bits(v_div(bits_ld(make_u128(0ull, 7ull)), two)) == make_u128(0ull, 4ull), 52);
    check(ld_bits(v_mul(min_sub, bits_ld(make_u128(0x3ffe000000000000ull, 0ull)))) == ld_bits(pos0), 53);
    check(ld_bits(v_mul(-min_sub, min_sub)) == ld_bits(neg0), 54);

    // Exact repeating binary fractions: 1/3 and 5/3
    const long double three = bits_ld(make_u128(0x4000800000000000ull, 0ull));
    const long double five = bits_ld(make_u128(0x4001400000000000ull, 0ull));
    check(ld_bits(v_div(one, three)) == make_u128(0x3ffd555555555555ull, 0x5555555555555555ull), 55);
    check(ld_bits(v_div(five, three)) == make_u128(0x3fffaaaaaaaaaaaaull, 0xaaaaaaaaaaaaaaabull), 56);
    // Multiplication with 113-bit operands producing non-trivial carry/sticky
    check(ld_bits(v_mul(v_div(one, three), three)) == ld_bits(one), 57);
  }

  // 3. All 8 comparison builtins + C++ comparison operators (including -0 == +0 and NaN)
  {
    volatile long double a = one, b = two, pz = pos0, nz = neg0, nan_v = qnan;
    check(a < b && a <= b && a <= a && !(b < a) && !(b <= a), 60);
    check(b > a && b >= a && b >= b && !(a > b) && !(a >= b), 61);
    check(a == a && a != b && !(a != a) && !(a == b), 62);
    check(pz == nz && !(pz != nz) && !(pz < nz) && !(nz < pz) && (pz <= nz) && (nz >= pz), 63);
    check(!(nan_v == nan_v) && (nan_v != nan_v) && !(nan_v < a) && !(nan_v <= a) &&
              !(nan_v > a) && !(nan_v >= a) && !(a < nan_v) && !(a > nan_v),
          64);
    check(std::isnan(static_cast<long double>(nan_v)) && !std::isnan(static_cast<long double>(a)), 65);

    // Direct ABI return-value contract check on NaN and ordered inputs
    check(__eqtf2(pz, nz) == 0 && __netf2(pz, nz) == 0, 66);
    check(__eqtf2(nan_v, a) != 0 && __netf2(nan_v, a) != 0, 67);
    check(__lttf2(nan_v, a) > 0 && __letf2(nan_v, a) > 0 && __cmptf2(nan_v, a) > 0, 68);
    check(__gttf2(nan_v, a) < 0 && __getf2(nan_v, a) < 0, 69);
    check(__unordtf2(nan_v, a) != 0 && __unordtf2(a, nan_v) != 0 && __unordtf2(a, b) == 0, 70);
    check(__lttf2(-two, -one) < 0 && __gttf2(-one, -two) > 0, 71);
    check(__lttf2(neg_inf, pos_inf) < 0 && __eqtf2(pos_inf, pos_inf) == 0, 72);
  }

  // 4. float / double <-> long double conversions (including subnormals, rounding, overflow)
  {
    volatile float f_sub = bits_f32(0x00000001u); // 2^-149
    volatile float f_neg0 = bits_f32(0x80000000u);
    volatile float f_inf = bits_f32(0x7f800000u);
    volatile float f_nan = bits_f32(0x7fc00001u);
    long double ld_fsub = static_cast<long double>(f_sub);
    check(ld_bits(ld_fsub) == make_u128(0x3f6a000000000000ull, 0ull), 80); // 16383 - 149 = 0x3f6a
    check(ld_bits(static_cast<long double>(f_neg0)) == ld_bits(neg0), 81);
    check(ld_bits(static_cast<long double>(f_inf)) == ld_bits(pos_inf), 82);
    check(is_ld_nan(static_cast<long double>(f_nan)), 83);

    volatile double d_sub = bits_f64(0x0000000000000001ull); // 2^-1074
    volatile double d_neg0 = bits_f64(0x8000000000000000ull);
    volatile double d_inf = bits_f64(0xfff0000000000000ull);
    volatile double d_nan = bits_f64(0x7ff8000000000001ull);
    long double ld_dsub = static_cast<long double>(d_sub);
    check(ld_bits(ld_dsub) == make_u128(0x3bcd000000000000ull, 0ull), 84); // 16383 - 1074 = 0x3bcd
    check(ld_bits(static_cast<long double>(d_neg0)) == ld_bits(neg0), 85);
    check(ld_bits(static_cast<long double>(d_inf)) == ld_bits(neg_inf), 86);
    check(is_ld_nan(static_cast<long double>(d_nan)), 87);

    // Narrowing back to float / double: exact subnormals, ties-to-even, overflow, underflow
    volatile long double v_fsub = ld_fsub;
    volatile long double v_dsub = ld_dsub;
    volatile long double v_max = max_fin;
    volatile long double v_min = -min_norm;
    check(f32_bits(static_cast<float>(v_fsub)) == 0x00000001u, 88);
    check(f64_bits(static_cast<double>(v_dsub)) == 0x0000000000000001ull, 89);
    check(f32_bits(static_cast<float>(v_max)) == 0x7f800000u, 90);
    check(f64_bits(static_cast<double>(v_max)) == 0x7ff0000000000000ull, 91);
    check(f32_bits(static_cast<float>(v_min)) == 0x80000000u, 92);
    check(f64_bits(static_cast<double>(v_min)) == 0x8000000000000000ull, 93);

    // Ties-to-even narrowing to float: 1 + 2^-24 -> 1.0f; 1 + 2^-23 + 2^-24 -> 1 + 2^-22
    volatile long double f_tie_even = bits_ld(make_u128(0x3fff000001000000ull, 0ull)); // bit 88 = 1
    volatile long double f_tie_odd = bits_ld(make_u128(0x3fff000003000000ull, 0ull));  // bits 89,88 = 1
    check(f32_bits(static_cast<float>(f_tie_even)) == 0x3f800000u, 94);
    check(f32_bits(static_cast<float>(f_tie_odd)) == 0x3f800002u, 95);

    // Ties-to-even narrowing to double: 1 + 2^-53 -> 1.0; 1 + 2^-52 + 2^-53 -> 1 + 2^-51
    volatile long double d_tie_even = bits_ld(make_u128(0x3fff000000000000ull, 1ull << 59));
    volatile long double d_tie_odd = bits_ld(make_u128(0x3fff000000000000ull, 3ull << 59));
    check(f64_bits(static_cast<double>(d_tie_even)) == 0x3ff0000000000000ull, 96);
    check(f64_bits(static_cast<double>(d_tie_odd)) == 0x3ff0000000000002ull, 97);
  }

  // 5. i32 / u32 / i64 / u64 / i128 / u128 <-> long double conversions
  {
    volatile std::int32_t s32_min = std::numeric_limits<std::int32_t>::min();
    volatile std::uint32_t u32_max = std::numeric_limits<std::uint32_t>::max();
    volatile std::int64_t s64_min = std::numeric_limits<std::int64_t>::min();
    volatile std::uint64_t u64_max = std::numeric_limits<std::uint64_t>::max();
    volatile i128 s128_min = static_cast<i128>(make_u128(0x8000000000000000ull, 0ull));
    volatile u128 u128_max = make_u128(0xffffffffffffffffull, 0xffffffffffffffffull);

    volatile long double ld_s32 = static_cast<long double>(s32_min);
    volatile long double ld_u32 = static_cast<long double>(u32_max);
    volatile long double ld_s64 = static_cast<long double>(s64_min);
    volatile long double ld_u64 = static_cast<long double>(u64_max);
    volatile long double ld_s128 = static_cast<long double>(s128_min);
    volatile long double ld_u128 = static_cast<long double>(u128_max);

    check(static_cast<std::int32_t>(ld_s32) == s32_min, 100);
    check(static_cast<std::uint32_t>(ld_u32) == u32_max, 101);
    check(static_cast<std::int64_t>(ld_s64) == s64_min, 102);
    check(static_cast<std::uint64_t>(ld_u64) == u64_max, 103);
    check(static_cast<i128>(ld_s128) == s128_min, 104);
    // UINT128_MAX rounds to exact 2^128 (exp = 16383 + 128 = 0x407f)
    check(ld_bits(ld_u128) == make_u128(0x407f000000000000ull, 0ull), 105);

    // Ties-to-even for u128 -> long double at 2^113 + 1 (even -> 2^113) and 2^113 + 3 (odd -> 2^113 + 4)
    volatile u128 u_tie0 = (static_cast<u128>(1) << 113) + 1u;
    volatile u128 u_tie1 = (static_cast<u128>(1) << 113) + 3u;
    check(ld_bits(static_cast<long double>(u_tie0)) == make_u128(0x4070000000000000ull, 0ull), 106);
    check(ld_bits(static_cast<long double>(u_tie1)) == make_u128(0x4070000000000000ull, 2ull), 107);

    // Truncation toward zero
    volatile long double pos_frac = 42.99999999999999999999L;
    volatile long double neg_frac = -42.99999999999999999999L;
    check(static_cast<std::int32_t>(pos_frac) == 42, 108);
    check(static_cast<std::int32_t>(neg_frac) == -42, 109);
    check(static_cast<std::int64_t>(neg_frac) == -42, 110);
    check(static_cast<i128>(neg_frac) == -42, 111);
    check(static_cast<std::uint64_t>(pos_frac) == 42u, 112);

    // Large exact u128 round-trip (113 significant bits shifted up by 15)
    volatile u128 u_big = make_u128(0xfeedfacecafebeefull, 0x123456789abc8000ull);
    volatile long double ld_big = static_cast<long double>(u_big);
    check(static_cast<u128>(ld_big) == u_big, 113);
  }

  // 6. float / double <-> i128 / u128 conversions
  {
    volatile i128 s128_min = static_cast<i128>(make_u128(0x8000000000000000ull, 0ull));
    volatile i128 s128_max = static_cast<i128>(make_u128(0x7fffffffffffffffull, 0xffffffffffffffffull));
    volatile u128 u128_max = make_u128(0xffffffffffffffffull, 0xffffffffffffffffull);

    check(f32_bits(static_cast<float>(s128_min)) == 0xff000000u, 120); // -2^127
    check(f32_bits(static_cast<float>(s128_max)) == 0x7f000000u, 121); // +2^127
    check(f32_bits(static_cast<float>(u128_max)) == 0x7f800000u, 122); // +Inf

    check(f64_bits(static_cast<double>(s128_min)) == 0xc7e0000000000000ull, 123); // -2^127
    check(f64_bits(static_cast<double>(u128_max)) == 0x47f0000000000000ull, 124); // +2^128

    // Ties-to-even for u128 -> float (2^24 + 1 vs 2^24 + 3) and double (2^53 + 1 vs 2^53 + 3)
    volatile u128 f_t0 = (static_cast<u128>(1) << 24) + 1u;
    volatile u128 f_t1 = (static_cast<u128>(1) << 24) + 3u;
    check(f32_bits(static_cast<float>(f_t0)) == 0x4b800000u, 125);
    check(f32_bits(static_cast<float>(f_t1)) == 0x4b800002u, 126);

    volatile u128 d_t0 = (static_cast<u128>(1) << 53) + 1u;
    volatile u128 d_t1 = (static_cast<u128>(1) << 53) + 3u;
    check(f64_bits(static_cast<double>(d_t0)) == 0x4340000000000000ull, 127);
    check(f64_bits(static_cast<double>(d_t1)) == 0x4340000000000002ull, 128);

    // float / double -> i128 / u128
    volatile float f_neg127 = bits_f32(0xff000000u); // -2^127
    volatile float f_pos100 = bits_f32(0x71800000u); // +2^100
    volatile double d_neg127 = bits_f64(0xc7e0000000000000ull); // -2^127
    volatile double d_pos120 = bits_f64(0x4770000000000000ull); // +2^120
    check(static_cast<i128>(f_neg127) == s128_min, 129);
    check(static_cast<u128>(f_pos100) == (static_cast<u128>(1) << 100), 130);
    check(static_cast<i128>(d_neg127) == s128_min, 131);
    check(static_cast<u128>(d_pos120) == (static_cast<u128>(1) << 120), 132);
  }

  // 7. High-precision Newton-Raphson sqrt(2.0L) + <charconv> round-trip to 33 decimal digits
  {
    volatile long double x = 2.0L;
    long double r = 1.5L;
    for (int i = 0; i < 10; ++i)
      r = v_mul(0.5L, v_add(r, v_div(x, r)));

    char buf[128] = {};
    auto tc = std::to_chars(buf, buf + sizeof buf, r, std::chars_format::fixed, 33);
    check(tc.ec == std::errc{}, 140);
    std::string_view sv(buf, static_cast<std::size_t>(tc.ptr - buf));
    check(sv == "1.414213562373095048801688724209698", 141);

    // Shortest round-trip via from_chars matches bit-for-bit
    auto tc2 = std::to_chars(buf, buf + sizeof buf, r);
    check(tc2.ec == std::errc{}, 142);
    long double parsed = 0.0L;
    auto fc = std::from_chars(buf, tc2.ptr, parsed);
    check(fc.ec == std::errc{} && fc.ptr == tc2.ptr && ld_bits(parsed) == ld_bits(r), 143);
  }

  return 0;
}
