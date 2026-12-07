// The byte-fill name requires a separate import.
// MODULES: ycxx.extensions.functional
// EXPECT-ERROR: (memset_up_to.*(not|no member)|no member named.*memset_up_to)
import ycxx.extensions.functional;

using callback = ycxx::inplace_function<void()>;
static_assert(ycxx::uses_inline_storage_v<callback, void(*)()>);
auto fill = &ycxx::memset_up_to<32>;
