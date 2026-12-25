// [vector.modifiers]: inserting or appending a range at the end of a full single-element vector
// must reallocate rather than emit a false-positive -Warray-bounds on the dead in-place copy path
// under GCC 16 -O3 -DNDEBUG (#51).
// FLAGS: -O3 -DNDEBUG -Werror=array-bounds
#include <vector>
#include "check.hpp"

[[__gnu__::__noinline__]] std::vector<unsigned> insert_at_end(unsigned head,
                                                              const std::vector<unsigned>& tail) {
  std::vector<unsigned> out{head};
  out.insert(out.end(), tail.begin(), tail.end());
  return out;
}

[[__gnu__::__noinline__]] std::vector<unsigned> append_after_one(unsigned head,
                                                                 const std::vector<unsigned>& tail) {
  std::vector<unsigned> out{head};
  out.append_range(tail);
  return out;
}

int main() {
  std::vector<unsigned> empty;
  std::vector<unsigned> many{2u, 3u, 4u};

  auto a = insert_at_end(1u, empty);
  CHECK(a.size() == 1 && a[0] == 1u);

  auto b = insert_at_end(1u, many);
  CHECK(b.size() == 4 && b[0] == 1u && b[1] == 2u && b[2] == 3u && b[3] == 4u);

  auto c = append_after_one(5u, empty);
  CHECK(c.size() == 1 && c[0] == 5u);

  auto d = append_after_one(5u, many);
  CHECK(d.size() == 4 && d[0] == 5u && d[1] == 2u && d[2] == 3u && d[3] == 4u);
  return 0;
}
