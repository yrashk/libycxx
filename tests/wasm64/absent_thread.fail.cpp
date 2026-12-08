// wasm64-wasip1 negative compile test: std::thread requires the 'threads' hosted layer.
#include <thread>

int main() {
  std::thread t([] {});
  t.join();
  return 0;
}
