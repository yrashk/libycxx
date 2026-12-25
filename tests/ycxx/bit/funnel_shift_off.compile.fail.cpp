// EXPECT-ERROR-GCC: 'funnel_shift_left' is not a member of 'std'
// EXPECT-ERROR-CLANG: no member named 'funnel_shift_left' in namespace 'std'
// [bit.syn] (P4010R1, #83, #154): opt-in proposal declarations are absent by default and no
// __cpp_lib_funnel_shift macro is defined before adoption.
#include <bit>
#include <version>

#ifdef __cpp_lib_funnel_shift
#  error "__cpp_lib_funnel_shift must not be defined before adoption (#83)"
#endif

int f() { return static_cast<int>(std::funnel_shift_left(1u, 2u, 1)); }
