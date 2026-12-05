// libycxx raw WASI preview 1 CRT: Itanium C++ ABI atexit (__dso_handle, __cxa_atexit,
// __cxa_finalize) and C/C++ termination hooks (atexit, at_quick_exit, exit, _Exit, quick_exit,
// abort). Uses static LIFO tables with zero dependency on the 'memory' layer.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

__attribute__((__import_module__("wasi_snapshot_preview1"), __import_name__("proc_exit")))
_Noreturn extern void wasi_proc_exit(uint32_t rval);

enum {
  wasi_atexit_cap = 512,
  wasi_quick_exit_cap = 64
};

struct atexit_entry {
  void (*cxa_fn)(void*);
  void (*void_fn)(void);
  void* arg;
  void* dso;
};

void* __dso_handle = &__dso_handle;

static struct atexit_entry atexit_table[wasi_atexit_cap];
static size_t atexit_count = 0;

static void (*quick_exit_table[wasi_quick_exit_cap])(void);
static size_t quick_exit_count = 0;

static bool exit_in_progress = false;
static bool quick_exit_in_progress = false;

int __cxa_atexit(void (*func)(void*), void* arg, void* dso) {
  if (func == NULL || atexit_count >= wasi_atexit_cap)
    return -1;
  atexit_table[atexit_count].cxa_fn = func;
  atexit_table[atexit_count].void_fn = NULL;
  atexit_table[atexit_count].arg = arg;
  atexit_table[atexit_count].dso = dso;
  ++atexit_count;
  return 0;
}

int atexit(void (*func)(void)) {
  if (func == NULL || atexit_count >= wasi_atexit_cap)
    return -1;
  atexit_table[atexit_count].cxa_fn = NULL;
  atexit_table[atexit_count].void_fn = func;
  atexit_table[atexit_count].arg = NULL;
  atexit_table[atexit_count].dso = &__dso_handle;
  ++atexit_count;
  return 0;
}

// Itanium C++ ABI 3.3.5.3: invoke matching handlers in reverse registration order; restart from
// the top after each invocation so handlers registered during destruction run in strict LIFO order.
void __cxa_finalize(void* dso) {
  for (;;) {
    size_t i = atexit_count;
    bool ran = false;
    while (i > 0) {
      --i;
      void (*cxa_fn)(void*) = atexit_table[i].cxa_fn;
      void (*void_fn)(void) = atexit_table[i].void_fn;
      if (cxa_fn == NULL && void_fn == NULL)
        continue;
      if (dso != NULL && atexit_table[i].dso != dso)
        continue;
      void* arg = atexit_table[i].arg;
      atexit_table[i].cxa_fn = NULL;
      atexit_table[i].void_fn = NULL;
      atexit_table[i].arg = NULL;
      atexit_table[i].dso = NULL;
      if (cxa_fn != NULL)
        cxa_fn(arg);
      else
        void_fn();
      ran = true;
      break;
    }
    if (!ran)
      break;
  }
}

int at_quick_exit(void (*func)(void)) {
  if (func == NULL || quick_exit_count >= wasi_quick_exit_cap)
    return -1;
  quick_exit_table[quick_exit_count++] = func;
  return 0;
}

_Noreturn void exit(int status) {
  if (!exit_in_progress) {
    exit_in_progress = true;
    __cxa_finalize(NULL);
  }
  wasi_proc_exit((uint32_t)status);
  __builtin_trap();
}

_Noreturn void _Exit(int status) {
  wasi_proc_exit((uint32_t)status);
  __builtin_trap();
}

_Noreturn void quick_exit(int status) {
  if (!quick_exit_in_progress) {
    quick_exit_in_progress = true;
    for (;;) {
      size_t i = quick_exit_count;
      bool ran = false;
      while (i > 0) {
        --i;
        void (*fn)(void) = quick_exit_table[i];
        if (fn == NULL)
          continue;
        quick_exit_table[i] = NULL;
        fn();
        ran = true;
        break;
      }
      if (!ran)
        break;
    }
  }
  wasi_proc_exit((uint32_t)status);
  __builtin_trap();
}

_Noreturn void abort(void) { __builtin_trap(); }
