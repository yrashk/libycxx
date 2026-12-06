// Verify raw-WASI <cstdio>, std::getenv, and soft <cmath> runtime support on wasm64-wasip1.
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

static bool near(double a, double b, double tol = 1e-9) {
  double d = a - b;
  if (d < 0.0)
    d = -d;
  return d <= tol;
}

struct LdBits {
  std::uint64_t lo;
  std::uint64_t hi;
  constexpr bool operator==(const LdBits&) const = default;
};
static_assert(sizeof(long double) == 16 && sizeof(LdBits) == 16);

static constexpr LdBits ld_bits(long double v) noexcept {
  return std::bit_cast<LdBits>(v);
}
static constexpr long double ld_from_bits(std::uint64_t lo, std::uint64_t hi) noexcept {
  return std::bit_cast<long double>(LdBits{lo, hi});
}
static constexpr bool ld_is_qnan(long double v) noexcept {
  LdBits b = ld_bits(v);
  return ((b.hi >> 48) & 0x7fffu) == 0x7fffu && (b.hi & 0x0000800000000000ull) != 0;
}
static constexpr bool ld_within_ulps(long double a, long double b, std::uint64_t max_ulp = 1) noexcept {
  LdBits ba = ld_bits(a);
  LdBits bb = ld_bits(b);
  if ((ba.hi >> 63) != (bb.hi >> 63)) return false;
  if (ba.hi == bb.hi) {
    const std::uint64_t d = ba.lo >= bb.lo ? ba.lo - bb.lo : bb.lo - ba.lo;
    return d <= max_ulp;
  }
  if (ba.hi == bb.hi + 1 && bb.lo >= ~max_ulp + 1 && ba.lo <= max_ulp - (~bb.lo + 1)) return true;
  if (bb.hi == ba.hi + 1 && ba.lo >= ~max_ulp + 1 && bb.lo <= max_ulp - (~ba.lo + 1)) return true;
  return false;
}
static long double ld_vol(long double v) noexcept {
  volatile long double t = v;
  return t;
}

