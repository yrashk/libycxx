// wasm64-wasip1 runtime test: <charconv> (int, float, double, long double), 128-bit compiler-rt
// helpers, <algorithm>, <ranges>, <optional>, <variant>, <expected>, and <cstring> primitives.
#include <ycxx/pal.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <variant>
#include <vector>

static void check(bool cond, int code) {
  if (!cond)
    ycxx_pal_exit(code);
}

static __int128 make_i128(std::int64_t hi, std::uint64_t lo) {
  return static_cast<__int128>((static_cast<unsigned __int128>(static_cast<std::uint64_t>(hi)) << 64) | lo);
}

int main() {
  // 1. <charconv> integer, float, double, long double round-trips
  {
    char buf[128] = {};
    auto r_int = std::to_chars(buf, buf + sizeof buf, -987654321012345LL);
    check(r_int.ec == std::errc{}, 1);
    long long parsed_int = 0;
    auto f_int = std::from_chars(buf, r_int.ptr, parsed_int);
    check(f_int.ec == std::errc{} && f_int.ptr == r_int.ptr && parsed_int == -987654321012345LL, 2);

    auto r_flt = std::to_chars(buf, buf + sizeof buf, 3.1415925f);
    check(r_flt.ec == std::errc{}, 3);
    float parsed_flt = 0.0f;
    auto f_flt = std::from_chars(buf, r_flt.ptr, parsed_flt);
    check(f_flt.ec == std::errc{} && parsed_flt == 3.1415925f, 4);

    auto r_dbl = std::to_chars(buf, buf + sizeof buf, -2.718281828459045);
    check(r_dbl.ec == std::errc{}, 5);
    double parsed_dbl = 0.0;
    auto f_dbl = std::from_chars(buf, r_dbl.ptr, parsed_dbl);
    check(f_dbl.ec == std::errc{} && parsed_dbl == -2.718281828459045, 6);

    const long double ld_val = 1.6180339887498948482045868343656381L;
    auto r_ld = std::to_chars(buf, buf + sizeof buf, ld_val);
    check(r_ld.ec == std::errc{}, 7);
    long double parsed_ld = 0.0L;
    auto f_ld = std::from_chars(buf, r_ld.ptr, parsed_ld);
    check(f_ld.ec == std::errc{} && f_ld.ptr == r_ld.ptr, 8);
    // Exact binary128 bit equality without needing soft-fp __eqtf2
    unsigned char b1[sizeof(long double)], b2[sizeof(long double)];
    std::memcpy(b1, &ld_val, sizeof ld_val);
    std::memcpy(b2, &parsed_ld, sizeof parsed_ld);
    check(std::memcmp(b1, b2, sizeof ld_val) == 0, 9);
  }

  // 2. 128-bit integer runtime builtins (volatile inputs prevent constant folding)
  {
    volatile unsigned __int128 ua = (static_cast<unsigned __int128>(0x123456789abcdef0ULL) << 64) | 0xfedcba9876543211ULL;
    volatile unsigned __int128 ub = (static_cast<unsigned __int128>(0x0000000000000017ULL) << 64) | 0x0000000000000005ULL;
    unsigned __int128 uq = ua / ub;
    unsigned __int128 ur = ua % ub;
    check(uq * ub + ur == ua && ur < ub, 20);

    volatile __int128 sa = make_i128(static_cast<std::int64_t>(0x8000000000000000ULL), 0ULL); // INT128_MIN
    volatile __int128 sb = static_cast<__int128>(7);
    __int128 sq = sa / sb;
    __int128 sr = sa % sb;
    check(sq * sb + sr == sa && sr == -2, 21);

    volatile __int128 sn = make_i128(-1, 0xfffffffffffffff0ULL); // -16
    volatile int sh4 = 4;
    volatile int sh64 = 64;
    volatile int sh100 = 100;
    check((sn >> sh4) == -1, 22);
    check((sn >> sh64) == -1, 23);
    check((sn >> sh100) == -1, 24);
    check((static_cast<unsigned __int128>(1) << sh100) >> sh100 == 1, 25);
  }

  // 3. <algorithm>, <ranges>, <optional>, <variant>, <expected>
  {
    std::vector<int> v = {9, 3, 7, 1, 5, 2, 8, 4, 6};
    std::ranges::sort(v);
    auto evens = v | std::views::filter([](int x) { return x % 2 == 0; })
                   | std::views::transform([](int x) { return x * 10; });
    std::vector<int> out;
    for (int x : evens)
      out.push_back(x);
    check(out.size() == 4 && out[0] == 20 && out[1] == 40 && out[2] == 60 && out[3] == 80, 30);

    std::optional<int> opt = 42;
    auto mapped = opt.transform([](int x) { return x + 8; });
    check(mapped.has_value() && *mapped == 50, 31);

    std::variant<int, std::string> var = std::string("wasm64");
    check(std::get<std::string>(var) == "wasm64", 32);

    std::expected<int, std::string> ok(77);
    std::expected<int, std::string> bad = std::unexpected(std::string("err"));
    check(ok.has_value() && *ok == 77, 33);
    check(!bad.has_value() && bad.error() == "err", 34);
  }

  // 4. Overlapping memmove (forward & backward), memset, memcmp, strcmp, strncmp
  {
    char buf[32] = "0123456789abcdef";
    std::memmove(buf + 4, buf, 12);
    check(std::strncmp(buf, "01230123456789ab", 16) == 0, 40);
    std::memmove(buf, buf + 4, 12);
    check(std::strncmp(buf, "0123456789ab", 12) == 0, 41);
    std::memset(buf, 'X', 8);
    buf[8] = '\0';
    check(std::strlen(buf) == 8 && std::strcmp(buf, "XXXXXXXX") == 0, 42);
  }

  return 0;
}
