// Default parallel_scheduler bulk scheduling at zero and near-SIZE_MAX shapes
// ([exec.par.scheduler]/10-12, [exec.parschedrepl.psb]):
//   - For shape 0, neither bulk_chunked nor bulk_unchunked invokes the item function, completion
//     happens exactly once, and set_value runs on an execution agent of the backend's execution
//     context (not inline on a non-worker submitting thread).
//   - For shapes near numeric_limits<size_t>::max(), bulk_chunked partitions [0, shape) into a
//     bounded number of non-empty half-open ranges [b, e) with 0 <= b < e <= shape covering every
//     index exactly once without wraparound in chunk count or exclusive end, all executing on
//     backend execution agents before a single completion.
// FLAGS: -pthread
// REQUIRES: threads
#include <execution>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <limits>
#include <mutex>
#include <stop_token>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "check.hpp"
#include "watchdog.hpp"

namespace ex = std::execution;
namespace tt = std::this_thread;

namespace {

// Completes synchronously on the caller's thread while advertising sch as its completion
// scheduler and domain, so bulk_chunked / bulk_unchunked invoke the parallel scheduler backend
// directly from the submitting thread.
struct inline_par_sender {
  using sender_concept = ex::sender_tag;
  ex::parallel_scheduler sch;

  template <class Self, class... Env>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }

  struct attrs {
    ex::parallel_scheduler sch;
    template <class... Envs>
    ex::parallel_scheduler query(ex::get_completion_scheduler_t<ex::set_value_t>, const Envs&...) const noexcept {
      return sch;
    }
    template <class... Envs>
    auto query(ex::get_completion_domain_t<ex::set_value_t>, const Envs&... envs) const noexcept {
      return ex::get_completion_domain<ex::set_value_t>(sch, envs...);
    }
  };

  attrs get_env() const noexcept { return {sch}; }

  template <class Rcvr>
  struct op {
    using operation_state_concept = ex::operation_state_tag;
    Rcvr rcvr;
    void start() & noexcept { ex::set_value(std::move(rcvr)); }
  };

  template <class Rcvr>
  op<std::remove_cvref_t<Rcvr>> connect(Rcvr&& rcvr) const noexcept {
    return {std::forward<Rcvr>(rcvr)};
  }
};

struct completion_state {
  std::mutex m;
  std::condition_variable cv;
  int value_calls = 0;
  int error_calls = 0;
  int stopped_calls = 0;
  bool done = false;
  std::thread::id completion_tid{};
  std::vector<std::pair<std::size_t, std::size_t>> ranges;
  bool bad_range = false;
  bool execute_on_submitter = false;
  bool execute_after_done = false;
  bool too_many_ranges = false;
};

template <class Env = ex::env<>>
struct wait_receiver {
  using receiver_concept = ex::receiver_tag;
  completion_state* st;
  Env env{};

  void set_value() && noexcept {
    {
      std::lock_guard l(st->m);
      ++st->value_calls;
      st->completion_tid = tt::get_id();
      st->done = true;
    }
    st->cv.notify_one();
  }
  void set_error(std::exception_ptr) && noexcept {
    {
      std::lock_guard l(st->m);
      ++st->error_calls;
      st->completion_tid = tt::get_id();
      st->done = true;
    }
    st->cv.notify_one();
  }
  void set_stopped() && noexcept {
    {
      std::lock_guard l(st->m);
      ++st->stopped_calls;
      st->completion_tid = tt::get_id();
      st->done = true;
    }
    st->cv.notify_one();
  }
  const Env& get_env() const noexcept { return env; }
};

template <class Policy>
void check_zero_chunked(ex::parallel_scheduler sch, Policy pol) {
  const auto submit_tid = tt::get_id();
  completion_state st;
  std::atomic<int> exec_calls{0};
  {
    auto op = ex::connect(inline_par_sender{sch} | ex::bulk_chunked(pol, std::size_t{0}, [&](std::size_t, std::size_t) {
                            exec_calls.fetch_add(1, std::memory_order_relaxed);
                          }),
                          wait_receiver<>{&st});
    ex::start(op);
    std::unique_lock l(st.m);
    st.cv.wait(l, [&] { return st.done; });
  }
  CHECK(exec_calls.load() == 0);
  CHECK(st.value_calls == 1 && st.error_calls == 0 && st.stopped_calls == 0);
  CHECK(st.completion_tid != submit_tid);
}