static constexpr bool check_ld_constexpr() noexcept {
  constexpr long double pos_zero = ld_from_bits(0ull, 0x0000000000000000ull);
  constexpr long double neg_zero = ld_from_bits(0ull, 0x8000000000000000ull);
  constexpr long double pos_dmin = ld_from_bits(1ull, 0x0000000000000000ull);
  constexpr long double neg_dmin = ld_from_bits(1ull, 0x8000000000000000ull);
  constexpr long double pos_max_sub = ld_from_bits(~0ull, 0x0000ffffffffffffull);
  constexpr long double neg_max_sub = ld_from_bits(~0ull, 0x8000ffffffffffffull);
  constexpr long double pos_min = ld_from_bits(0ull, 0x0001000000000000ull);
  constexpr long double neg_min = ld_from_bits(0ull, 0x8001000000000000ull);
  constexpr long double two_min = ld_from_bits(0ull, 0x0002000000000000ull);
  constexpr long double two_min_m1 = ld_from_bits(~0ull, 0x0001ffffffffffffull);
  constexpr long double pos_one = ld_from_bits(0ull, 0x3fff000000000000ull);
  constexpr long double pos_one_p1 = ld_from_bits(1ull, 0x3fff000000000000ull);
  constexpr long double pos_one_m1 = ld_from_bits(~0ull, 0x3ffeffffffffffffull);
  constexpr long double neg_one = ld_from_bits(0ull, 0xbfff000000000000ull);
  constexpr long double neg_one_m1 = ld_from_bits(1ull, 0xbfff000000000000ull);
  constexpr long double neg_one_p1 = ld_from_bits(~0ull, 0xbffeffffffffffffull);
  constexpr long double pos_two = ld_from_bits(0ull, 0x4000000000000000ull);
  constexpr long double neg_two = ld_from_bits(0ull, 0xc000000000000000ull);
  constexpr long double carry_lo = ld_from_bits(~0ull, 0x3fff000000000000ull);
  constexpr long double carry_hi = ld_from_bits(0ull, 0x3fff000000000001ull);
  constexpr long double pos_max = ld_from_bits(~0ull, 0x7ffeffffffffffffull);
  constexpr long double neg_max = ld_from_bits(~0ull, 0xfffeffffffffffffull);
  constexpr long double pos_max_m1 = ld_from_bits(~0ull - 1ull, 0x7ffeffffffffffffull);
  constexpr long double pos_inf = ld_from_bits(0ull, 0x7fff000000000000ull);
  constexpr long double neg_inf = ld_from_bits(0ull, 0xffff000000000000ull);
  constexpr long double qnan = ld_from_bits(0ull, 0x7fff800000000000ull);

  auto eq = [](long double a, long double b) { return ld_bits(a) == ld_bits(b); };

  // Ties (signed zero sign selection + normal + infinity)
  if (!eq(std::nexttoward(pos_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::nexttoward(pos_zero, neg_zero), neg_zero)) return false;
  if (!eq(std::nexttoward(neg_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::nexttoward(neg_zero, neg_zero), neg_zero)) return false;
  if (!eq(std::nextafter(pos_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::nextafter(pos_zero, neg_zero), neg_zero)) return false;
  if (!eq(std::nextafter(neg_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::nextafter(neg_zero, neg_zero), neg_zero)) return false;
  if (!eq(std::nexttoward(pos_one, pos_one), pos_one)) return false;
  if (!eq(std::nexttoward(neg_one, neg_one), neg_one)) return false;
  if (!eq(std::nextafter(pos_one, pos_one), pos_one)) return false;
  if (!eq(std::nextafter(neg_one, neg_one), neg_one)) return false;
  if (!eq(std::nexttoward(pos_inf, pos_inf), pos_inf)) return false;
  if (!eq(std::nexttoward(neg_inf, neg_inf), neg_inf)) return false;
  if (!eq(std::nextafter(pos_inf, pos_inf), pos_inf)) return false;
  if (!eq(std::nextafter(neg_inf, neg_inf), neg_inf)) return false;

  // Subnormal -> normal boundary (no underflow)
  if (!eq(std::nexttoward(pos_max_sub, pos_one), pos_min)) return false;
  if (!eq(std::nextafter(pos_max_sub, pos_one), pos_min)) return false;
  if (!eq(std::nexttoward(neg_max_sub, neg_one), neg_min)) return false;
  if (!eq(std::nextafter(neg_max_sub, neg_one), neg_min)) return false;

  // Power-of-2 boundaries & 64-bit limb carry/borrow & 1-ULP neighbors
  if (!eq(std::nexttoward(two_min, pos_zero), two_min_m1)) return false;
  if (!eq(std::nextafter(two_min, pos_zero), two_min_m1)) return false;
  if (!eq(std::nexttoward(pos_one, pos_two), pos_one_p1)) return false;
  if (!eq(std::nexttoward(pos_one, pos_zero), pos_one_m1)) return false;
  if (!eq(std::nextafter(pos_one, pos_two), pos_one_p1)) return false;
  if (!eq(std::nextafter(pos_one, pos_zero), pos_one_m1)) return false;
  if (!eq(std::nexttoward(neg_one, neg_two), neg_one_m1)) return false;
  if (!eq(std::nexttoward(neg_one, pos_zero), neg_one_p1)) return false;
  if (!eq(std::nextafter(neg_one, neg_two), neg_one_m1)) return false;
  if (!eq(std::nextafter(neg_one, pos_zero), neg_one_p1)) return false;
  if (!eq(std::nexttoward(carry_lo, pos_two), carry_hi)) return false;
  if (!eq(std::nexttoward(carry_hi, pos_zero), carry_lo)) return false;
  if (!eq(std::nextafter(carry_lo, pos_two), carry_hi)) return false;
  if (!eq(std::nextafter(carry_hi, pos_zero), carry_lo)) return false;
  if (!eq(std::nexttoward(pos_one, pos_one_p1), pos_one_p1)) return false;
  if (!eq(std::nexttoward(pos_one, pos_one_m1), pos_one_m1)) return false;
  if (!eq(std::nextafter(pos_one, pos_one_p1), pos_one_p1)) return false;
  if (!eq(std::nextafter(pos_one, pos_one_m1), pos_one_m1)) return false;

  // Max normal & infinities (non-overflowing steps)
  if (!eq(std::nexttoward(pos_max, pos_zero), pos_max_m1)) return false;
  if (!eq(std::nextafter(pos_max, pos_zero), pos_max_m1)) return false;
  if (!eq(std::nexttoward(pos_inf, pos_zero), pos_max)) return false;
  if (!eq(std::nexttoward(pos_inf, neg_inf), pos_max)) return false;
  if (!eq(std::nextafter(pos_inf, pos_zero), pos_max)) return false;
  if (!eq(std::nextafter(pos_inf, neg_inf), pos_max)) return false;
  if (!eq(std::nexttoward(neg_inf, pos_zero), neg_max)) return false;
  if (!eq(std::nexttoward(neg_inf, pos_inf), neg_max)) return false;
  if (!eq(std::nextafter(neg_inf, pos_zero), neg_max)) return false;
  if (!eq(std::nextafter(neg_inf, pos_inf), neg_max)) return false;

  // qNaN propagation
  if (!ld_is_qnan(std::nexttoward(qnan, pos_one))) return false;
  if (!ld_is_qnan(std::nexttoward(pos_one, qnan))) return false;
  if (!ld_is_qnan(std::nextafter(qnan, pos_one))) return false;
  if (!ld_is_qnan(std::nextafter(pos_one, qnan))) return false;

  // nextup / nextdown (never raise underflow/overflow)
  if (!eq(std::nextup(pos_zero), pos_dmin)) return false;
  if (!eq(std::nextup(neg_zero), pos_dmin)) return false;
  if (!eq(std::nextdown(pos_zero), neg_dmin)) return false;
  if (!eq(std::nextdown(neg_zero), neg_dmin)) return false;
  if (!eq(std::nextdown(pos_dmin), pos_zero)) return false;
  if (!eq(std::nextup(neg_dmin), neg_zero)) return false;
  if (!eq(std::nextdown(pos_min), pos_max_sub)) return false;
  if (!eq(std::nextup(neg_min), neg_max_sub)) return false;
  if (!eq(std::nextup(pos_one), pos_one_p1)) return false;
  if (!eq(std::nextdown(pos_one), pos_one_m1)) return false;
  if (!eq(std::nextup(pos_max), pos_inf)) return false;
  if (!eq(std::nextdown(neg_max), neg_inf)) return false;
  if (!eq(std::nextup(pos_inf), pos_inf)) return false;
  if (!eq(std::nextdown(pos_inf), pos_max)) return false;
  if (!eq(std::nextdown(neg_inf), neg_inf)) return false;
  if (!eq(std::nextup(neg_inf), neg_max)) return false;
  if (!ld_is_qnan(std::nextup(qnan))) return false;
  if (!ld_is_qnan(std::nextdown(qnan))) return false;

  // Companion exact binary128 math checks
  constexpr long double pos_half = ld_from_bits(0ull, 0x3ffe000000000000ull);
  constexpr long double pos_three = ld_from_bits(0ull, 0x4000800000000000ull);
  constexpr long double pos_eight = ld_from_bits(0ull, 0x4002000000000000ull);
  if (!eq(std::logb(pos_one), pos_zero)) return false;
  if (!eq(std::logb(pos_two), pos_one)) return false;
  if (!eq(std::logb(pos_half), neg_one)) return false;
  if (!eq(std::fmax(neg_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::fmax(qnan, pos_one), pos_one)) return false;
  if (!eq(std::fmax(pos_one, qnan), pos_one)) return false;
  if (!eq(std::fmin(neg_zero, pos_zero), neg_zero)) return false;
  if (!eq(std::fmod(pos_one, pos_two), pos_one)) return false;
  if (!eq(std::hypot(pos_zero, pos_zero), pos_zero)) return false;
  if (!eq(std::hypot(pos_inf, qnan), pos_inf)) return false;
  if (!eq(std::hypot(neg_inf, qnan), pos_inf)) return false;
  if (!eq(std::fma(pos_one, pos_one, neg_one), pos_zero)) return false;

  // Binary128 transcendentals (zero soft-float libcalls)
  if (!eq(std::sin(pos_zero), pos_zero)) return false;
  if (!eq(std::sin(neg_zero), neg_zero)) return false;
  if (!eq(std::cos(pos_zero), pos_one)) return false;
  if (!eq(std::cos(neg_zero), pos_one)) return false;
  if (!eq(std::exp(pos_zero), pos_one)) return false;
  if (!eq(std::exp(neg_inf), pos_zero)) return false;
  if (!eq(std::exp2(pos_zero), pos_one)) return false;
  if (!eq(std::exp2(pos_three), pos_eight)) return false;
  if (!eq(std::expm1(pos_zero), pos_zero)) return false;
  if (!eq(std::expm1(neg_inf), neg_one)) return false;
  if (!eq(std::log(pos_one), pos_zero)) return false;
  if (!eq(std::log2(pos_eight), pos_three)) return false;
  if (!eq(std::log2(pos_half), neg_one)) return false;
  if (!eq(std::pow(pos_two, pos_three), pos_eight)) return false;
  if (!eq(std::sinh(pos_zero), pos_zero)) return false;
  if (!eq(std::cosh(pos_zero), pos_one)) return false;
  if (!eq(std::tanh(pos_zero), pos_zero)) return false;
  if (!eq(std::tanh(pos_inf), pos_one)) return false;
  if (!eq(std::tanh(neg_inf), neg_one)) return false;
  if (!eq(std::erf(pos_zero), pos_zero)) return false;
  if (!eq(std::erf(pos_inf), pos_one)) return false;
  if (!eq(std::erf(neg_inf), neg_one)) return false;
  if (!eq(std::erfc(neg_inf), pos_two)) return false;
  if (!eq(std::erfc(pos_inf), pos_zero)) return false;
  if (!ld_within_ulps(std::sin(pos_one), ld_from_bits(0xe0418dd3d2138a1eull, 0x3ffeaed548f090ceull))) return false;
  if (!ld_within_ulps(std::cos(pos_one), ld_from_bits(0xb923848cdb2ed0e3ull, 0x3ffe14a280fb5068ull))) return false;
  if (!ld_within_ulps(std::exp(pos_one), ld_from_bits(0x95355fb8ac404e7aull, 0x40005bf0a8b14576ull))) return false;
  if (!ld_within_ulps(std::log(pos_two), ld_from_bits(0xf35793c7673007e6ull, 0x3ffe62e42fefa39eull))) return false;

  return true;
}
static_assert(check_ld_constexpr());

[[gnu::noinline]] static bool ld_bits_eq_rt(LdBits a, LdBits b) noexcept {
  return a.lo == b.lo && a.hi == b.hi;
}

static int check_ld_runtime() noexcept {
  const long double pos_zero = ld_from_bits(0ull, 0x0000000000000000ull);
  const long double neg_zero = ld_from_bits(0ull, 0x8000000000000000ull);
  const long double pos_dmin = ld_from_bits(1ull, 0x0000000000000000ull);
  const long double neg_dmin = ld_from_bits(1ull, 0x8000000000000000ull);
  const long double pos_max_sub = ld_from_bits(~0ull, 0x0000ffffffffffffull);
  const long double neg_max_sub = ld_from_bits(~0ull, 0x8000ffffffffffffull);
  const long double pos_min = ld_from_bits(0ull, 0x0001000000000000ull);
  const long double neg_min = ld_from_bits(0ull, 0x8001000000000000ull);
  const long double two_min = ld_from_bits(0ull, 0x0002000000000000ull);
  const long double two_min_m1 = ld_from_bits(~0ull, 0x0001ffffffffffffull);
  const long double pos_one = ld_from_bits(0ull, 0x3fff000000000000ull);
  const long double pos_one_p1 = ld_from_bits(1ull, 0x3fff000000000000ull);
  const long double pos_one_m1 = ld_from_bits(~0ull, 0x3ffeffffffffffffull);
  const long double neg_one = ld_from_bits(0ull, 0xbfff000000000000ull);
  const long double neg_one_m1 = ld_from_bits(1ull, 0xbfff000000000000ull);
  const long double neg_one_p1 = ld_from_bits(~0ull, 0xbffeffffffffffffull);
  const long double pos_two = ld_from_bits(0ull, 0x4000000000000000ull);
  const long double neg_two = ld_from_bits(0ull, 0xc000000000000000ull);
  const long double carry_lo = ld_from_bits(~0ull, 0x3fff000000000000ull);
  const long double carry_hi = ld_from_bits(0ull, 0x3fff000000000001ull);
  const long double pos_max = ld_from_bits(~0ull, 0x7ffeffffffffffffull);
  const long double neg_max = ld_from_bits(~0ull, 0xfffeffffffffffffull);
  const long double pos_max_m1 = ld_from_bits(~0ull - 1ull, 0x7ffeffffffffffffull);
  const long double pos_inf = ld_from_bits(0ull, 0x7fff000000000000ull);
  const long double neg_inf = ld_from_bits(0ull, 0xffff000000000000ull);
  const long double qnan = ld_from_bits(0ull, 0x7fff800000000000ull);
  const long double snan = ld_from_bits(1ull, 0x7fff000000000000ull);

  auto eq = [](long double a, long double b) { return ld_bits_eq_rt(ld_bits(a), ld_bits(b)); };
  auto check_pair = [&](long double x, long double y, long double expected) {
    const long double vx = ld_vol(x);
    const long double vy = ld_vol(y);
    return eq(std::nexttoward(vx, vy), expected) &&
           eq(std::nexttowardl(vx, vy), expected) &&
           eq(std::nextafter(vx, vy), expected) &&
           eq(std::nextafterl(vx, vy), expected);
  };

  // 1. Signed zeros & ties
  if (!check_pair(pos_zero, pos_zero, pos_zero)) return 40;
  if (!check_pair(pos_zero, neg_zero, neg_zero)) return 41;
  if (!check_pair(neg_zero, pos_zero, pos_zero)) return 42;
  if (!check_pair(neg_zero, neg_zero, neg_zero)) return 43;
  if (!check_pair(pos_one, pos_one, pos_one)) return 44;
  if (!check_pair(neg_one, neg_one, neg_one)) return 45;
  if (!check_pair(pos_inf, pos_inf, pos_inf)) return 46;
  if (!check_pair(neg_inf, neg_inf, neg_inf)) return 47;

  // 2. Zero <-> subnormal & sign preservation
  if (!check_pair(pos_zero, pos_one, pos_dmin)) return 48;
  if (!check_pair(pos_zero, neg_one, neg_dmin)) return 49;
  if (!check_pair(neg_zero, pos_one, pos_dmin)) return 50;
  if (!check_pair(neg_zero, neg_one, neg_dmin)) return 51;
  if (!check_pair(pos_dmin, pos_zero, pos_zero)) return 52;
  if (!check_pair(pos_dmin, neg_one, pos_zero)) return 53;
  if (!check_pair(neg_dmin, pos_zero, neg_zero)) return 54;
  if (!check_pair(neg_dmin, pos_one, neg_zero)) return 55;

  // 3. Subnormal <-> normal boundary
  if (!check_pair(pos_max_sub, pos_one, pos_min)) return 56;
  if (!check_pair(pos_min, pos_zero, pos_max_sub)) return 57;
  if (!check_pair(neg_max_sub, neg_one, neg_min)) return 58;
  if (!check_pair(neg_min, pos_zero, neg_max_sub)) return 59;

  // 4. Power-of-2 boundaries & 64-bit limb carry/borrow & 1-ULP neighbors
  if (!check_pair(two_min, pos_zero, two_min_m1)) return 60;
  if (!check_pair(pos_one, pos_two, pos_one_p1)) return 61;
  if (!check_pair(pos_one, pos_zero, pos_one_m1)) return 62;
  if (!check_pair(neg_one, neg_two, neg_one_m1)) return 63;
  if (!check_pair(neg_one, pos_zero, neg_one_p1)) return 64;
  if (!check_pair(carry_lo, pos_two, carry_hi)) return 65;
  if (!check_pair(carry_hi, pos_zero, carry_lo)) return 66;
  if (!check_pair(pos_one, pos_one_p1, pos_one_p1)) return 67;
  if (!check_pair(pos_one, pos_one_m1, pos_one_m1)) return 68;

  // 5. Max normal <-> +-inf
  if (!check_pair(pos_max, pos_inf, pos_inf)) return 69;
  if (!check_pair(neg_max, neg_inf, neg_inf)) return 70;
  if (!check_pair(pos_max, pos_zero, pos_max_m1)) return 71;
  if (!check_pair(pos_inf, pos_zero, pos_max)) return 72;
  if (!check_pair(pos_inf, neg_inf, pos_max)) return 73;
  if (!check_pair(neg_inf, pos_zero, neg_max)) return 74;
  if (!check_pair(neg_inf, pos_inf, neg_max)) return 75;

  // 6. qNaN & sNaN
  auto check_nan = [&](long double x, long double y) {
    const long double vx = ld_vol(x);
    const long double vy = ld_vol(y);
    return ld_is_qnan(std::nexttoward(vx, vy)) &&
           ld_is_qnan(std::nexttowardl(vx, vy)) &&
           ld_is_qnan(std::nextafter(vx, vy)) &&
           ld_is_qnan(std::nextafterl(vx, vy));
  };
  if (!check_nan(qnan, pos_one)) return 76;
  if (!check_nan(pos_one, qnan)) return 77;
  if (!check_nan(snan, pos_one)) return 78;
  if (!check_nan(pos_one, snan)) return 79;

  // 7. nextup / nextdown runtime
  if (!eq(std::nextup(ld_vol(pos_zero)), pos_dmin)) return 80;
  if (!eq(std::nextup(ld_vol(neg_zero)), pos_dmin)) return 81;
  if (!eq(std::nextdown(ld_vol(pos_zero)), neg_dmin)) return 82;
  if (!eq(std::nextdown(ld_vol(neg_zero)), neg_dmin)) return 83;
  if (!eq(std::nextdown(ld_vol(pos_dmin)), pos_zero)) return 84;
  if (!eq(std::nextup(ld_vol(neg_dmin)), neg_zero)) return 85;
  if (!eq(std::nextdown(ld_vol(pos_min)), pos_max_sub)) return 86;
  if (!eq(std::nextup(ld_vol(neg_min)), neg_max_sub)) return 87;
  if (!eq(std::nextup(ld_vol(pos_one)), pos_one_p1)) return 88;
  if (!eq(std::nextdown(ld_vol(pos_one)), pos_one_m1)) return 89;
  if (!eq(std::nextup(ld_vol(pos_max)), pos_inf)) return 90;
  if (!eq(std::nextdown(ld_vol(neg_max)), neg_inf)) return 91;
  if (!eq(std::nextup(ld_vol(pos_inf)), pos_inf)) return 92;
  if (!eq(std::nextdown(ld_vol(pos_inf)), pos_max)) return 93;
  if (!eq(std::nextdown(ld_vol(neg_inf)), neg_inf)) return 94;
  if (!eq(std::nextup(ld_vol(neg_inf)), neg_max)) return 95;
  if (!ld_is_qnan(std::nextup(ld_vol(qnan)))) return 96;
  if (!ld_is_qnan(std::nextdown(ld_vol(qnan)))) return 97;

  // 8. Companion exact binary128 math checks at runtime (zero soft-float libcalls)
  const long double pos_half = ld_from_bits(0ull, 0x3ffe000000000000ull);
  const long double pos_three = ld_from_bits(0ull, 0x4000800000000000ull);
  const long double pos_eight = ld_from_bits(0ull, 0x4002000000000000ull);
  if (!eq(std::logb(ld_vol(pos_one)), pos_zero)) return 98;
  if (!eq(std::logb(ld_vol(pos_two)), pos_one)) return 99;
  if (!eq(std::logb(ld_vol(pos_half)), neg_one)) return 105;
  if (!eq(std::fmax(ld_vol(neg_zero), ld_vol(pos_zero)), pos_zero)) return 100;
  if (!eq(std::fmax(ld_vol(qnan), ld_vol(pos_one)), pos_one)) return 106;
  if (!eq(std::fmax(ld_vol(pos_one), ld_vol(qnan)), pos_one)) return 107;
  if (!eq(std::fmin(ld_vol(neg_zero), ld_vol(pos_zero)), neg_zero)) return 101;
  if (!eq(std::fmod(ld_vol(pos_one), ld_vol(pos_two)), pos_one)) return 102;
  if (!eq(std::hypot(ld_vol(pos_zero), ld_vol(pos_zero)), pos_zero)) return 103;
  if (!eq(std::hypot(ld_vol(pos_inf), ld_vol(qnan)), pos_inf)) return 108;
  if (!eq(std::hypot(ld_vol(neg_inf), ld_vol(qnan)), pos_inf)) return 109;
  if (!eq(std::hypot(ld_vol(pos_inf), ld_vol(snan)), pos_inf)) return 110;
  if (!eq(std::hypot(ld_vol(neg_inf), ld_vol(snan)), pos_inf)) return 111;
  if (!eq(std::fma(ld_vol(pos_one), ld_vol(pos_one), ld_vol(neg_one)), pos_zero)) return 104;

  // 9. Binary128 transcendentals at runtime (zero soft-float libcalls under both Clang and ycxx)
  if (!eq(std::sin(ld_vol(pos_zero)), pos_zero)) return 112;
  if (!eq(std::sin(ld_vol(neg_zero)), neg_zero)) return 113;
  if (!eq(std::cos(ld_vol(pos_zero)), pos_one)) return 114;
  if (!eq(std::cos(ld_vol(neg_zero)), pos_one)) return 115;
  if (!eq(std::exp(ld_vol(pos_zero)), pos_one)) return 116;
  if (!eq(std::exp(ld_vol(neg_inf)), pos_zero)) return 117;
  if (!eq(std::exp2(ld_vol(pos_zero)), pos_one)) return 118;
  if (!eq(std::exp2(ld_vol(pos_three)), pos_eight)) return 119;
  if (!eq(std::expm1(ld_vol(pos_zero)), pos_zero)) return 120;
  if (!eq(std::expm1(ld_vol(neg_inf)), neg_one)) return 121;
  if (!eq(std::log(ld_vol(pos_one)), pos_zero)) return 122;
  if (!eq(std::log2(ld_vol(pos_eight)), pos_three)) return 123;
  if (!eq(std::log2(ld_vol(pos_half)), neg_one)) return 124;
  if (!eq(std::pow(ld_vol(pos_two), ld_vol(pos_three)), pos_eight)) return 125;
  if (!eq(std::sinh(ld_vol(pos_zero)), pos_zero)) return 126;
  if (!eq(std::cosh(ld_vol(pos_zero)), pos_one)) return 127;
  if (!eq(std::tanh(ld_vol(pos_zero)), pos_zero)) return 128;
  if (!eq(std::tanh(ld_vol(pos_inf)), pos_one)) return 129;
  if (!eq(std::tanh(ld_vol(neg_inf)), neg_one)) return 130;
  if (!eq(std::erf(ld_vol(pos_zero)), pos_zero)) return 131;
  if (!eq(std::erf(ld_vol(pos_inf)), pos_one)) return 132;
  if (!eq(std::erf(ld_vol(neg_inf)), neg_one)) return 133;
  if (!eq(std::erfc(ld_vol(neg_inf)), pos_two)) return 134;
  if (!eq(std::erfc(ld_vol(pos_inf)), pos_zero)) return 135;
  if (!ld_within_ulps(std::sin(ld_vol(pos_one)), ld_from_bits(0xe0418dd3d2138a1eull, 0x3ffeaed548f090ceull))) return 136;
  if (!ld_within_ulps(std::cos(ld_vol(pos_one)), ld_from_bits(0xb923848cdb2ed0e3ull, 0x3ffe14a280fb5068ull))) return 137;
  if (!ld_within_ulps(std::exp(ld_vol(pos_one)), ld_from_bits(0x95355fb8ac404e7aull, 0x40005bf0a8b14576ull))) return 138;
  if (!ld_within_ulps(std::expm1(ld_vol(pos_half)), ld_from_bits(0x792e5bfdf56dbe68ull, 0x3ffe4c2531c3c0d3ull))) return 139;
  if (!ld_within_ulps(std::log(ld_vol(pos_two)), ld_from_bits(0xf35793c7673007e6ull, 0x3ffe62e42fefa39eull))) return 140;
  if (!ld_within_ulps(std::sinh(ld_vol(pos_half)), ld_from_bits(0x6ca357895761ae66ull, 0x3ffe0acd00fe63b9ull))) return 141;
  if (!ld_within_ulps(std::cosh(ld_vol(pos_half)), ld_from_bits(0x0645823a4f060801ull, 0x3fff20ac1862ae8dull))) return 142;
  if (!ld_within_ulps(std::tanh(ld_vol(pos_half)), ld_from_bits(0x365128ee21c65b09ull, 0x3ffdd9353d7568afull))) return 143;
  if (!ld_within_ulps(std::erf(ld_vol(pos_half)), ld_from_bits(0x22bd013e346344f5ull, 0x3ffe0a7ef5c18eddull))) return 144;

  return 0;
}

int main() {
  // 1. <cstdio>: printf, fputs, fprintf, snprintf, puts, fflush
  std::printf("fmt:%s:%d:%lld:%zu:%x:%.2f:%c\n",
              "ok", -42, -9000000000000LL, static_cast<std::size_t>(64), 0x2au, 3.25, 'Z');
  std::fputs("fputs:line\n", stdout);
  std::puts("puts:line");
  std::fprintf(stderr, "err:%s:%d\n", "stdio", 7);

  char buf[64]{};
  int n = std::snprintf(buf, sizeof buf, "%p:%#x:%04d", static_cast<void*>(buf), 0x1au, 5);
  if (n <= 0 || std::strncmp(buf, "0x", 2) != 0)
    return 1;
  if (std::fflush(stdout) != 0)
    return 2;

  // High-precision %f / %e streaming (>512 bytes) and formatting flags.
  char big[1024]{};
  int nf = std::snprintf(big, sizeof big, "%.600f", 1.5);
  if (nf != 602 || std::strlen(big) != 602 || std::strncmp(big, "1.5000", 6) != 0 ||
      big[601] != '0')
    return 15;
  int ne = std::snprintf(big, sizeof big, "%.600e", 1.5);
  if (ne != 606 || std::strlen(big) != 606 || std::strncmp(big, "1.5000", 6) != 0 ||
      std::strcmp(big + 602, "e+00") != 0)
    return 16;
  if (std::snprintf(buf, sizeof buf, "%+012.2e", 1.5) != 12 ||
      std::strcmp(buf, "+0001.50e+00") != 0)
    return 17;
  if (std::snprintf(buf, sizeof buf, "%-8.2f|", 1.5) != 9 ||
      std::strcmp(buf, "1.50    |") != 0)
    return 18;
  if (std::snprintf(buf, sizeof buf, "%.2g:%.1f:%.1f:%.1f:%.2Lf",
                    1.5, -0.0, std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::quiet_NaN(), 2.25L) <= 0 ||
      std::strcmp(buf, "1.5:-0.0:inf:nan:2.25") != 0)
    return 19;
  if (std::snprintf(big, sizeof big, "%.2f", DBL_MAX) <= 300)
    return 20;
  if (std::snprintf(buf, sizeof buf, "%.2e", DBL_TRUE_MIN) <= 0 ||
      std::strncmp(buf, "4.94e-324", 9) != 0)
    return 21;

  // 2. <cstdlib>: std::getenv (present, empty, prefix collision, embedded '=', missing)
  const char* v_key = std::getenv("TEST_KEY");
  const char* v_empty = std::getenv("EMPTY");
  const char* v_foo = std::getenv("FOO");
  const char* v_foobar = std::getenv("FOOBAR");
  const char* v_missing = std::getenv("NO_SUCH_VAR");
  if (!v_key || std::strcmp(v_key, "hello=world") != 0)
    return 3;
  if (!v_empty || std::strcmp(v_empty, "") != 0)
    return 4;
  if (!v_foo || std::strcmp(v_foo, "1") != 0)
    return 5;
  if (!v_foobar || std::strcmp(v_foobar, "2") != 0)
    return 6;
  if (v_missing != nullptr)
    return 7;

  // 3. <cmath>: runtime calls with volatile inputs (no libm.a on wasm64-wasip1)
  volatile double vx = 0.5;
  volatile double vy = 3.0;
  volatile double vz = 4.0;
  double x = vx;
  double y = vy;
  double z = vz;

  if (!near(std::sin(x) * std::sin(x) + std::cos(x) * std::cos(x), 1.0))
    return 8;
  if (!near(std::log(std::exp(x)), x))
    return 9;
  if (!near(std::sqrt(z), 2.0))
    return 10;
  if (!near(std::hypot(y, z), 5.0))
    return 11;
  if (!near(std::fma(y, z, x), 12.5))
    return 12;
  if (!near(std::pow(2.0, y), 8.0))
    return 13;
  if (!near(std::fmod(7.5, y), 1.5))
    return 14;

  // Runtime std::nexttoward(float|double, long double) without binary128 soft-float libcalls.
  volatile double v1 = 1.0;
  volatile double v0 = 0.0;
  volatile double vn = -1.0;
  volatile float vf1 = 1.0f;
  volatile float vf0 = 0.0f;
  if (std::nexttoward(static_cast<double>(v1), 2.0L) != 1.0 + DBL_EPSILON)
    return 22;
  if (std::nexttoward(static_cast<double>(v1), 1.0L) != 1.0)
    return 23;
  if (std::nexttoward(static_cast<double>(v1), 0.0L) != 1.0 - DBL_EPSILON * 0.5)
    return 24;
  if (std::nexttoward(static_cast<double>(vn), -2.0L) != -1.0 - DBL_EPSILON)
    return 25;
  if (std::nexttoward(static_cast<double>(v0), 1.0L) != DBL_TRUE_MIN)
    return 26;
  if (std::nexttoward(static_cast<double>(v0), -1.0L) != -DBL_TRUE_MIN)
    return 27;
  if (!std::signbit(std::nexttoward(static_cast<double>(v0), -0.0L)))
    return 28;
  if (std::nexttoward(static_cast<float>(vf1), 2.0L) != 1.0f + FLT_EPSILON)
    return 29;
  if (std::nexttoward(static_cast<float>(vf1), 1.0L) != 1.0f)
    return 30;
  if (std::nexttoward(static_cast<float>(vf1), 0.0L) != 1.0f - FLT_EPSILON * 0.5f)
    return 31;
  if (std::nexttoward(static_cast<float>(vf0), 1.0L) != FLT_TRUE_MIN)
    return 32;
  if (!std::isnan(std::nexttoward(static_cast<double>(v1),
                                  std::numeric_limits<long double>::quiet_NaN())))
    return 33;
  volatile double vnan = std::numeric_limits<double>::quiet_NaN();
  if (!std::isnan(std::nexttoward(static_cast<double>(vnan), 2.0L)))
    return 34;

  if (int rc = check_ld_runtime(); rc != 0)
    return rc;

  return 0;
}
