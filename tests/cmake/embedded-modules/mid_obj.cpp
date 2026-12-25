import std;

[[gnu::visibility("hidden")]] int mid_obj_value() {
  std::string s = "embedded-modules";
  return static_cast<int>(s.size());
}
