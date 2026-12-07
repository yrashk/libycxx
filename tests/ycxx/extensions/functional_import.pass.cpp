// Construct, copy, and move a wrapper using only its extension module.
// MODULES: ycxx.extensions.functional
import ycxx.extensions.functional;

int main() {
  auto target = [value = 42] { return value; };
  using callback = ycxx::inplace_function<int()>;
  static_assert(ycxx::uses_inline_storage_v<callback, decltype(target)>);
  callback first = target;
  callback copy = first;
  callback moved = static_cast<callback&&>(copy);
  return copy || first() != 42 || moved() != 42;
}
