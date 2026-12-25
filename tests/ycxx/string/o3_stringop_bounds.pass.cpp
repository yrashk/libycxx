// [string.op.plus], [string.find], [string.view.find]: prefixing a temporary string with a
// literal longer than the inline SSO buffer and calling find(char) after erase() must not trigger
// false-positive -Warray-bounds, -Wstringop-overflow, or -Wstringop-overread under GCC 16
// -O3 -DNDEBUG (#51).
// REQUIRES: gcc
// FLAGS: -O3 -DNDEBUG -Werror=array-bounds -Werror=stringop-overflow -Werror=stringop-overread
#include <algorithm>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include "check.hpp"

struct Refused {
  std::string reason;
};

[[__gnu__::__noinline__]] std::expected<int, std::string> prefix_error_code(std::error_code ec) {
  if (ec)
    return std::unexpected("cannot locate the invoking directory for rule compiler discovery: " + ec.message());
  return 0;
}

[[__gnu__::__noinline__]] std::expected<int, std::string> prefix_optional(const std::optional<Refused>& r) {
  return std::unexpected("the daemon refused: " + (r ? r->reason : "?"));
}

[[__gnu__::__noinline__]] std::string trim_mantissa(double v, int digits, std::string_view suffix) {
  std::string s = std::format("{:.{}e}", v, digits == 0 ? 40 : digits - 1);
  if (digits == 0) {
    auto e = s.find('e');
    auto last = s.find_last_not_of('0', e - 1);
    auto end = s[last] == '.' ? last : last + 1;
    s.erase(end, e - end);
  }
  auto e = s.find('e');
  std::string mantissa = s.substr(0, e);
  char sign = s[e + 1];
  std::string exponent = s.substr(e + 2);
  exponent.erase(0, std::min(exponent.find_first_not_of('0'), exponent.size() - 1));
  return std::format("{}e{}{}{}", mantissa, sign == '-' ? "-" : "+", exponent, suffix);
}

int main() {
  auto ok = prefix_error_code(std::error_code{});
  CHECK(ok.has_value() && *ok == 0);

  auto err = prefix_error_code(std::make_error_code(std::errc::no_such_file_or_directory));
  CHECK(!err.has_value());
  CHECK(err.error().starts_with("cannot locate the invoking directory for rule compiler discovery: "));

  auto r1 = prefix_optional(std::nullopt);
  CHECK(!r1.has_value() && r1.error() == "the daemon refused: ?");

  auto r2 = prefix_optional(Refused{"busy right now, try again later"});
  CHECK(!r2.has_value() && r2.error() == "the daemon refused: busy right now, try again later");

  CHECK(trim_mantissa(1.5, 0, "f") == "1.5e+0f");
  CHECK(trim_mantissa(1.0, 0, "") == "1e+0");
  CHECK(trim_mantissa(0.0625, 3, "") == "6.25e-2");
  return 0;
}
