// Itanium C++ ABI (Level I, 1.3 & 1.6.4): forced unwinding (_UA_FORCE_UNWIND, driven by
// glibc NPTL's pthread_exit and pthread_cancel) runs frame cleanups and catch(...) blocks
// (which must rethrow) without matching typed catch handlers or calling std::terminate.
// by design: glibc NPTL unwinds C++ frames via _Unwind_ForcedUnwind on pthread_exit and
// pthread_cancel; Darwin libSystem does not unwind C++ frames on thread exit/cancellation.
// FLAGS: -pthread
// REQUIRES: linux
// REQUIRES: exceptions
// REQUIRES: threads
#include <atomic>
#include <cstdint>
#include <initializer_list>
#include <pthread.h>
#include <sched.h>
#include <thread>
#include "check.hpp"

namespace {

int trace[16];
int trace_n = 0;

void record(int id) {
  CHECK(trace_n < 16);
  trace[trace_n++] = id;
}

void reset_trace() { trace_n = 0; }

struct Guard {
  int id;
  explicit Guard(int i) : id(i) {}
  ~Guard() { record(id); }
};

void do_exit(void* val) { pthread_exit(val); }
void (*volatile invoke_exit)(void*) = &do_exit;

// 1. Plain cleanup frame (and nested cleanup frames).
int via_plain(void* val) {
  Guard d(3);
  invoke_exit(val);
  return 0;
}

int via_nested(void* val) {
  Guard a(1);
  {
    Guard b(2);
    via_plain(val);
  }
  return 0;
}

// 2. Partly constructed aggregate ([dcl.init.aggr]/7: left-to-right evaluation).
int make_second(void* val) {
  invoke_exit(val);
  return 2;
}

int via_aggregate(void* val) {
  struct Pair {
    Guard a;
    Guard b;
  };
  Pair p{Guard(1), Guard(make_second(val))};
  return p.a.id + p.b.id;
}

// 3. Typed catch handler must be skipped; cleanups inside and outside the try still run.
int via_typed_catch(void* val) {
  Guard outer(1);
  try {
    Guard inner(2);
    invoke_exit(val);
  } catch (int) {
    record(99);
  } catch (const char*) {
    record(98);
  }
  return 0;
}

// 4. catch(...) after a typed catch runs during forced unwind and rethrows; outer cleanups run.
int via_catch_all(void* val) {
  Guard outer(1);
  try {
    Guard inner(2);
    invoke_exit(val);
  } catch (int) {
    record(99);
  } catch (...) {
    record(7);
    throw;
  }
  return 0;
}

// 5. Nested try blocks: inner typed catch skipped, outer catch(...) runs and rethrows.
int via_nested_catch_all(void* val) {
  Guard outer(1);
  try {
    Guard mid(2);
    try {
      Guard inner(3);
      invoke_exit(val);
    } catch (int) {
      record(99);
    }
  } catch (...) {
    record(7);
    throw;
  }
  return 0;
}

// 6. Cross-thread pthread_cancel through cleanup and catch(...) frames.
struct CancelSync {
  std::atomic<bool> ready{false};
  std::atomic<bool> canceled{false};
};

void wait_for_cancel(CancelSync* sync) {
  Guard inner(2);
  sync->ready.store(true, std::memory_order_release);
  while (!sync->canceled.load(std::memory_order_acquire)) sched_yield();
  pthread_testcancel();
}

void* cancel_worker(void* arg) {
  auto* sync = static_cast<CancelSync*>(arg);
  Guard outer(1);
  try {
    wait_for_cancel(sync);
  } catch (int) {
    record(99);
  } catch (...) {
    record(7);
    throw;
  }
  return reinterpret_cast<void*>(static_cast<std::uintptr_t>(1));
}

template <int (*Fn)(void*)>
void* run_case(void* val) {
  Fn(val);
  return reinterpret_cast<void*>(static_cast<std::uintptr_t>(1));
}

void check_trace(std::initializer_list<int> expected) {
  CHECK(trace_n == static_cast<int>(expected.size()));
  int i = 0;
  for (int v : expected) CHECK(trace[i++] == v);
}

}  // namespace

int main() {
  void* const exit_tag = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1234));

  // Plain cleanup frame returning nullptr.
  {
    reset_trace();
    pthread_t t;
    void* res = exit_tag;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_plain>, nullptr) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == nullptr);
    check_trace({3});
  }

  // Nested cleanup frames returning a non-null exit value.
  {
    reset_trace();
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_nested>, exit_tag) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == exit_tag);
    check_trace({3, 2, 1});
  }

  // Partly constructed aggregate.
  {
    reset_trace();
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_aggregate>, exit_tag) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == exit_tag);
    check_trace({1});
  }

  // Typed catch skipped; cleanups still run.
  {
    reset_trace();
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_typed_catch>, exit_tag) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == exit_tag);
    check_trace({2, 1});
  }

  // catch(...) runs after typed catch is skipped and rethrows to outer cleanup.
  {
    reset_trace();
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_catch_all>, exit_tag) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == exit_tag);
    check_trace({2, 7, 1});
  }

  // Nested try with inner typed catch and outer catch(...).
  {
    reset_trace();
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &run_case<&via_nested_catch_all>, exit_tag) == 0);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == exit_tag);
    check_trace({3, 2, 7, 1});
  }

  // pthread_exit inside std::thread unwinds cleanups without terminating.
  {
    reset_trace();
    std::thread th([exit_tag] {
      Guard g(4);
      via_plain(exit_tag);
    });
    th.join();
    check_trace({3, 4});
  }

  // Cross-thread pthread_cancel unwinds cleanups and catch(...) without matching typed catch.
  {
    reset_trace();
    CancelSync sync;
    pthread_t t;
    void* res = nullptr;
    CHECK(pthread_create(&t, nullptr, &cancel_worker, &sync) == 0);
    while (!sync.ready.load(std::memory_order_acquire)) sched_yield();
    CHECK(pthread_cancel(t) == 0);
    sync.canceled.store(true, std::memory_order_release);
    CHECK(pthread_join(t, &res) == 0);
    CHECK(res == PTHREAD_CANCELED);
    check_trace({2, 7, 1});
  }

  return 0;
}
