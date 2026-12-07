// libycxx raw WASI preview 1 CRT: _start entry point and global constructor/destructor lifecycle.
// References __main_void strongly so static archives defining int main() are extracted; fallback
// archive members chain __main_void -> _Z4mainv -> __main_argc_argv -> _Z4mainiPPc -> main so
// every C/C++ hosted and freestanding main form is extracted from archives and a missing main
// produces an undefined-symbol diagnostic for `main`.
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("proc_exit")))
_Noreturn extern void wasi_proc_exit(uint32_t rval);

__attribute__((__weak__)) extern void __wasm_call_ctors(void);
__attribute__((__weak__)) extern void __cxa_finalize(void* dso);
extern int __main_void(void);

__attribute__((__export_name__("_start")))
void _start(void) {
  if (__wasm_call_ctors != NULL)
    __wasm_call_ctors();

  int rc = __main_void();

  if (__cxa_finalize != NULL)
    __cxa_finalize(NULL);

  wasi_proc_exit((uint32_t)rc);
  __builtin_trap();
}
