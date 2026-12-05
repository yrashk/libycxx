/* wasm64-wasip1 0-argument C main(void) test (bin/ycxx-cc + libycxx-wasi-crt.a). */
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(void*) == 8, "wasm64 pointer size");
_Static_assert(sizeof(size_t) == 8, "wasm64 size_t size");

int main(void) {
  bool ok = (INT_MAX > 0) && (UINT64_MAX > 0xffffffffull);
  return ok ? 0 : 1;
}
