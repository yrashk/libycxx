// libycxx raw WASI preview 1 CRT: _start entry point, global constructor/destructor lifecycle,
// WASI argv forwarding (widening 32-bit WASI pointers to pointer-width char*), and weak main
// dispatch covering both freestanding-mangled C++ main (_Z4mainiPPc, _Z4mainv) and C/hosted main
// (__main_argc_argv, __main_void, __original_main, main).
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
__attribute__((__weak__)) extern int __main_void(void);
__attribute__((__weak__)) extern int __original_main(void);
__attribute__((__weak__)) extern int main(int argc, char** argv);
__attribute__((__weak__, __visibility__("hidden"))) extern void* ycxx_pal_allocate(size_t size, size_t align);

_Static_assert(sizeof(char*) % _Alignof(uint32_t) == 0, "char* size aligns uint32_t");

static bool fits_wasi32(uintptr_t addr, size_t len) {
  uint64_t a = (uint64_t)addr;
  uint64_t l = (uint64_t)len;
  return a <= 0xffffffffull && l <= 0xffffffffull - a;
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
  } else {
    size_t count = (size_t)wasi_argc;
    size_t buf_sz = wasi_buf_size == 0u ? 1u : (size_t)wasi_buf_size;
    if (count > ((size_t)-1 / sizeof(char*)) - 1u ||
        count > (size_t)-1 / sizeof(uint32_t))
      return;
    size_t argv_bytes = (count + 1u) * sizeof(char*);
    size_t argv32_bytes = count * sizeof(uint32_t);
    if (ycxx_pal_allocate != NULL) {
      argv32 = (uint32_t*)ycxx_pal_allocate(argv32_bytes, _Alignof(uint32_t));
      argbuf = (char*)ycxx_pal_allocate(buf_sz, 1u);
      argv = (char**)ycxx_pal_allocate(argv_bytes, _Alignof(char*));
      if (argv32 == NULL || argbuf == NULL || argv == NULL)
        return;
    } else {
      if (argv_bytes > (size_t)-1 - argv32_bytes)
        return;
      size_t meta_bytes = argv_bytes + argv32_bytes;
      if (meta_bytes > (size_t)-1 - buf_sz)
        return;
      size_t total = meta_bytes + buf_sz;
      const size_t page = 65536u;
      if (total > (size_t)-1 - (page - 1u))
        return;
      size_t pages = (total + (page - 1u)) / page;
      size_t cur_pages = __builtin_wasm_memory_size(0);
      if (pages >= 0x10000u || cur_pages >= 0x10000u - pages)
        return;
      size_t prev_pages = __builtin_wasm_memory_grow(0, pages);
      if (prev_pages == (size_t)-1 || prev_pages >= 0x10000u - pages)
        return;
      uintptr_t base = (uintptr_t)prev_pages * (uintptr_t)page;
      argv = (char**)base;
      argv32 = (uint32_t*)(base + argv_bytes);
      argbuf = (char*)(base + meta_bytes);
    }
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
  } else if (__main_void != NULL) {
    rc = __main_void();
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
