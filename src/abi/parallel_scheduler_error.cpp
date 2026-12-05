// libycxx ABI runtime: a typed allocation error for the exception-disabled scheduler,
// including when its translation unit also lacks RTTI. This TU is always built with RTTI
// (and with exceptions when YCXX_EXCEPTIONS=ON).
#include <exception>
#include <new>
#include <ycxx/core/error.hpp>

namespace [[__gnu__::__visibility__("hidden")]] __ycxx { namespace __abi {

std::exception_ptr __parallel_scheduler_bad_alloc() noexcept {
#if _YCXX_HAS_EXCEPTIONS
  try {
    ::__ycxx::__detail::__raise_with(ycxx_error_bad_alloc, "std::bad_alloc", [] { return std::bad_alloc(); });
  } catch (...) {
    return std::current_exception();
  }
#else
  return std::make_exception_ptr(std::bad_alloc());
#endif
}

}} // namespace __ycxx::__abi
