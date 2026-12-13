#include <expected>
#include <print>
#include <string>

int main() {
  std::expected<int, std::string> n =
      std::unexpected("missing");
  std::println("{}", n.value_or(42));
}
