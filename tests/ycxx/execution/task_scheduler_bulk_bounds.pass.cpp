// task_scheduler bulk_chunked / bulk_unchunked at zero and near-SIZE_MAX shapes
// ([exec.task.scheduler]/11-12):
//   - Shape 0 invokes no iterations and completes once with the child's value.
//   - Near-SIZE_MAX shapes in bulk_chunked partition [0, shape) into a bounded number of
//     non-empty half-open ranges [b, e) with 0 <= b < e <= shape covering every index exactly
//     once without wraparound in chunk size, chunk count, or exclusive end.
// FLAGS: -pthread
// REQUIRES: threads
#include <execution>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>
#include "check.hpp"
#include "watchdog.hpp"

namespace ex = std::execution;
namespace tt = std::this_thread;

namespace {

template <class Policy>
void check_chunked_bounds(ex::task_scheduler ts, std::thread::id expected_tid, Policy pol, std::size_t n) {
  constexpr std::size_t max_recorded = 4096;
  std::vector<std::pair<std::size_t, std::size_t>> ranges;
  bool bad = false;
  bool elsewhere = false;
  auto r = tt::sync_wait(ex::schedule(ts) | ex::then([] { return 17; }) |
                         ex::bulk_chunked(pol, n, [&](std::size_t b, std::size_t e, int& v) {
                           if (v != 17 || !(b < e && e <= n))
                             bad = true;
                           if (tt::get_id() != expected_tid)
                             elsewhere = true;
                           if (ranges.size() < max_recorded)
                             ranges.emplace_back(b, e);
                           else
                             bad = true;
                         }));
  CHECK(r && std::get<0>(*r) == 17);
  CHECK(!bad && !elsewhere);
  CHECK(!ranges.empty());
  std::sort(ranges.begin(), ranges.end());
  CHECK(ranges.front().first == 0);
  for (std::size_t i = 0; i + 1 < ranges.size(); ++i)
    CHECK(ranges[i].second == ranges[i + 1].first);
  CHECK(ranges.back().second == n);
}

} // namespace

int main() {
  watchdog(15);
  ex::run_loop loop;
  std::thread t([&] { loop.run(); });
  const auto loop_id = t.get_id();
  ex::task_scheduler ts(loop.get_scheduler());

  // Zero-shape bulk_chunked, bulk_unchunked, and bulk.
  {
    int calls = 0;
    auto r1 = tt::sync_wait(ex::schedule(ts) | ex::then([] { return 11; }) |
                            ex::bulk_chunked(ex::par, std::size_t{0}, [&](std::size_t, std::size_t, int&) { ++calls; }));
    auto r2 = tt::sync_wait(ex::schedule(ts) | ex::then([] { return 12; }) |
                            ex::bulk_unchunked(ex::par, std::size_t{0}, [&](std::size_t, int&) { ++calls; }));
    auto r3 = tt::sync_wait(ex::schedule(ts) | ex::then([] { return 13; }) |
                            ex::bulk(ex::par, std::size_t{0}, [&](std::size_t, int&) { ++calls; }));
    CHECK(calls == 0);
    CHECK(r1 && std::get<0>(*r1) == 11);
    CHECK(r2 && std::get<0>(*r2) == 12);
    CHECK(r3 && std::get<0>(*r3) == 13);
  }

  // Small and near-SIZE_MAX bulk_chunked boundaries (exact partition without iterating).
  constexpr std::size_t max_n = std::numeric_limits<std::size_t>::max();
  check_chunked_bounds(ts, loop_id, ex::par, 1);
  check_chunked_bounds(ts, loop_id, ex::par, 63);
  check_chunked_bounds(ts, loop_id, ex::par, 64);
  check_chunked_bounds(ts, loop_id, ex::par, 65);
  check_chunked_bounds(ts, loop_id, ex::par, max_n);
  check_chunked_bounds(ts, loop_id, ex::par_unseq, max_n);
  check_chunked_bounds(ts, loop_id, ex::par, max_n - 1);
  check_chunked_bounds(ts, loop_id, ex::par, max_n - 62);
  check_chunked_bounds(ts, loop_id, ex::par, max_n - 63);
  check_chunked_bounds(ts, loop_id, ex::par, max_n - 64);
  check_chunked_bounds(ts, loop_id, ex::par, max_n - 65);

  loop.finish();
  t.join();
  return 0;
}
