// wasm64-wasip1 negative compile test: <iostream> requires the 'clib' hosted layer.
#include <iostream>

int main() {
  std::cout << "unreachable\n";
  return 0;
}
