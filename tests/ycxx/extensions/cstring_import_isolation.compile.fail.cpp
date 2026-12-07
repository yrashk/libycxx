// The callable-storage names require a separate import.
// MODULES: ycxx.extensions.cstring
// EXPECT-ERROR: (inplace_function.*does not name|no (member|template) named.*inplace_function)
import ycxx.extensions.cstring;

static_assert(noexcept(ycxx::memset_up_to(nullptr, 0, 0)));
using callback = ycxx::inplace_function<void()>;
