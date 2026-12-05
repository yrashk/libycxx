// libycxx hosted runtime, without a C library (DECISIONS §18): std::text_encoding::environment
// ([text.encoding.members]/13-16) through the 'environment' hosted layer's PAL primitive
// ycxx_pal_environment_encoding (or the absent-layer fallback returning unknown). Built instead
// of src/hosted/text_encoding.cpp when 'clib' is absent (no <locale> or C locale guard).
#include <cstring>
#include <text_encoding>
#include <ycxx/pal.h>

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] std { inline namespace __y1 {

namespace {

text_encoding __environment_from_name(const char* name) {
  const size_t n = std::strlen(name);
  if (n == 0 || n > text_encoding::max_name_length)
    return text_encoding();
  for (size_t i = 0; i < n; ++i) // [text.encoding.members]/1: basic characters only
    if (static_cast<unsigned char>(name[i]) < 0x20 || static_cast<unsigned char>(name[i]) > 0x7e)
      return text_encoding();
  return text_encoding(string_view(name, n));
}

} // namespace

text_encoding text_encoding::environment() {
  static const text_encoding env = [] {
    char __buf[max_name_length + 2] = {};
    if (::ycxx_pal_environment_encoding(__buf, sizeof __buf) != 0)
      return text_encoding();
    return __environment_from_name(__buf);
  }();
  return env;
}

}} // namespace std
