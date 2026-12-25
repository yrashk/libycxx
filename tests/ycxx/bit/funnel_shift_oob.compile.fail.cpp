// FLAGS: -DYCXX_PROPOSAL_P4010=1
// [bit.funnel] (P4010R1): precondition 0 <= s < numeric_limits<T>::digits fails constant evaluation.
#include <bit>
#include <cstdint>

constexpr std::uint32_t bad = std::funnel_shift_left(std::uint32_t{1}, std::uint32_t{2}, 32);
