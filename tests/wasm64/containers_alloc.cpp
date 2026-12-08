// wasm64-wasip1 runtime test: containers, strings, aligned new/delete, pmr, and coalescing
// allocator memory reuse with bounded linear-memory growth.
#include <ycxx/pal.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <map>
#include <memory_resource>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

static_assert(sizeof(void*) == 8, "wasm64 pointers must be 64-bit");
static_assert(sizeof(std::size_t) == 8, "wasm64 size_t must be 64-bit");
static_assert(sizeof(long) == 8, "wasm64 long must be 64-bit");

static void fail(int code) { ycxx_pal_exit(code); }

static void check(bool cond, int code) {
  if (!cond)
    fail(code);
}

int main() {
  // 1. Standard containers and std::string
  {
    std::vector<int> v;
    for (int i = 0; i < 256; ++i)
      v.push_back(i * 3);
    check(v.size() == 256 && v[0] == 0 && v[255] == 765, 1);

    std::deque<int> d;
    for (int i = 0; i < 128; ++i) {
      d.push_front(i);
      d.push_back(i + 1000);
    }
    check(d.size() == 256 && d.front() == 127 && d.back() == 1127, 2);

    std::map<std::string, int> m;
    for (int i = 0; i < 64; ++i)
      m.emplace("key_" + std::to_string(i), i * i);
    check(m.size() == 64 && m["key_7"] == 49 && m["key_63"] == 3969, 3);

    std::unordered_map<int, std::string> um;
    for (int i = 0; i < 128; ++i)
      um.emplace(i, "val_" + std::to_string(i));
    check(um.size() == 128 && um[42] == "val_42" && um[127] == "val_127", 4);

    std::pmr::monotonic_buffer_resource mbr;
    std::pmr::vector<int> pv(&mbr);
    for (int i = 0; i < 100; ++i)
      pv.push_back(i);
    check(pv.size() == 100 && pv[99] == 99, 5);

    std::pmr::unsynchronized_pool_resource upr;
    std::pmr::string ps(&upr);
    ps = "pmr-wasm64-string-exceeding-sso-buffer-capacity";
    check(ps.size() == 47 && ps.substr(0, 10) == "pmr-wasm64", 6);
  }

  // 2. PAL allocation edge cases: zero size, invalid align, overflow guards
  {
    void* z1 = ycxx_pal_allocate(0, 16);
    void* z2 = ycxx_pal_allocate(0, 16);
    check(z1 != nullptr && z2 != nullptr && z1 != z2, 10);
    check((reinterpret_cast<std::uintptr_t>(z1) & 15u) == 0, 11);
    check((reinterpret_cast<std::uintptr_t>(z2) & 15u) == 0, 12);
    ycxx_pal_deallocate(z1, 0, 16);
    ycxx_pal_deallocate(z2, 0, 16);

    check(ycxx_pal_allocate(32, 0) == nullptr, 13);
    check(ycxx_pal_allocate(32, 3) == nullptr, 14);
    check(ycxx_pal_allocate(32, 24) == nullptr, 15);
    check(ycxx_pal_allocate(std::numeric_limits<std::size_t>::max(), 16) == nullptr, 16);
    check(ycxx_pal_allocate(std::numeric_limits<std::size_t>::max() - 8, 64) == nullptr, 17);
  }

  // 3. Aligned operator new / delete (16B .. 65536B)
  {
    constexpr std::size_t aligns[] = {16, 32, 64, 128, 256, 512, 1024, 4096, 16384, 65536};
    void* ptrs[10] = {};
    for (std::size_t i = 0; i < 10; ++i) {
      std::size_t a = aligns[i];
      std::size_t sz = (i + 1) * 37;
      ptrs[i] = ::operator new(sz, std::align_val_t{a}, std::nothrow);
      check(ptrs[i] != nullptr, 20 + static_cast<int>(i));
      check((reinterpret_cast<std::uintptr_t>(ptrs[i]) & (a - 1)) == 0, 30 + static_cast<int>(i));
      auto* bytes = static_cast<unsigned char*>(ptrs[i]);
      for (std::size_t j = 0; j < sz; ++j)
        bytes[j] = static_cast<unsigned char>((i * 19 + j) & 0xffu);
    }
    for (std::size_t i = 0; i < 10; ++i) {
      std::size_t a = aligns[i];
      std::size_t sz = (i + 1) * 37;
      auto* bytes = static_cast<unsigned char*>(ptrs[i]);
      for (std::size_t j = 0; j < sz; ++j)
        check(bytes[j] == static_cast<unsigned char>((i * 19 + j) & 0xffu), 40 + static_cast<int>(i));
      ::operator delete(ptrs[i], sz, std::align_val_t{a});
    }
  }

  // 4. Allocator reuse & coalescing stress test: linear memory pages stay strictly bounded
  {
    // Warm up heap to cover working set (~192 KiB).
    void* warm = ycxx_pal_allocate(196608, 65536);
    check(warm != nullptr, 50);
    ycxx_pal_deallocate(warm, 196608, 65536);

    const std::size_t pages_before = __builtin_wasm_memory_size(0);

    for (int round = 0; round < 400; ++round) {
      void* a = ycxx_pal_allocate(16384, 64);
      void* b = ycxx_pal_allocate(32768, 4096);
      void* c = ycxx_pal_allocate(4096, 65536);
      void* d = ycxx_pal_allocate(24576, 16);
      check(a != nullptr && b != nullptr && c != nullptr && d != nullptr, 51);
      check((reinterpret_cast<std::uintptr_t>(b) & 4095u) == 0, 52);
      check((reinterpret_cast<std::uintptr_t>(c) & 65535u) == 0, 53);

      // Free in varied orders to exercise both prev- and next-block coalescing.
      if ((round & 1) == 0) {
        ycxx_pal_deallocate(b, 32768, 4096);
        ycxx_pal_deallocate(a, 16384, 64);
        ycxx_pal_deallocate(d, 24576, 16);
        ycxx_pal_deallocate(c, 4096, 65536);
      } else {
        ycxx_pal_deallocate(c, 4096, 65536);
        ycxx_pal_deallocate(d, 24576, 16);
        ycxx_pal_deallocate(a, 16384, 64);
        ycxx_pal_deallocate(b, 32768, 4096);
      }

      // A single large allocation proves the freed fragments coalesced back together.
      void* big = ycxx_pal_allocate(131072, 64);
      check(big != nullptr, 54);
      ycxx_pal_deallocate(big, 131072, 64);
    }

    const std::size_t pages_after = __builtin_wasm_memory_size(0);
    // 400 rounds * ~200 KiB = ~80 MiB (>1200 pages) if unfreed; coalesced reuse grows <= 4 pages.
    check(pages_after <= pages_before + 4, 55);
  }

  return 0;
}
