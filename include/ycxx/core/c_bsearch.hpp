// libycxx core: bsearch ([alg.c.library]), declared by <cstdlib> (hosted and freestanding) and,
// through it, by <stdlib.h>; and the function types of [cstdlib.syn]'s callbacks, which <cstdlib>'s
// qsort, atexit and at_quick_exit share.
//
// The draft gives it a const-correct pair: a `void*` base returns `void*`, a `const void*` base
// `const void*`. The C library's single `void* bsearch(const void*, const void* base, ...)` cannot
// be one of them, so the pair is libycxx's own and the hosted <cstdlib> hides the C library's
// declaration (__ycxx_c_bsearch; see there). Templates, as the rest of <cstdlib>'s own functions,
// so that where the C library's declaration is visible after all (its header read before
// <cstdlib>), it wins ties instead of conflicting.
//
// Each of the pair comes twice, for a comparator of C and of C++ language linkage
// (c-compare-pred and compare-pred, [cstdlib.syn]). Language linkage is part of a function type
// ([dcl.link]/1), and a C function type converts to no C++ one. GCC and Clang make the two types
// one, and so does ycxx outside -fcompat=spec. There the C-linkage overloads would redeclare the
// C++-linkage ones, so they are constrained on __linkage_in_function_type and drop out.
#pragma once

#include <ycxx/core/cstddef.hpp>

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] __ycxx { namespace __detail {
// [cstdlib.syn]'s exposition-only c-compare-pred, compare-pred, c-atexit-handler and
// atexit-handler. Each linkage stated, so that a <cstdlib> read inside extern "C" or extern "C++"
// declares the same types.
extern "C" {
typedef int __c_compare_pred(const void*, const void*);
typedef void __c_atexit_handler();
}
extern "C++" {
typedef int __compare_pred(const void*, const void*);
typedef void __atexit_handler();
}
// Whether the compiler tells the two linkages' function types apart. A template, so that the
// constraint that reads it is dependent.
template <class = void>
inline constexpr bool __linkage_in_function_type = !__is_same(__c_compare_pred, __compare_pred);

// The C semantics; compar's exceptions propagate ([alg.c.library]/4).
template <class _Cmp>
const void* __c_bsearch(const void* key, const void* base, std::size_t __nmemb, std::size_t size,
                        _Cmp* __compar) {
  const auto* b = static_cast<const unsigned char*>(base);
  while (__nmemb != 0) {
    const std::size_t __mid = __nmemb / 2;
    const unsigned char* p = b + __mid * size;
    const int r = __compar(key, p);
    if (r == 0)
      return p;
    if (r > 0) {
      b = p + size;
      __nmemb -= __mid + 1;
    } else {
      __nmemb = __mid;
    }
  }
  return nullptr;
}
}} // namespace __ycxx::__detail

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] std { inline namespace __y1 {
template <class = void>
void* bsearch(const void* key, void* base, size_t __nmemb, size_t size,
              ::__ycxx::__detail::__compare_pred* __compar) {
  return const_cast<void*>(::__ycxx::__detail::__c_bsearch(key, base, __nmemb, size, __compar));
}
template <class = void>
const void* bsearch(const void* key, const void* base, size_t __nmemb, size_t size,
                    ::__ycxx::__detail::__compare_pred* __compar) {
  return ::__ycxx::__detail::__c_bsearch(key, base, __nmemb, size, __compar);
}
template <class _Tp = void>
  requires ::__ycxx::__detail::__linkage_in_function_type<_Tp>
void* bsearch(const void* key, void* base, size_t __nmemb, size_t size,
              ::__ycxx::__detail::__c_compare_pred* __compar) {
  return const_cast<void*>(::__ycxx::__detail::__c_bsearch(key, base, __nmemb, size, __compar));
}
template <class _Tp = void>
  requires ::__ycxx::__detail::__linkage_in_function_type<_Tp>
const void* bsearch(const void* key, const void* base, size_t __nmemb, size_t size,
                    ::__ycxx::__detail::__c_compare_pred* __compar) {
  return ::__ycxx::__detail::__c_bsearch(key, base, __nmemb, size, __compar);
}
}} // namespace std