template <class Policy>
void check_zero_unchunked(ex::parallel_scheduler sch, Policy pol) {
  const auto submit_tid = tt::get_id();
  completion_state st;
  std::atomic<int> exec_calls{0};
  {
    auto op = ex::connect(inline_par_sender{sch} | ex::bulk_unchunked(pol, std::size_t{0}, [&](std::size_t) {
                            exec_calls.fetch_add(1, std::memory_order_relaxed);
                          }),
                          wait_receiver<>{&st});
    ex::start(op);
    std::unique_lock l(st.m);
    st.cv.wait(l, [&] { return st.done; });
  }
  CHECK(exec_calls.load() == 0);
  CHECK(st.value_calls == 1 && st.error_calls == 0 && st.stopped_calls == 0);
  CHECK(st.completion_tid != submit_tid);
}

void check_zero_stopped(ex::parallel_scheduler sch) {
  std::inplace_stop_source src;
  src.request_stop();
  using Env = ex::env<ex::prop<std::get_stop_token_t, std::inplace_stop_token>>;
  Env env{ex::prop(std::get_stop_token, src.get_token())};

  {
    completion_state st;
    std::atomic<int> exec_calls{0};
    {
      auto op = ex::connect(inline_par_sender{sch} | ex::bulk_chunked(ex::par, std::size_t{0}, [&](std::size_t, std::size_t) {
                              exec_calls.fetch_add(1, std::memory_order_relaxed);
                            }),
                            wait_receiver<Env>{&st, env});
      ex::start(op);
      std::unique_lock l(st.m);
      st.cv.wait(l, [&] { return st.done; });
    }
    CHECK(exec_calls.load() == 0);
    CHECK(st.stopped_calls == 1 && st.value_calls == 0 && st.error_calls == 0);
  }
  {
    completion_state st;
    std::atomic<int> exec_calls{0};
    {
      auto op = ex::connect(inline_par_sender{sch} | ex::bulk_unchunked(ex::par, std::size_t{0}, [&](std::size_t) {
                              exec_calls.fetch_add(1, std::memory_order_relaxed);
                            }),
                            wait_receiver<Env>{&st, env});
      ex::start(op);
      std::unique_lock l(st.m);
      st.cv.wait(l, [&] { return st.done; });
    }
    CHECK(exec_calls.load() == 0);
    CHECK(st.stopped_calls == 1 && st.value_calls == 0 && st.error_calls == 0);
  }
}

template <class Policy>
void check_large_chunked(ex::parallel_scheduler sch, Policy pol, std::size_t n) {
  const auto submit_tid = tt::get_id();
  constexpr std::size_t max_recorded_ranges = 4096;
  completion_state st;
  {
    auto op = ex::connect(inline_par_sender{sch} | ex::bulk_chunked(pol, n, [&](std::size_t b, std::size_t e) {
                            std::lock_guard l(st.m);
                            if (st.done)
                              st.execute_after_done = true;
                            if (tt::get_id() == submit_tid)
                              st.execute_on_submitter = true;
                            if (!(b < e && e <= n))
                              st.bad_range = true;
                            if (st.ranges.size() < max_recorded_ranges)
                              st.ranges.emplace_back(b, e);
                            else
                              st.too_many_ranges = true;
                          }),
                          wait_receiver<>{&st});
    ex::start(op);
    std::unique_lock l(st.m);
    st.cv.wait(l, [&] { return st.done; });
  }
  CHECK(st.value_calls == 1 && st.error_calls == 0 && st.stopped_calls == 0);
  CHECK(st.completion_tid != submit_tid);
  CHECK(!st.execute_after_done);
  CHECK(!st.execute_on_submitter);
  CHECK(!st.bad_range);
  CHECK(!st.too_many_ranges);
  CHECK(!st.ranges.empty());

  std::sort(st.ranges.begin(), st.ranges.end());
  CHECK(st.ranges.front().first == 0);
  for (std::size_t i = 0; i + 1 < st.ranges.size(); ++i)
    CHECK(st.ranges[i].second == st.ranges[i + 1].first);
  CHECK(st.ranges.back().second == n);
}

} // namespace

