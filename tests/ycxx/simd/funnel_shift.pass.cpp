// FLAGS: -DYCXX_PROPOSAL_P4010=1
// [simd.syn], [simd.bit] (P4010R1): std::simd::funnel_shift_left and std::simd::funnel_shift_right.
#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <simd>
#include <type_traits>
#include "check.hpp"

template <class V0, class V1>
concept can_vec_fshl = requires(const V0& h, const V0& l, const V1& s) {
  { std::simd::funnel_shift_left(h, l, s) } -> std::same_as<V0>;
};
template <class V0, class V1>
concept can_vec_fshr = requires(const V0& h, const V0& l, const V1& s) {
  { std::simd::funnel_shift_right(h, l, s) } -> std::same_as<V0>;
};
template <class V, class S>
concept can_uni_fshl = requires(const V& h, const V& l, S s) {
  { std::simd::funnel_shift_left(h, l, s) } -> std::same_as<V>;
};
template <class V, class S>
concept can_uni_fshr = requires(const V& h, const V& l, S s) {
  { std::simd::funnel_shift_right(h, l, s) } -> std::same_as<V>;
};

using U32 = std::simd::vec<std::uint32_t, 4>;
using I32 = std::simd::vec<std::int32_t, 4>;
using U16 = std::simd::vec<std::uint16_t, 4>;
using U32_8 = std::simd::vec<std::uint32_t, 8>;
using F32 = std::simd::vec<float, 4>;

// Valid constraints.
static_assert(can_vec_fshl<U32, U32>);
static_assert(can_vec_fshl<U32, I32>);
static_assert(can_vec_fshr<U32, U32>);
static_assert(can_vec_fshr<U32, I32>);
static_assert(can_uni_fshl<U32, int>);
static_assert(can_uni_fshl<U32, unsigned>);
static_assert(can_uni_fshl<U32, bool>);
static_assert(can_uni_fshr<U32, long long>);

// Rejected constraints.
static_assert(!can_vec_fshl<I32, I32>);    // signed V0
static_assert(!can_vec_fshr<I32, U32>);    // signed V0
static_assert(!can_vec_fshl<F32, I32>);    // floating V0
static_assert(!can_vec_fshl<U32, F32>);    // floating V1
static_assert(!can_vec_fshl<U32, U16>);    // sizeof(V0::value_type) != sizeof(V1::value_type)
static_assert(!can_vec_fshl<U32, U32_8>);  // V0::size() != V1::size()
static_assert(!can_uni_fshl<I32, int>);    // signed V
static_assert(!can_uni_fshr<F32, int>);    // floating V
static_assert(!can_uni_fshl<U32, double>); // non-integral S

// P4010R1 struck noexcept on all 4 SIMD overloads.
static_assert(!noexcept(std::simd::funnel_shift_left(U32{}, U32{}, U32{})));
static_assert(!noexcept(std::simd::funnel_shift_right(U32{}, U32{}, I32{})));
static_assert(!noexcept(std::simd::funnel_shift_left(U32{}, U32{}, 1)));
static_assert(!noexcept(std::simd::funnel_shift_right(U32{}, U32{}, 1)));

template <class U, class S>
constexpr bool check_simd_width() {
  constexpr int W = 4;
  constexpr int N = std::numeric_limits<U>::digits;
  using VU = std::simd::vec<U, W>;
  using VS = std::simd::vec<S, W>;

  VU hi([](int i) -> U { return static_cast<U>(0xA1B2C3D4E5F60718ULL + static_cast<unsigned long long>(i) * 0x1111111111111111ULL); });
  VU lo([](int i) -> U { return static_cast<U>(0x1020304050607080ULL + static_cast<unsigned long long>(i) * 0x0102030405060708ULL); });
  VS sv([](int i) -> S { return static_cast<S>((i * 3) % N); });

  auto vl = std::simd::funnel_shift_left(hi, lo, sv);
  auto vr = std::simd::funnel_shift_right(hi, lo, sv);
  for (int i = 0; i < W; ++i) {
    if (vl[i] != std::funnel_shift_left(hi[i], lo[i], sv[i]))
      return false;
    if (vr[i] != std::funnel_shift_right(hi[i], lo[i], sv[i]))
      return false;
  }

  for (int shift : {0, 1, N / 2, N - 1}) {
    auto ul = std::simd::funnel_shift_left(hi, lo, shift);
    auto ur = std::simd::funnel_shift_right(hi, lo, static_cast<unsigned>(shift));
    for (int i = 0; i < W; ++i) {
      if (ul[i] != std::funnel_shift_left(hi[i], lo[i], shift))
        return false;
      if (ur[i] != std::funnel_shift_right(hi[i], lo[i], shift))
        return false;
    }
  }
  return true;
}

static_assert(check_simd_width<std::uint8_t, std::int8_t>());
static_assert(check_simd_width<std::uint8_t, std::uint8_t>());
static_assert(check_simd_width<std::uint16_t, std::int16_t>());
static_assert(check_simd_width<std::uint32_t, std::int32_t>());
static_assert(check_simd_width<std::uint64_t, std::int64_t>());
static_assert(check_simd_width<std::uint64_t, std::uint64_t>());

int main() {
  CHECK((check_simd_width<std::uint8_t, std::int8_t>()));
  CHECK((check_simd_width<std::uint8_t, std::uint8_t>()));
  CHECK((check_simd_width<std::uint16_t, std::int16_t>()));
  CHECK((check_simd_width<std::uint32_t, std::int32_t>()));
  CHECK((check_simd_width<std::uint64_t, std::int64_t>()));
  CHECK((check_simd_width<std::uint64_t, std::uint64_t>()));
  return 0;
}
