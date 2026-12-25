import std;

extern "C" int mid_shared_value();

int main() {
  std::vector<int> v{mid_shared_value()};
  return v.front() == 4 ? 0 : 1;
}
