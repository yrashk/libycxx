// Opt-in byte fill for short, runtime lengths.
#pragma once

#include <ycxx/core/meta_base.hpp>

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] __ycxx { namespace __detail {

template <std::size_t _Width>
[[__gnu__::__always_inline__]] inline void
__byte_mask_store(void* __dst, char __byte, unsigned long long __mask) noexcept {
  using _Vector [[__gnu__::__vector_size__(_Width), __gnu__::__aligned__(1)]] = char;
  // Clang's builtins take an unaligned vector pointer. GCC's take a byte pointer.
  using _Dest = std::conditional_t<__cfg::__compiler_clang, _Vector, char>;
  auto* __out = static_cast<_Dest*>(__dst);
  const _Vector __bytes = _Vector{} + __byte;
  if constexpr (_Width == 16)
    __builtin_ia32_storedquqi128_mask(__out, __bytes, static_cast<unsigned short>(__mask));
  else if constexpr (_Width == 32)
    __builtin_ia32_storedquqi256_mask(__out, __bytes, static_cast<unsigned int>(__mask));
  else
    __builtin_ia32_storedquqi512_mask(__out, __bytes, __mask);
}

}} // namespace __ycxx::__detail

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] ycxx { inline namespace __y1 {

/** @brief Fills a byte range whose length is usually at most `_Limit`.
 *
 * Include `<ycxx/cstring.hpp>` or import `ycxx.extensions.cstring`.
 * Writes exactly `__count` copies of `__value` converted to
 * `unsigned char`. The destination may be unaligned. A zero count returns without accessing
 * memory and accepts a null destination.
 *
 * The fast path uses masked stores when the compilation target supports AVX-512BW.
 * Lengths above `_Limit`, compile-time known lengths, and targets without the fast path
 * use the ordinary compiler builtin.
 *
 * @tparam _Limit Length hint in [1, 128]. Defaults to 128.
 * @param __dst Start of a writable range of at least `__count` bytes.
 * @param __value Fill value, converted to `unsigned char`.
 * @param __count Number of bytes to write.
 * @return The original destination pointer.
 *
 * @code
 * #include <ycxx/cstring.hpp>
 *
 * void clear_header(void* header, std::size_t size) {
 *   ycxx::memset_up_to<32>(header, 0, size);
 * }
 * @endcode
 */
template <std::size_t _Limit = 128>
  requires (_Limit >= 1 && _Limit <= 128)
[[__gnu__::__always_inline__]] inline void*
memset_up_to(void* __dst, int __value, std::size_t __count) noexcept {
  if (__count == 0)
    return __dst;

  if constexpr (::__ycxx::__detail::__cfg::__byte_fill_avx512bw) {
    if (!__builtin_constant_p(__count) && __count <= _Limit) {
      const auto __byte = static_cast<char>(__value);
      if constexpr (::__ycxx::__detail::__cfg::__byte_fill_avx512vl && _Limit <= 32) {
        constexpr std::size_t __width = _Limit <= 16 ? 16 : 32;
        using _Mask = std::conditional_t<__width == 16, unsigned int, unsigned long long>;
        const auto __mask = (_Mask(1) << __count) - 1;
        ::__ycxx::__detail::__byte_mask_store<__width>(__dst, __byte, __mask);
      } else if constexpr (_Limit <= 64) {
        const auto __mask = ~0ULL >> (64 - __count);
        ::__ycxx::__detail::__byte_mask_store<64>(__dst, __byte, __mask);
      } else {
        // Both stores use ceil(count / 2) lanes. The second starts at floor(count / 2),
        // so odd lengths overlap by exactly one byte and the last lane ends at count.
        const auto __middle = __count / 2;
        const auto __width = __count - __middle;
        const auto __mask = ~0ULL >> (64 - __width);
        ::__ycxx::__detail::__byte_mask_store<64>(__dst, __byte, __mask);
        ::__ycxx::__detail::__byte_mask_store<64>(static_cast<unsigned char*>(__dst) + __middle, __byte, __mask);
      }
      return __dst;
    }
  }
  return __builtin_memset(__dst, __value, __count);
}

}} // namespace ycxx
