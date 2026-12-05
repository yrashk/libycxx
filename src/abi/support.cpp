// libycxx ABI runtime: pure/deleted virtual calls, the helpers compilers call to throw
// (bad_cast, bad_typeid, bad_array_new_length), thread_local destructor registration, the new
// handler. (The static-local guards are guard.cpp's; std::nothrow is nothrow.cpp's.)
#include <exception>
#include <new>
#include <typeinfo>
#include <ycxx/core/error.hpp>
#include <ycxx/pal.h>

#include "entry.hpp"

namespace {

std::new_handler new_handler_v;

[[noreturn]] void fatal(const char* __msg) noexcept { ycxx_pal_abort(__msg); }

} // namespace

extern "C" {

[[noreturn]] void __ycxx_abi_pure_virtual() { fatal("pure virtual function called"); }
[[noreturn]] void __ycxx_abi_deleted_virtual() { fatal("deleted virtual function called"); }

[[noreturn]] void __ycxx_abi_bad_cast() {
#if _YCXX_HAS_EXCEPTIONS
  throw std::bad_cast();
#else
  ::ycxx_error_handler(ycxx_error_bad_cast, "std::bad_cast");
#endif
}
[[noreturn]] void __ycxx_abi_bad_typeid() {
#if _YCXX_HAS_EXCEPTIONS
  throw std::bad_typeid();
#else
  ::ycxx_error_handler(ycxx_error_bad_typeid, "std::bad_typeid");
#endif
}
[[noreturn]] void __ycxx_abi_throw_bad_array_new_length() {
#if _YCXX_HAS_EXCEPTIONS
  throw std::bad_array_new_length();
#else
  ::ycxx_error_handler(ycxx_error_bad_array_new_length, "std::bad_array_new_length");
#endif
}

int __ycxx_abi_thread_atexit(void (*dtor)(void*), void* __obj, void* __dso) noexcept {
  if (ycxx_pal_thread_atexit(dtor, __obj, __dso) != 0)
    fatal("cannot register a thread_local destructor");
  return 0;
}

} // extern "C"

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] std { inline namespace __y1 {

new_handler set_new_handler(new_handler __f) noexcept { return __atomic_exchange_n(&new_handler_v, __f, __ATOMIC_ACQ_REL); }
new_handler get_new_handler() noexcept { return __atomic_load_n(&new_handler_v, __ATOMIC_ACQUIRE); }

}} // namespace std
