// FLAGS: -DYCXX_PROPOSAL_P4010=1
// [bit.syn], [bit.funnel] (P4010R1): std::funnel_shift_left and std::funnel_shift_right.
#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <version>
#include "check.hpp"

#ifdef __cpp_lib_funnel_shift
#  error "__cpp_lib_funnel_shift must not be defined before adoption (#83)"
#endif

// Constraints: T is an unsigned integer type, S models integral.
template <class T, class S>
concept can_fshl = requires(T h, T l, S s) {
  { std::funnel_shift_left(h, l, s) } -> std::same_as<T>;
};
template <class T, class S>
concept can_fshr = requires(T h, T l, S s) {
  { std::funnel_shift_right(h, l, s) } -> std::same_as<T>;
};

static_assert(can_fshl<unsigned char, int>);
static_assert(can_fshl<unsigned short, unsigned>);
static_assert(can_fshl<unsigned int, bool>);
static_assert(can_fshl<unsigned long, long long>);
static_assert(can_fshl<unsigned long long, unsigned long long>);
static_assert(can_fshr<unsigned char, signed char>);
static_assert(can_fshr<unsigned int, char>);
static_assert(can_fshr<unsigned long long, char16_t>);

static_assert(!can_fshl<int, int>);
static_assert(!can_fshr<signed char, int>);
static_assert(!can_fshl<bool, int>);
static_assert(!can_fshr<bool, int>);
static_assert(!can_fshl<char, int>);
static_assert(!can_fshr<char8_t, int>);
static_assert(!can_fshl<float, int>);
static_assert(!can_fshl<unsigned, double>);
static_assert(!can_fshr<unsigned, void*>);

// P4010R1 struck noexcept (narrow contract: precondition 0 <= s < digits).
static_assert(!noexcept(std::funnel_shift_left(1u, 2u, 1)));
static_assert(!noexcept(std::funnel_shift_right(1u, 2u, 1)));

// Paper examples and exact bit-level checks in constant evaluation.
static_assert(std::funnel_shift_right(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 8) == std::uint16_t{0xCD12});
static_assert(std::funnel_shift_left(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 8) == std::uint16_t{0xCD12});
static_assert(std::funnel_shift_left(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 4) == std::uint16_t{0xBCD1});
static_assert(std::funnel_shift_right(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 4) == std::uint16_t{0xD123});
static_assert(std::funnel_shift_left(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 0) == std::uint16_t{0xABCD});
static_assert(std::funnel_shift_right(std::uint16_t{0xABCD}, std::uint16_t{0x1234}, 0) == std::uint16_t{0x1234});

// Shift count of type bool (false -> 0, true -> 1).
static_assert(std::funnel_shift_left(std::uint8_t{0xA5}, std::uint8_t{0x80}, false) == std::uint8_t{0xA5});
static_assert(std::funnel_shift_left(std::uint8_t{0xA5}, std::uint8_t{0x80}, true) == std::uint8_t{0x4B});
static_assert(std::funnel_shift_right(std::uint8_t{0x01}, std::uint8_t{0xA4}, false) == std::uint8_t{0xA4});
static_assert(std::funnel_shift_right(std::uint8_t{0x01}, std::uint8_t{0xA4}, true) == std::uint8_t{0xD2});

template <class T>
constexpr bool check_type() {
  constexpr int N = std::numeric_limits<T>::digits;
  const T hi = static_cast<T>(0xF0E1D2C3B4A59687ULL);
  const T lo = static_cast<T>(0x123456789ABCDEF0ULL);

  // s == 0 identities.
  if (std::funnel_shift_left(hi, lo, 0) != hi)
    return false;
  if (std::funnel_shift_right(hi, lo, 0) != lo)
    return false;

  for (int s = 0; s < N; ++s) {
    // Rotation equivalence when high == low.
    if (std::funnel_shift_left(hi, hi, s) != std::rotl(hi, s))
      return false;
    if (std::funnel_shift_right(lo, lo, s) != std::rotr(lo, s))
      return false;

    // Complement identity for 1 <= s < N.
    if (s > 0) {
      if (std::funnel_shift_left(hi, lo, s) != std::funnel_shift_right(hi, lo, N - s))
        return false;
    }

    // Multiple integral shift-count types agree.
    auto fl = std::funnel_shift_left(hi, lo, s);
    auto fr = std::funnel_shift_right(hi, lo, s);
    if (std::funnel_shift_left(hi, lo, static_cast<unsigned long long>(s)) != fl)
      return false;
    if (std::funnel_shift_right(hi, lo, static_cast<signed char>(s)) != fr)
      return false;
  }
  return true;
}

static_assert(check_type<unsigned char>());
static_assert(check_type<unsigned short>());
static_assert(check_type<unsigned int>());
static_assert(check_type<unsigned long>());
static_assert(check_type<unsigned long long>());

int main() {
  CHECK(check_type<unsigned char>());
  CHECK(check_type<unsigned short>());
  CHECK(check_type<unsigned int>());
  CHECK(check_type<unsigned long>());
  CHECK(check_type<unsigned long long>());

  // Runtime non-constant shift counts.
  volatile int s = 12;
  std::uint32_t hi = 0x12345678u;
  std::uint32_t lo = 0x9ABCDEF0u;
  CHECK(std::funnel_shift_left(hi, lo, static_cast<int>(s)) == 0x456789ABu);
  CHECK(std::funnel_shift_right(hi, lo, static_cast<int>(s)) == 0x6789ABCDu);
  return 0;
}
