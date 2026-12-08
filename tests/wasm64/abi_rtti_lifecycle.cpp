// wasm64-wasip1 runtime test: RTTI (typeid), dynamic_cast (single/multiple/virtual/cross/null),
// static-local initialization, global ctors/dtors + atexit LIFO ordering (including registration
// during __cxa_finalize), and main(int, char**) WASI argv forwarding.
#include <ycxx/pal.h>

#include <cstdlib>
#include <cstring>
#include <print>
#include <typeinfo>

static void check(bool cond, int code) {
  if (!cond)
    ycxx_pal_exit(code);
}

struct VBase {
  int v = 10;
  virtual ~VBase() = default;
};
struct Left : virtual VBase {
  int l = 20;
};
struct Right : virtual VBase {
  int r = 30;
};
struct Diamond : Left, Right {
  int d = 40;
};
struct Unrelated {
  virtual ~Unrelated() = default;
};

struct GlobalLifecycle {
  const char* name;
  explicit GlobalLifecycle(const char* n) : name(n) { std::println("ctor:{}", name); }
  ~GlobalLifecycle() { std::println("dtor:{}", name); }
};

static GlobalLifecycle g_first("first");
static GlobalLifecycle g_second("second");

static void atexit_nested() { std::println("atexit:nested"); }
static void atexit_one() {
  std::println("atexit:one");
  std::atexit(atexit_nested);
}
static void atexit_two() { std::println("atexit:two"); }

static int& static_local_counter() {
  static int counter = [] {
    std::println("static_local:init");
    return 100;
  }();
  return counter;
}

int main(int argc, char** argv) {
  std::println("main:argc={}", argc);
  check(argc == 4, 1);
  check(std::strcmp(argv[0], "prog64") == 0, 2);
  check(std::strcmp(argv[1], "alpha") == 0, 3);
  check(std::strcmp(argv[2], "beta") == 0, 4);
  check(std::strcmp(argv[3], "gamma") == 0, 5);
  check(argv[4] == nullptr, 6);

  // Static-local initialization runs once
  check(static_local_counter() == 100, 10);
  static_local_counter() += 5;
  check(static_local_counter() == 105, 11);

  // RTTI & dynamic_cast
  Diamond obj;
  VBase* vb = &obj;
  Left* lp = &obj;
  check(typeid(*vb) == typeid(Diamond), 20);
  check(typeid(*vb) != typeid(VBase), 21);
  check(typeid(int) != typeid(long), 22);

  auto* d_from_v = dynamic_cast<Diamond*>(vb);
  check(d_from_v == &obj && d_from_v->d == 40, 23);

  auto* r_cross = dynamic_cast<Right*>(lp);
  check(r_cross == static_cast<Right*>(&obj) && r_cross->r == 30, 24);

  auto* bad_cast = dynamic_cast<Unrelated*>(vb);
  check(bad_cast == nullptr, 25);

  void* most_derived = dynamic_cast<void*>(static_cast<Right*>(&obj));
  check(most_derived == static_cast<void*>(&obj), 26);

  // Register atexit handlers (atexit_two runs before atexit_one; atexit_one registers atexit_nested
  // which must run immediately next before g_second/g_first destructors per Itanium ABI 3.3.5.3).
  check(std::atexit(atexit_one) == 0, 30);
  check(std::atexit(atexit_two) == 0, 31);
  return 0;
}
