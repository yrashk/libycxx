// Callable-storage extensions, attached to the global module as when included.
module;

#include <ycxx/core/hidden_symbol.hpp>
#include <ycxx/functional.hpp>

export module ycxx.extensions.functional;

asm((::__ycxx::__detail::__hide_symbol("_ZGIW4ycxxW10extensionsW10functional")));

export namespace ycxx { inline namespace __y1 {
  using ::ycxx::__y1::inplace_function;
  using ::ycxx::__y1::uses_inline_storage;
  using ::ycxx::__y1::uses_inline_storage_v;
}}
