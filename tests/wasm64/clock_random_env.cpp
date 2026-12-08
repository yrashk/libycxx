// wasm64-wasip1 runtime test: chrono clocks, random_device + large random reads, system_error /
// generic_category, text_encoding::environment, and single-threaded PAL flag.
#include <ycxx/pal.h>

#include <chrono>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <system_error>
#include <text_encoding>
#include <vector>

static void check(bool cond, int code) {
  if (!cond)
    ycxx_pal_exit(code);
}

int main() {
  // 1. Single-threaded flag
  check(ycxx_pal_single_threaded != nullptr && *ycxx_pal_single_threaded == 1, 1);

  // 2. system_clock (> 2020-01-01T00:00:00Z = 1577836800) & steady_clock monotonicity
  {
    const auto sys_now = std::chrono::system_clock::now();
    const auto sys_sec = std::chrono::duration_cast<std::chrono::seconds>(sys_now.time_since_epoch()).count();
    check(sys_sec > 1577836800LL, 2);

    const auto t1 = std::chrono::steady_clock::now();
    volatile std::uint64_t sink = 0;
    for (std::uint64_t i = 0; i < 50000; ++i)
      sink += i;
    const auto t2 = std::chrono::steady_clock::now();
    check(t2 >= t1, 3);
    check(sink > 0, 4);
  }

  // 3. std::random_device ("default" & "getrandom") + large >4096B random read
  {
    std::random_device rd_default;
    std::random_device rd_getrandom("getrandom");
    std::uint32_t first = rd_default();
    bool saw_diff = false;
    for (int i = 0; i < 8; ++i) {
      if (rd_default() != first || rd_getrandom() != first)
        saw_diff = true;
    }
    check(saw_diff, 10);

    // Invalid token rejected with WASI EINVAL (28)
    ycxx_pal_handle bad_h = 123;
    check(ycxx_pal_random_open("invalid-token", 13, &bad_h) == 28, 11);

    // Large >4096-byte direct/chunked random read
    std::vector<unsigned char> buf(8192, 0);
    check(ycxx_pal_random(buf.data(), buf.size()) == 0, 12);
    bool nonzero_lo = false;
    bool nonzero_hi = false;
    for (std::size_t i = 0; i < 4096; ++i)
      if (buf[i] != 0)
        nonzero_lo = true;
    for (std::size_t i = 4096; i < 8192; ++i)
      if (buf[i] != 0)
        nonzero_hi = true;
    check(nonzero_lo && nonzero_hi, 13);
  }

  // 4. std::error_code / std::generic_category / std::system_error / WASI errnos
  {
    const auto ec_inval = std::make_error_code(std::errc::invalid_argument);
    const auto ec_noent = std::make_error_code(std::errc::no_such_file_or_directory);
    const auto ec_nomem = std::make_error_code(std::errc::not_enough_memory);
    check(ec_inval.value() == 28 && ec_inval.message() == "Invalid argument", 20);
    check(ec_noent.value() == 44 && ec_noent.message() == "No such file or directory", 21);
    check(ec_nomem.value() == 48 && ec_nomem.message() == "Out of memory", 22);
    check(std::generic_category().message(0) == "Success", 23);

    const std::string unk_pos = std::generic_category().message(999);
    check(unk_pos == "Unknown error 999", 24);
    const std::string unk_min = std::generic_category().message(std::numeric_limits<int>::min());
    check(unk_min == "Unknown error -2147483648", 25);

    std::system_error se(ec_inval, "ctx");
    check(se.code() == ec_inval, 26);
    check(std::string(se.what()).find("Invalid argument") != std::string::npos, 27);
  }

  // 5. std::text_encoding::environment() -> UTF-8
  {
    const auto enc = std::text_encoding::environment();
    check(enc.mib() == std::text_encoding::id::UTF8, 30);
    check(std::string(enc.name()) == "UTF-8", 31);
    check(std::text_encoding::environment_is<std::text_encoding::id::UTF8>(), 32);
  }

  return 0;
}
