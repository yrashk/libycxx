// libycxx ABI runtime: static-local guards ([ABI] 3.3.2).
// An archive member of their own: a ThreadSanitizer program gets the sanitizer runtime's
// __cxa_guard_* (Clang links that runtime whole, ahead of the program's archives), and this
// member is then never pulled in, instead of clashing with it (DECISIONS §6, sanitizer builds).
#include <cstddef>
#include <cstdint>
#include <exception>
#include <ycxx/pal.h>

#include "entry.hpp"

namespace {

// The guards this thread is initializing, innermost last. Re-entering one of them is recursive
// initialization, undefined by [stmt.dcl]/3; it would otherwise wait for itself forever, so it
// terminates. (Nesting deeper than the stack is not tracked.)
constexpr int max_nesting = 128;
constinit thread_local const void* initializing[max_nesting];
constinit thread_local int nesting;

bool initializing_here(const void* __g) noexcept {
  for (int i = 0; i < nesting && i < max_nesting; ++i)
    if (initializing[i] == __g)
      return true;
  return false;
}
void push_initializing(const void* __g) noexcept {
  if (nesting < max_nesting)
    initializing[nesting] = __g;
  ++nesting;
}
void pop_initializing() noexcept { --nesting; }

void finish_guard(ycxx_pal_u32* state, ycxx_pal_u32 next, ycxx_pal_u32 waiters) noexcept {
  if (__atomic_exchange_n(state, next, __ATOMIC_ACQ_REL) == waiters)
    ycxx_pal_wake_all(state);
}

template <std::size_t>
struct guard_ops;

// The 64-bit guard object: its first byte is the "initialization complete" flag that compiled
// code tests inline. The second 32-bit word is ours: 0 idle, 1 initializing, 2 initializing with
// waiters.
template <>
struct guard_ops<8> {
  struct guard_view {
    unsigned char* done;
    ycxx_pal_u32* state;
  };
  static guard_view view(std::int64_t* __g) noexcept {
    return {reinterpret_cast<unsigned char*>(__g), reinterpret_cast<ycxx_pal_u32*>(__g) + 1};
  }
  enum : ycxx_pal_u32 { idle = 0, __busy = 1, busy_waiters = 2 };

  static int acquire(std::int64_t* __g) {
    const guard_view __v = view(__g);
    for (;;) {
      if (__atomic_load_n(__v.done, __ATOMIC_ACQUIRE))
        return 0;
      ycxx_pal_u32 s = idle;
      if (__atomic_compare_exchange_n(__v.state, &s, __busy, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE)) {
        // Completed between the two loads?
        if (__atomic_load_n(__v.done, __ATOMIC_ACQUIRE)) {
          finish_guard(__v.state, idle, busy_waiters);
          return 0;
        }
        push_initializing(__g);
        return 1;
      }
      if (initializing_here(__g))
        std::terminate();
      if (s == __busy && !__atomic_compare_exchange_n(__v.state, &s, busy_waiters, false, __ATOMIC_ACQUIRE,
                                                      __ATOMIC_ACQUIRE))
        continue;
      ycxx_pal_wait(__v.state, busy_waiters);
    }
  }

  static void release(std::int64_t* __g) noexcept {
    const guard_view __v = view(__g);
    pop_initializing();
    __atomic_store_n(__v.done, 1, __ATOMIC_RELEASE);
    finish_guard(__v.state, idle, busy_waiters);
  }

  static void abort(std::int64_t* __g) noexcept {
    pop_initializing();
    finish_guard(view(__g).state, idle, busy_waiters);
  }
};

// The 32-bit guard object (wasm32): all state lives in the single 32-bit word so offset +4 is
// never touched. Byte 0 stays 0 while idle or initializing and becomes 1 only on release,
// satisfying both Clang's bit-0 fast-path and Itanium's byte-0 fast-path.
template <>
struct guard_ops<4> {
  enum : ycxx_pal_u32 {
    idle = 0u,
    done = 1u,
    __busy = 1u << 8,
    busy_waiters = 2u << 8,
  };

  static int acquire(std::uint32_t* __g) {
    for (;;) {
      ycxx_pal_u32 cur = __atomic_load_n(__g, __ATOMIC_ACQUIRE);
      if ((cur & done) != 0u)
        return 0;
      if (cur == idle) {
        if (__atomic_compare_exchange_n(__g, &cur, __busy, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
          push_initializing(__g);
          return 1;
        }
        continue;
      }
      if (initializing_here(__g))
        std::terminate();
      if (cur == __busy &&
          !__atomic_compare_exchange_n(__g, &cur, busy_waiters, false, __ATOMIC_RELAXED, __ATOMIC_ACQUIRE))
        continue;
      ycxx_pal_wait(__g, busy_waiters);
    }
  }

  static void release(std::uint32_t* __g) noexcept {
    pop_initializing();
    finish_guard(__g, done, busy_waiters);
  }

  static void abort(std::uint32_t* __g) noexcept {
    pop_initializing();
    finish_guard(__g, idle, busy_waiters);
  }
};

} // namespace

extern "C" {

// Returns 1 when the caller must run the initialization (then __cxa_guard_release or
// __cxa_guard_abort follows), 0 when it is already complete. A thread that finds another one
// initializing blocks until that completes or aborts ([stmt.dcl]/3).
int __ycxx_abi_guard_acquire(__ycxx_abi_guard_t* __g) {
  return guard_ops<sizeof(__ycxx_abi_guard_t)>::acquire(__g);
}

void __ycxx_abi_guard_release(__ycxx_abi_guard_t* __g) noexcept {
  guard_ops<sizeof(__ycxx_abi_guard_t)>::release(__g);
}

void __ycxx_abi_guard_abort(__ycxx_abi_guard_t* __g) noexcept {
  guard_ops<sizeof(__ycxx_abi_guard_t)>::abort(__g);
}

} // extern "C"
