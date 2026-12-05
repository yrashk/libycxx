/* wasm64-wasip1 C wrapper smoke test (bin/ycxx-cc + libycxx-wasi-crt.a). */
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(void*) == 8, "wasm64 pointer size");
_Static_assert(sizeof(size_t) == 8, "wasm64 size_t size");

int main(int argc, char** argv) {
  if (argc != 2 || argv == NULL || argv[0] == NULL || argv[1] == NULL)
    return 1;
  if (argv[1][0] != 'o' || argv[1][1] != 'k' || argv[1][2] != '\0')
    return 2;
  return 0;
}
