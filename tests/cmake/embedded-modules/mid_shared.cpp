import std;

extern "C" __attribute__((visibility("default"))) int mid_shared_value() {
  std::vector<int> v{1, 2, 3, 4};
  return static_cast<int>(v.size());
}
