// [span.syn], [span.cons] (P4144R1): span has no initializer_list constructor and does not
// define __cpp_lib_span_initializer_list; {ptr, count} selects span(It, size_type) even when
// both arguments convert to element_type (e.g. span<const bool>, span<void* const>).
#include <span>
#include <cstddef>
#include <utility>
#include <version>

#ifdef __cpp_lib_span_initializer_list
#  error "__cpp_lib_span_initializer_list must not be defined (P4144R1)"
#endif

// P4144R1 §2.1 (LWG 4520): span<const bool>{ptr, count} selects (It, size_type), not initializer_list.
constexpr bool check_const_bool_ptr_count() {
  bool data[4] = {true, false, true, false};
  bool* ptr = data;
  std::size_t n = 4;
  std::span<const bool> s{ptr, n};
  return s.size() == 4 && s.data() == data && s[0] == true && s[1] == false;
}
static_assert(check_const_bool_ptr_count());

// P4144R1 §2.2 / §8.5: span<void* const>{a, 0} selects (It, size_type) with size 0, not 2.
constexpr bool check_void_ptr_zero() {
  void* a[10]{};
  return std::span<void* const>{a, 0}.size() == 0;
}
static_assert(check_void_ptr_zero());

// P4144R1 §8.5: {1, 2} unambiguously selects pair<int, int> over span<const int>.
namespace {
constexpr int pick(std::pair<int, int>) { return 1; }
constexpr int pick(std::span<const int>) { return 2; }
constexpr int take_two(std::span<const int, 2> s) { return s[0] + s[1]; }
} // namespace

static_assert(pick({1, 2}) == 1);
static_assert(take_two({{1, 2}}) == 3);

// Direct-list-initialization with multiple element values is ill-formed without initializer_list ctor.
template <class S>
concept direct_list_three = requires { S{1, 2, 3}; };

static_assert(!direct_list_three<std::span<const int>>);
static_assert(!direct_list_three<std::span<const int, 3>>);
