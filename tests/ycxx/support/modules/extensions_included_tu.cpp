#include <ycxx/cstring.hpp>
#include <ycxx/functional.hpp>

ycxx::inplace_function<int()> make_callback(int value) {
  return [value] { return value; };
}

decltype(&ycxx::memset_up_to<32>) get_fill() {
  return &ycxx::memset_up_to<32>;
}