int main() {
  watchdog(15);
  auto sch = ex::get_parallel_scheduler();

  // Zero-shape bulk_chunked, bulk_unchunked, and bulk.
  check_zero_chunked(sch, ex::par);
  check_zero_chunked(sch, ex::par_unseq);
  check_zero_unchunked(sch, ex::par);
  check_zero_unchunked(sch, ex::par_unseq);
  {
    const auto submit_tid = tt::get_id();
    completion_state st;
    std::atomic<int> exec_calls{0};
    {
      auto op = ex::connect(inline_par_sender{sch} | ex::bulk(ex::par, std::size_t{0}, [&](std::size_t) {
                              exec_calls.fetch_add(1, std::memory_order_relaxed);
                            }),
                            wait_receiver<>{&st});
      ex::start(op);
      std::unique_lock l(st.m);
      st.cv.wait(l, [&] { return st.done; });
    }
    CHECK(exec_calls.load() == 0);
    CHECK(st.value_calls == 1 && st.error_calls == 0 && st.stopped_calls == 0);
    CHECK(st.completion_tid != submit_tid);
  }
  check_zero_stopped(sch);

  // Zero-shape value forwarding through sync_wait.
  {
    std::atomic<int> calls{0};
    auto r1 = tt::sync_wait(ex::schedule(sch) | ex::then([] { return 42; }) |
                            ex::bulk_chunked(ex::par, std::size_t{0}, [&](std::size_t, std::size_t, int&) { ++calls; }));
    auto r2 = tt::sync_wait(ex::schedule(sch) | ex::then([] { return 43; }) |
                            ex::bulk_unchunked(ex::par, std::size_t{0}, [&](std::size_t, int&) { ++calls; }));
    CHECK(calls.load() == 0);
    CHECK(r1 && std::get<0>(*r1) == 42);
    CHECK(r2 && std::get<0>(*r2) == 43);
  }

  // Near-SIZE_MAX bulk_chunked boundaries (exact partition without iterating over indices).
  constexpr std::size_t max_n = std::numeric_limits<std::size_t>::max();
  const std::size_t parts = 4 * std::max<std::size_t>(1, std::thread::hardware_concurrency());
  const std::size_t exact_mult = max_n - (max_n % parts);

  check_large_chunked(sch, ex::par, max_n);
  check_large_chunked(sch, ex::par_unseq, max_n);
  check_large_chunked(sch, ex::par, max_n - 1);
  check_large_chunked(sch, ex::par, max_n - 2);
  check_large_chunked(sch, ex::par, max_n - 15);
  check_large_chunked(sch, ex::par, max_n - 16);
  check_large_chunked(sch, ex::par, max_n - 64);
  check_large_chunked(sch, ex::par, exact_mult);
  check_large_chunked(sch, ex::par, exact_mult - 1);
  if (exact_mult < max_n)
    check_large_chunked(sch, ex::par, exact_mult + 1);

  // Near-SIZE_MAX value forwarding through sync_wait.
  {
    std::mutex m;
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    auto r = tt::sync_wait(ex::schedule(sch) | ex::then([] { return 99; }) |
                           ex::bulk_chunked(ex::par, max_n, [&](std::size_t b, std::size_t e, int& v) {
                             CHECK(v == 99);
                             CHECK(b < e && e <= max_n);
                             std::lock_guard l(m);
                             ranges.emplace_back(b, e);
                           }));
    CHECK(r && std::get<0>(*r) == 99);
    CHECK(!ranges.empty());
    std::sort(ranges.begin(), ranges.end());
    CHECK(ranges.front().first == 0);
    for (std::size_t i = 0; i + 1 < ranges.size(); ++i)
      CHECK(ranges[i].second == ranges[i + 1].first);
    CHECK(ranges.back().second == max_n);
  }

  // Near-SIZE_MAX with a pre-stopped token: completes once with set_stopped.
  {
    std::inplace_stop_source src;
    src.request_stop();
    using Env = ex::env<ex::prop<std::get_stop_token_t, std::inplace_stop_token>>;
    Env env{ex::prop(std::get_stop_token, src.get_token())};
    completion_state st;
    std::atomic<int> exec_calls{0};
    {
      auto op = ex::connect(inline_par_sender{sch} | ex::bulk_chunked(ex::par, max_n, [&](std::size_t, std::size_t) {
                              exec_calls.fetch_add(1, std::memory_order_relaxed);
                            }),
                            wait_receiver<Env>{&st, env});
      ex::start(op);
      std::unique_lock l(st.m);
      st.cv.wait(l, [&] { return st.done; });
    }
    CHECK(exec_calls.load() == 0);
    CHECK(st.stopped_calls == 1 && st.value_calls == 0 && st.error_calls == 0);
  }

  return 0;
}
