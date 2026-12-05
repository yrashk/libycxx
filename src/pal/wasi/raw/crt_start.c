// libycxx raw WASI preview 1 CRT: _start entry point, global constructor/destructor lifecycle,
// WASI argv forwarding (widening 32-bit WASI pointers to pointer-width char*), and weak main
// dispatch covering both freestanding-mangled C++ main (_Z4mainiPPc, _Z4mainv) and C/hosted main
// (__main_argc_argv, __original_main, main).
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("args_sizes_get")))
extern uint32_t wasi_args_sizes_get(uint32_t argc_out, uint32_t argv_buf_size_out);

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("args_get")))
extern uint32_t wasi_args_get(uint32_t argv, uint32_t argv_buf);

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("proc_exit")))
_Noreturn extern void wasi_proc_exit(uint32_t rval);

__attribute__((__weak__)) extern void __wasm_call_ctors(void);
__attribute__((__weak__)) extern void __cxa_finalize(void* dso);
__attribute__((__weak__)) extern int _Z4mainiPPc(int argc, char** argv);
__attribute__((__weak__)) extern int _Z4mainv(void);
__attribute__((__weak__)) extern int __main_argc_argv(int argc, char** argv);
__attribute__((__weak__)) extern int __original_main(void);
__attribute__((__weak__)) extern int main(int argc, char** argv);
__attribute__((__weak__, __visibility__("hidden"))) extern void* ycxx_pal_allocate(size_t size, size_t align);

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0x100000000ull - a;
}

static void load_wasi_args(int* out_argc, char*** out_argv) {
  static uint32_t wasi_argc;
  static uint32_t wasi_buf_size;
  static uint32_t static_argv32[64];
  static char* static_argv[65];
  static char static_argbuf[4096];

  static_argv[0] = NULL;
  *out_argc = 0;
  *out_argv = static_argv;

  if (!fits_wasi32((uintptr_t)&wasi_argc, sizeof wasi_argc) ||
      !fits_wasi32((uintptr_t)&wasi_buf_size, sizeof wasi_buf_size))
    return;

  if (wasi_args_sizes_get((uint32_t)(uintptr_t)&wasi_argc,
                          (uint32_t)(uintptr_t)&wasi_buf_size) != 0u)
    return;

  if (wasi_argc == 0u || wasi_argc > 0x7fffffffu)
    return;

  uint32_t* argv32 = NULL;
  char** argv = NULL;
  char* argbuf = NULL;

  if (wasi_argc <= 64u && wasi_buf_size <= sizeof static_argbuf) {
    argv32 = static_argv32;
    argv = static_argv;
    argbuf = static_argbuf;
  } else if (ycxx_pal_allocate != NULL) {
    size_t count = (size_t)wasi_argc;
    size_t buf_sz = wasi_buf_size == 0u ? 1u : (size_t)wasi_buf_size;
    if (count > ((size_t)-1 / sizeof(char*)) - 1u ||
        count > (size_t)-1 / sizeof(uint32_t))
      return;
    argv32 = (uint32_t*)ycxx_pal_allocate(count * sizeof(uint32_t), _Alignof(uint32_t));
    argbuf = (char*)ycxx_pal_allocate(buf_sz, 1u);
    argv = (char**)ycxx_pal_allocate((count + 1u) * sizeof(char*), _Alignof(char*));
    if (argv32 == NULL || argbuf == NULL || argv == NULL)
      return;
  } else {
    return;
  }

  size_t argv32_bytes = (size_t)wasi_argc * sizeof(uint32_t);
  size_t argbuf_bytes = (size_t)wasi_buf_size;
  if (!fits_wasi32((uintptr_t)argv32, argv32_bytes) ||
      !fits_wasi32((uintptr_t)argbuf, argbuf_bytes))
    return;

  if (wasi_args_get((uint32_t)(uintptr_t)argv32, (uint32_t)(uintptr_t)argbuf) != 0u)
    return;

  for (uint32_t i = 0; i < wasi_argc; ++i)
    argv[i] = (char*)(uintptr_t)argv32[i];
  argv[wasi_argc] = NULL;

  *out_argc = (int)wasi_argc;
  *out_argv = argv;
}

__attribute__((__export_name__("_start")))
void _start(void) {
  if (__wasm_call_ctors != NULL)
    __wasm_call_ctors();

  int rc = 0;
  int argc = 0;
  char** argv = NULL;

  if (_Z4mainiPPc != NULL) {
    load_wasi_args(&argc, &argv);
    rc = _Z4mainiPPc(argc, argv);
  } else if (_Z4mainv != NULL) {
    rc = _Z4mainv();
  } else if (__main_argc_argv != NULL) {
    load_wasi_args(&argc, &argv);
    rc = __main_argc_argv(argc, argv);
  } else if (__original_main != NULL) {
    rc = __original_main();
  } else if (main != NULL) {
    load_wasi_args(&argc, &argv);
    rc = main(argc, argv);
  }

  if (__cxa_finalize != NULL)
    __cxa_finalize(NULL);

  wasi_proc_exit((uint32_t)rc);
  __builtin_trap();
}
