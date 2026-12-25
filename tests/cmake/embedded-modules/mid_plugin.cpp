import std;

extern "C" __attribute__((visibility("default"))) int mid_plugin_value() {
  std::string s = "plugin";
  return static_cast<int>(s.size());
}
