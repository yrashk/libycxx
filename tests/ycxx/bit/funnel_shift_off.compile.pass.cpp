// [bit.syn], [simd.syn] (P4010R1, #83, #154): opt-in proposal declarations are absent by default
// and no __cpp_lib_funnel_shift macro is defined before adoption.
#include <bit>
#include <simd>
#include <version>

#ifdef __cpp_lib_funnel_shift
#  error "__cpp_lib_funnel_shift must not be defined before adoption (#83)"
#endif

template <class T>
concept has_scalar_fshl = requires(T a, T b, int s) { std::funnel_shift_left(a, b, s); };
template <class T>
concept has_scalar_fshr = requires(T a, T b, int s) { std::funnel_shift_right(a, b, s); };
template <class V>
concept has_simd_fshl = requires(V a, V b, int s) { std::simd::funnel_shift_left(a, b, s); };
template <class V>
concept has_simd_fshr = requires(V a, V b, int s) { std::simd::funnel_shift_right(a, b, s); };

static_assert(!has_scalar_fshl<unsigned>);
static_assert(!has_scalar_fshr<unsigned>);
static_assert(!has_simd_fshl<std::simd::vec<unsigned, 4>>);
static_assert(!has_simd_fshr<std::simd::vec<unsigned, 4>>);
