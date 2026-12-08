// Same-process comparison for the libycxx extension. Run with tools/ycxx-cxx.
#include "../bench.hpp"
#include <ycxx/cstring.hpp>

struct fill_operation {
  unsigned short offset;
  unsigned short length;
  unsigned char value;
};

constexpr std::size_t buffer_size = 65536;
constexpr std::size_t input_size = 32768;
constexpr std::size_t batch_size = 2048;

template <std::size_t Limit, bool ConstantValue, bool Bounded>
void run(const char* label, const fill_operation* input) {
  alignas(64) unsigned char buffer[buffer_size] = {};
  std::size_t start = 0;
  bench::run(label, batch_size, [&] {
    for (std::size_t i = 0; i < batch_size; ++i) {
      const auto& operation = input[(start + i) % input_size];
      auto* dst = buffer + operation.offset;
      const int value = ConstantValue ? 0x5a : operation.value;
      if constexpr (Bounded)
        ycxx::memset_up_to<Limit>(dst, value, operation.length);
      else
        std::memset(dst, value, operation.length);
      bench::sink(dst);
    }
    start = (start + 1907) % input_size;
  });
}

template <std::size_t Limit, bool ConstantValue = true>
void compare(const char* label, std::size_t maximum = Limit, std::size_t typical = 0) {
  static fill_operation input[input_size];
  bench::rng random;
  for (auto& operation : input) {
    operation.offset = static_cast<unsigned short>(random() % (buffer_size - maximum + 1));
    const auto length = 1 + random() % maximum;
    operation.length = static_cast<unsigned short>(typical && random() % 10 < 9 ? typical : length);
    operation.value = static_cast<unsigned char>(random());
  }

  char name[80];
  std::snprintf(name, sizeof name, "%s std::memset", label);
  run<Limit, ConstantValue, false>(name, input);
  std::snprintf(name, sizeof name, "%s ycxx::memset_up_to", label);
  run<Limit, ConstantValue, true>(name, input);
}

int main(int argc, char** argv) {
  bench::init(argc, argv);
  compare<16>("1-16");
  compare<17>("1-17");
  compare<32>("1-32");
  compare<33>("1-33");
  compare<64>("1-64");
  compare<65>("1-65");
  compare<64>("1-65, 64-byte hint", 65);
  compare<128>("1-128");
  compare<128, false>("1-128 runtime byte");
  compare<64, false>("64-heavy runtime byte", 64, 64);
  compare<128>("1-1024", 1024);
}
