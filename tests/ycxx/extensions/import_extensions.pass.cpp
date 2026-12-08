// Exercise the extension-only import and combine it with the headers across translation units.
// MODULES: ycxx.extensions
// FILES: ../support/modules/extensions_included_tu.cpp
import ycxx.extensions;

using callback = ycxx::inplace_function<int()>;
using fill = decltype(&ycxx::memset_up_to<32>);

callback make_callback(int);
fill get_fill();

int main() {
  auto fn = make_callback(42);
  static_assert(ycxx::uses_inline_storage<callback, int(*)()>::value);
  static_assert(ycxx::uses_inline_storage_v<callback, int(*)()>);
  if (get_fill() != &ycxx::memset_up_to<32>)
    return 1;

  unsigned char bytes[32]{};
  volatile unsigned length = 2;
  if (ycxx::memset_up_to<32>(bytes, fn(), length % sizeof bytes) != bytes)
    return 2;
  return bytes[0] != 42 || bytes[1] != 42 || bytes[2] != 0;
}
