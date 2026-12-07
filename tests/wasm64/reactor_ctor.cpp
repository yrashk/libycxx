#include <vector>

namespace {
int g_init = 0;
struct Init {
  Init() { g_init = 55; }
};
Init s_init;
}  // namespace

extern "C" __attribute__((export_name("get_val"))) int get_val() {
  std::vector<int> v = {1, 2, 3};
  return g_init + static_cast<int>(v.size());
}
