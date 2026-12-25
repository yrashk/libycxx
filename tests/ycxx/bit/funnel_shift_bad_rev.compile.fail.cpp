// FLAGS: -DYCXX_PROPOSAL_P4010=0
// EXPECT-ERROR-GCC: error: #error "libycxx implements P4010R1
// EXPECT-ERROR-CLANG: error: "libycxx implements P4010R1
// (#83, #154): requesting a proposal revision other than the implemented one (P4010R1) is an error.
#include <bit>
