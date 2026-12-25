// FLAGS: -freflection
// XFAIL-COMPILER: clang  Clang 23 has no reflection (P2996)
// [meta.reflection.queries] (P4156R0): std::meta::is_vararg_function returns true iff r
// represents a function or function type that is a vararg function ([dcl.fct]).
#include <meta>

namespace {
void plain_fn(int);
void vararg_fn(int, ...);
void ellipsis_only_fn(...);

struct S {
  void mem_plain(int);
  void mem_vararg(int, ...);
  static void static_vararg(int, ...);
};

template <class T>
void tmpl_vararg(T, ...);
} // namespace

static_assert(!std::meta::is_vararg_function(^^plain_fn));
static_assert(std::meta::is_vararg_function(^^vararg_fn));
static_assert(std::meta::is_vararg_function(^^ellipsis_only_fn));

static_assert(!std::meta::is_vararg_function(^^S::mem_plain));
static_assert(std::meta::is_vararg_function(^^S::mem_vararg));
static_assert(std::meta::is_vararg_function(^^S::static_vararg));

static_assert(std::meta::is_vararg_function(^^tmpl_vararg<int>));
static_assert(!std::meta::is_vararg_function(^^tmpl_vararg));

static_assert(!std::meta::is_vararg_function(^^void(int)));
static_assert(std::meta::is_vararg_function(^^void(int, ...)));
static_assert(std::meta::is_vararg_function(^^void(...)));
static_assert(std::meta::is_vararg_function(^^void(int, ...) noexcept));

static_assert(!std::meta::is_vararg_function(^^int));
static_assert(!std::meta::is_vararg_function(^^S));
static_assert(!std::meta::is_vararg_function(std::meta::info{}));
