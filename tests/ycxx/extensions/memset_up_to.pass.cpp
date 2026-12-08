// The extension's length hint, exact range of stores, conversion, and return value.
#include <ycxx/cstring.hpp>
#include <cstring>
#include "check.hpp"

template <std::size_t Limit>
concept HasFill = requires { ycxx::memset_up_to<Limit>(nullptr, 0, 0); };

static_assert(!HasFill<0>);
static_assert(HasFill<1>);
static_assert(HasFill<128>);
static_assert(!HasFill<129>);
static_assert(noexcept(ycxx::memset_up_to(nullptr, 0, 0)));

template <std::size_t Limit>
void sweep() {
  alignas(64) unsigned char actual[448];
  alignas(64) unsigned char expected[448];
  constexpr int values[] = {0, 0x5a, 0x80, 0xff, 0x123, -2};
  for (std::size_t offset = 0; offset < 64; ++offset) {
    for (std::size_t length = 0; length <= 300; ++length) {
      for (int value : values) {
        const auto guard = static_cast<unsigned char>(~value);
        std::memset(actual, guard, sizeof actual);
        std::memset(expected, guard, sizeof expected);
        auto* dst = actual + 64 + offset;
        std::memset(expected + 64 + offset, value, length);
        CHECK(ycxx::memset_up_to<Limit>(dst, value, length) == dst);
        CHECK(std::memcmp(actual, expected, sizeof actual) == 0);
      }
    }
  }
}

int main() {
  volatile std::size_t zero = 0;
  CHECK(ycxx::memset_up_to(nullptr, 0xff, zero) == nullptr);
  sweep<1>();
  sweep<16>();
  sweep<17>();
  sweep<32>();
  sweep<33>();
  sweep<64>();
  sweep<65>();
  sweep<128>();
  unsigned char bytes[3] = {};
  CHECK(ycxx::memset_up_to(bytes, -1, 2) == bytes);
  CHECK(bytes[0] == 255 && bytes[1] == 255 && bytes[2] == 0);
}
