// [format.syn], [format.fmt.string] (P3953R3): dynamic_format(s) yields an exposition-only
// dynamic-format-string from which basic_format_string is constructible without compile-time
// checking, usable both at run time and during constant evaluation.
// REQUIRES: exceptions
#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include "check.hpp"

static_assert(__cpp_lib_format >= 202603L);
static_assert(noexcept(std::dynamic_format(std::string_view("x"))));
static_assert(noexcept(std::dynamic_format(std::wstring_view(L"x"))));
static_assert(!std::is_copy_constructible_v<decltype(std::dynamic_format(std::string_view("x")))>);
static_assert(!std::is_copy_assignable_v<decltype(std::dynamic_format(std::string_view("x")))>);
static_assert(!std::is_copy_constructible_v<decltype(std::dynamic_format(std::wstring_view(L"x")))>);
static_assert(!std::is_copy_assignable_v<decltype(std::dynamic_format(std::wstring_view(L"x")))>);

// Usable during constant evaluation (the motivation of P3953R3).
constexpr bool check_constexpr() {
  std::string_view fmt = "{}+{}={}";
  if (std::format(std::dynamic_format(fmt), 2, 3, 5) != "2+3=5")
    return false;
  if (std::formatted_size(std::dynamic_format(std::string_view("{:>4}")), 7) != 4)
    return false;
  char buf[8]{};
  auto r = std::format_to_n(buf, 8, std::dynamic_format(std::string_view("{:x}")), 26);
  if (r.size != 2 || std::string_view(buf, 2) != "1a")
    return false;
  if (std::format(std::dynamic_format(std::wstring_view(L"{}")), 9) != L"9")
    return false;
  return true;
}
static_assert(check_constexpr());

int main() {
  std::string fmt = "{}-{}";
  CHECK(std::format(std::dynamic_format(fmt), 1, 2) == "1-2");
  CHECK(std::format(std::dynamic_format(std::string_view("{:>3}")), 7) == "  7");
  CHECK(std::format(std::dynamic_format(L"{}"), 5) == L"5");

  bool threw = false;
  try {
    (void)std::format(std::dynamic_format("{:s}"), 1);
  } catch (const std::format_error&) {
    threw = true;
  }
  CHECK(threw);

  threw = false;
  try {
    (void)std::format(std::dynamic_format("{} {}"), 1);
  } catch (const std::format_error&) {
    threw = true;
  }
  CHECK(threw);

  std::format_string<int> fs = std::dynamic_format("{:x}");
  CHECK(std::format(fs, 255) == "ff");
  char buf[8]{};
  auto r = std::format_to_n(buf, 8, std::dynamic_format("{}"), 12);
  CHECK(r.size == 2 && std::string_view(buf, 2) == "12");
  CHECK(std::formatted_size(std::dynamic_format("{:04d}"), 7) == 4);
  return 0;
}
