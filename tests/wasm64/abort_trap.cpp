// wasm64-wasip1 runtime death test: ycxx_pal_abort writes message to stderr and traps cleanly.
#include <ycxx/pal.h>

int main() {
  ycxx_pal_abort("wasm64-abort-check");
}
