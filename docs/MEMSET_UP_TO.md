# Bounded byte fill

Use `ycxx::memset_up_to` when a fill's length is decided at runtime and usually falls within
a small bound. Include `<ycxx/cstring.hpp>` in hosted or freestanding builds, or write
`import ycxx.extensions.cstring;` in a project using libycxx's named modules.
[API reference](https://libycxx.org/api/headers/ycxx/cstring.hpp.html) · [Module setup](USAGE.md#libycxx-extensions)

```cpp
#include <ycxx/cstring.hpp>

// The caller supplies storage for size bytes. Most headers in this workload fit in 32 bytes.
void clear_header(void* header, std::size_t size) {
  ycxx::memset_up_to<32>(header, 0, size);
}
```

## Contract

`Limit` is a compile-time hint in the range 1–128 and defaults to 128. A call writes exactly
`count` copies of the fill value converted to `unsigned char` and returns the original
destination pointer. The function is `noexcept`.

For a positive count, pass a writable range of at least `count` bytes. The range may start at
any alignment. A zero count returns the destination without accessing memory and accepts
`nullptr`. Counts above the hint still write the full requested range.

## Choosing a hint

Use the smallest hint that covers the common case in your workload. On a target with
AVX-512BW, a hint of 64 or less uses one masked store for in-range runtime counts. A larger
hint uses two stores that share one mask. On a target with AVX-512VL, hints up to 16 and 32 use
128-bit and 256-bit stores respectively.

The fast path depends on the instruction set enabled at compile time. When using the named
module, build its interface with the same ISA flags as your code. Build for AVX-512BW only
when the deployment target supports it. The ordinary compiler
builtin handles targets without the fast path, lengths the compiler already knows, and
counts above the hint.

The benchmark measured a 1.89× GCC speedup and a 2.17× Clang speedup for uniform random
1–128-byte fills with a constant byte on an AMD EPYC 9V45 using `-O2 -march=native`.
For lengths 1–65, a hint of 64 performed better than a hint of 65 on that CPU. Use the
benchmark to check the trade-off with your own length distribution and target.
[Measurements and reproduction](../bench/RESULTS.md#bounded-byte-fill)
