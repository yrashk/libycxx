// libycxx hosted runtime: the current rounding direction for <cmath>'s rint, nearbyint and
// lrint of a type the C library does not compute (std::float128_t where libm has no *f128
// functions, cfg::c_math_float128; ycxx/core/cmath_impl.hpp). Built everywhere, so that every
// platform compiles it.
#include <cfenv>
#include <cmath>

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] __ycxx { namespace __detail::__cm {

__ycxx::__detail::__fpm::__fp_rint_mode __current_rounding() noexcept {
  switch (std::fegetround()) {
#ifdef FE_DOWNWARD
  case FE_DOWNWARD:
    return __ycxx::__detail::__fpm::__fp_rint_mode::floor;
#endif
#ifdef FE_UPWARD
  case FE_UPWARD:
    return __ycxx::__detail::__fpm::__fp_rint_mode::ceil;
#endif
#ifdef FE_TOWARDZERO
  case FE_TOWARDZERO:
    return __ycxx::__detail::__fpm::__fp_rint_mode::trunc;
#endif
  default:
    return __ycxx::__detail::__fpm::__fp_rint_mode::__half_even;
  }
}

#if _YCXX_TARGET_WASI
long double __soft_ld(op __op, long double __x, long double __y) noexcept {
  switch (__op) {
  case op::acos: return __soft<op::acos>(__x, __y);
  case op::asin: return __soft<op::asin>(__x, __y);
  case op::atan: return __soft<op::atan>(__x, __y);
  case op::cos: return __soft<op::cos>(__x, __y);
  case op::sin: return __soft<op::sin>(__x, __y);
  case op::tan: return __soft<op::tan>(__x, __y);
  case op::acosh: return __soft<op::acosh>(__x, __y);
  case op::asinh: return __soft<op::asinh>(__x, __y);
  case op::atanh: return __soft<op::atanh>(__x, __y);
  case op::cosh: return __soft<op::cosh>(__x, __y);
  case op::sinh: return __soft<op::sinh>(__x, __y);
  case op::tanh: return __soft<op::tanh>(__x, __y);
  case op::exp: return __soft<op::exp>(__x, __y);
  case op::exp2: return __soft<op::exp2>(__x, __y);
  case op::expm1: return __soft<op::expm1>(__x, __y);
  case op::log: return __soft<op::log>(__x, __y);
  case op::log10: return __soft<op::log10>(__x, __y);
  case op::log1p: return __soft<op::log1p>(__x, __y);
  case op::log2: return __soft<op::log2>(__x, __y);
  case op::erf: return __soft<op::erf>(__x, __y);
  case op::erfc: return __soft<op::erfc>(__x, __y);
  case op::lgamma: return __soft<op::lgamma>(__x, __y);
  case op::tgamma: return __soft<op::tgamma>(__x, __y);
  case op::atan2: return __soft<op::atan2>(__x, __y);
  case op::pow: return __soft<op::pow>(__x, __y);
  }
  return __x;
}

long double __soft_sqrt_ld(long double __x) noexcept {
  return __ycxx::__detail::__fpm::__fp_sqrt(__x);
}
#endif

}} // namespace __ycxx::__detail::__cm
