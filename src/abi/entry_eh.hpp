// libycxx ABI runtime: the personality routine's entry point, which needs <unwind.h>
// (DECISIONS §20.6). Separate from entry.hpp so non-unwinding sources and exception-disabled
// builds never include <unwind.h>.
#pragma once

#include <unwind.h>

#include <cstdint>
#include <ycxx/config.hpp>

extern "C" {

// The personality routine (personality.cpp; [ABI-EH] 2.5.2).
[[__gnu__::__visibility__(_YCXX_VISIBILITY)]] _Unwind_Reason_Code
__ycxx_abi_personality(int __version, _Unwind_Action __actions, std::uint64_t __cls, _Unwind_Exception* __ue,
                       _Unwind_Context* __ctx);

} // extern "C"
