// libycxx ABI runtime: the static-local guards under the Itanium C++ ABI's names (3.3.3),
// forwarding to the runtime's own (entry.hpp, DECISIONS §20.6).
#include <cstdint>

#include "../entry.hpp"

extern "C" {
[[__gnu__::__visibility__("hidden")]] int __cxa_guard_acquire(__ycxx_abi_guard_t* __g) {
#if _YCXX_HAS_MUSTTAIL
  __attribute__((__musttail__)) return __ycxx_abi_guard_acquire(__g);
#else
  return __ycxx_abi_guard_acquire(__g);
#endif
}
[[__gnu__::__visibility__("hidden")]] void __cxa_guard_release(__ycxx_abi_guard_t* __g) noexcept {
#if _YCXX_HAS_MUSTTAIL
  __attribute__((__musttail__)) return __ycxx_abi_guard_release(__g);
#else
  return __ycxx_abi_guard_release(__g);
#endif
}
[[__gnu__::__visibility__("hidden")]] void __cxa_guard_abort(__ycxx_abi_guard_t* __g) noexcept {
#if _YCXX_HAS_MUSTTAIL
  __attribute__((__musttail__)) return __ycxx_abi_guard_abort(__g);
#else
  return __ycxx_abi_guard_abort(__g);
#endif
}
} // extern "C"
