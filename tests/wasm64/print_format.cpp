// wasm64-wasip1 runtime test: std::print, std::println, std::format (including {:L} classic
// locale and floating point), stderr PAL write, and terminal query.
#include <ycxx/pal.h>

#include <format>
#include <print>
#include <string>
#include <vector>

int main() {
  std::println("wasm64-print: {} {:x} {:.2f}", "ok", 0xdeadbeefu, 3.25);
  std::print("formatted-classic: {}\n", std::format("{:L} {:L}", 12345, true));
  std::vector<int> nums = {1, 2, 3, 4};
  std::println("range: {}", nums);

  const std::string err = "wasm64-stderr: ok\n";
  ycxx_pal_size written = 0;
  if (ycxx_pal_write(ycxx_pal_stderr, err.data(), err.size(), &written) != 0 || written != err.size())
    return 1;

  // Piped/captured output in test runner is not a terminal; ensure call succeeds without trapping.
  const int tty = ycxx_pal_is_terminal(ycxx_pal_stdout);
  if (tty != 0 && tty != 1)
    return 2;
  return 0;
}
