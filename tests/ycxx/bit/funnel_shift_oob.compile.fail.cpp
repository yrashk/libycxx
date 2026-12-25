// FLAGS: -DYCXX_PROPOSAL_P4010=1
// EXPECT-ERROR-GCC: error: call to non-'constexpr' function [^\n]*__assertion_failed
// EXPECT-ERROR-GCC: in 'constexpr' expansion of [^\n]*std::funnel_shift_left: shift count out of range
// EXPECT-ERROR-CLANG: error: constexpr variable 'bad' must be initialized by a constant expression
// EXPECT-ERROR-CLANG: note: in call to [^\n]*std::funnel_shift_left: shift count out of range
// [bit.funnel] (P4010R1): precondition 0 <= s < numeric_limits<T>::digits fails constant evaluation.
#include <bit>
#include <cstdint>

constexpr std::uint32_t bad = std::funnel_shift_left(std::uint32_t{1}, std::uint32_t{2}, 32);
