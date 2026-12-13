#include <print>
#include <ranges>

int main() {
  for (int n : std::views::iota(1, 4))
    std::println("{}", n);
}
