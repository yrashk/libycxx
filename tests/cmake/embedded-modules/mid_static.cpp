import std;

[[gnu::visibility("hidden")]] int mid_static_value() {
  std::vector<int> v{10, 20, 12};
  int sum = 0;
  for (int x : v)
    sum += x;
  return sum;
}
