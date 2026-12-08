// libycxx raw WASI preview 1 CRT: _initialize reactor entry point.
// Compiled as a separate archive member of libycxx-wasi-crt.a so command links (--entry=_start)
// never pull it and reactor links (--entry=_initialize) never pull crt_start.c or require main.
#include <stddef.h>

__attribute__((__weak__)) extern void __wasm_call_ctors(void);

__attribute__((__export_name__("_initialize")))
void _initialize(void) {
  static int initialized = 0;
  if (initialized)
    __builtin_trap();
  initialized = 1;
  if (__wasm_call_ctors != NULL)
    __wasm_call_ctors();
}
