// libycxx hosted runtime: the default backend of execution::parallel_scheduler
// ([exec.par.scheduler], [exec.parschedrepl]): a pool of threads (as many as
// hardware_concurrency, at least 1) taking work items from one FIFO queue.
//
// A work item uses the proxy's preallocated backend storage when it fits (span<byte>; the
// library's proxies give 128 bytes), with a heap fallback otherwise. A worker re-queues a bulk
// item after claiming a chunk index so idle workers can join in. The last chunk to finish
// completes the proxy. Each chunk first checks the proxy's stop token and a stop request turns
// the completion into set_stopped.
module;
#include <ycxx/core/hidden_symbol.hpp>

export module ycxx.hosted.parallel_scheduler;
import std;

asm((::__ycxx::__detail::__hide_symbol("_ZGIW4ycxxW6hostedW18parallel_scheduler")));

extern "C++" {

namespace [[__gnu__::__visibility__("hidden")]] __ycxx { namespace __abi {
std::exception_ptr __parallel_scheduler_bad_alloc() noexcept;
}}

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] __ycxx { namespace __detail { namespace __exec {
namespace {
namespace psr = std::execution::parallel_scheduler_replacement;

struct pool_item {
  pool_item* next = nullptr;
  void (*run)(pool_item*) noexcept = nullptr;
};

bool stop_requested(const psr::receiver_proxy& r) noexcept {
  auto __tok = r.try_query<std::inplace_stop_token>(std::get_stop_token);
  return __tok && __tok->stop_requested();
}

// Prepare the disabled-mode error before any submission can fail to allocate.
std::exception_ptr placement_error() noexcept {
  if constexpr (!__cfg::exceptions)
    return ::__ycxx::__abi::__parallel_scheduler_bad_alloc();
  return {};
}

// Use the supplied storage when it fits. On failed heap allocation the callback may end the
// lifetimes of the receiver and its storage, so return without touching either again.
template <class _Tp>
_Tp* place(std::span<std::byte> s, bool& __heap, psr::receiver_proxy& r,
           const std::exception_ptr& __error) noexcept {
  void* p = s.data();
  std::size_t space = s.size();
  if (s.data() && std::align(alignof(_Tp), sizeof(_Tp), p, space)) {
    __heap = false;
    return static_cast<_Tp*>(p);
  }
  __heap = true;
  const auto __align = std::align_val_t(alignof(_Tp));
  if constexpr (__cfg::exceptions) {
    try {
      return static_cast<_Tp*>(::operator new(sizeof(_Tp), __align));
    } catch (...) {
      r.set_error(std::current_exception());
      return nullptr;
    }
  } else {
    auto* __item = static_cast<_Tp*>(::operator new(sizeof(_Tp), __align, std::nothrow));
    if (!__item)
      r.set_error(__error);
    return __item;
  }
}
template <class _Tp>
void unplace(_Tp* t, bool __heap) noexcept {
  t->~_Tp();
  if (__heap)
    ::operator delete(static_cast<void*>(t), std::align_val_t(alignof(_Tp)));
}

class thread_pool_backend final : public psr::parallel_scheduler_backend {
  const std::exception_ptr __placement_error_ = placement_error();
  std::mutex __m_;
  std::condition_variable __cv_;
  pool_item* __head_ = nullptr;
  pool_item* __tail_ = nullptr;
  bool stop_ = false;
  std::vector<std::thread> workers_;

  void push(pool_item* __it) noexcept {
    __it->next = nullptr;
    {
      std::lock_guard<std::mutex> __l(__m_);
      if (__tail_)
        __tail_->next = __it;
      else
        __head_ = __it;
      __tail_ = __it;
    }
    __cv_.notify_one();
  }
  void __work() noexcept {
    for (;;) {
      pool_item* __it;
      {
        std::unique_lock<std::mutex> __l(__m_);
        __cv_.wait(__l, [&] { return __head_ != nullptr || stop_; });
        if (!__head_)
          return;
        __it = __head_;
        __head_ = __it->next;
        if (!__head_)
          __tail_ = nullptr;
      }
      __it->run(__it);
    }
  }

  struct single : pool_item {
    psr::receiver_proxy* r;
    bool __heap;
  };
  struct bulk : pool_item {
    thread_pool_backend* pool;
    psr::bulk_item_receiver_proxy* r;
    std::size_t n, chunk, __chunks;
    std::size_t claimed = 0; // atomic: the next chunk index
    std::size_t done = 0;    // atomic: chunks finished
    bool __stopped = false;    // atomic
    bool __heap;
  };

  static void run_single(pool_item* p) noexcept {
    auto* __it = static_cast<single*>(p);
    psr::receiver_proxy* r = __it->r;
    unplace(__it, __it->__heap);
    if (stop_requested(*r))
      r->set_stopped();
    else
      r->set_value();
  }
  static void __run_bulk(pool_item* p) noexcept {
    auto* __it = static_cast<bulk*>(p);
    const std::size_t __chunks = __it->__chunks;
    const std::size_t i = __atomic_fetch_add(&__it->claimed, 1, __ATOMIC_ACQ_REL);
    if (i + 1 < __chunks)
      __it->pool->push(__it); // let another worker claim the next chunk
    if (stop_requested(*__it->r)) {
      __atomic_store_n(&__it->__stopped, true, __ATOMIC_RELEASE);
    } else if (!__atomic_load_n(&__it->__stopped, __ATOMIC_ACQUIRE)) {
      const std::size_t b = i * __it->chunk;
      const std::size_t __rem = __it->n - b;
      const std::size_t e = __it->chunk < __rem ? b + __it->chunk : __it->n;
      __it->r->execute(b, e);
    }
    // The item is only read before the increment: once another worker's increment is the last,
    // it completes the proxy and the item's storage goes.
    if (__atomic_add_fetch(&__it->done, 1, __ATOMIC_ACQ_REL) == __chunks)
      finish(__it);
  }
  static void finish(bulk* __it) noexcept {
    psr::bulk_item_receiver_proxy* r = __it->r;
    const bool __stopped = __atomic_load_n(&__it->__stopped, __ATOMIC_ACQUIRE);
    unplace(__it, __it->__heap);
    if (__stopped)
      r->set_stopped();
    else
      r->set_value();
  }
  void schedule_bulk(std::size_t n, std::size_t chunk, psr::bulk_item_receiver_proxy& r, std::span<std::byte> s) noexcept {
    if (n == 0) {
      // [exec.parschedrepl.psb]: set_value still runs on an execution agent of *this, with no
      // execute calls.
      schedule(r, s);
      return;
    }
    bool __heap;
    bulk* __it = place<bulk>(s, __heap, r, __placement_error_);
    if (!__it)
      return;
    ::new (static_cast<void*>(__it)) bulk();
    __it->run = &__run_bulk;
    __it->pool = this;
    __it->r = &r;
    __it->n = n;
    __it->chunk = chunk;
    __it->__chunks = (n - 1) / chunk + 1;
    __it->__heap = __heap;
    push(__it);
  }

public:
  thread_pool_backend() {
    unsigned n = std::thread::hardware_concurrency();
    if (n == 0)
      n = 1;
    workers_.reserve(n);
    for (unsigned i = 0; i < n; ++i)
      workers_.emplace_back([this] { __work(); });
  }
  ~thread_pool_backend() override {
    {
      std::lock_guard<std::mutex> __l(__m_);
      stop_ = true;
    }
    __cv_.notify_all();
    for (auto& t : workers_)
      t.join();
  }

  void schedule(psr::receiver_proxy& r, std::span<std::byte> s) noexcept override {
    bool __heap;
    single* __it = place<single>(s, __heap, r, __placement_error_);
    if (!__it)
      return;
    ::new (static_cast<void*>(__it)) single();
    __it->run = &run_single;
    __it->r = &r;
    __it->__heap = __heap;
    push(__it);
  }
  void schedule_bulk_chunked(std::size_t n, psr::bulk_item_receiver_proxy& r, std::span<std::byte> s) noexcept override {
    // About four chunks per worker: enough to balance uneven iterations, few enough to keep the
    // per-chunk overhead small.
    const std::size_t __parts = 4 * workers_.size();
    schedule_bulk(n, n / __parts + (n % __parts != 0), r, s);
  }
  void schedule_bulk_unchunked(std::size_t n, psr::bulk_item_receiver_proxy& r, std::span<std::byte> s) noexcept override {
    schedule_bulk(n, 1, r, s);
  }
};
} // namespace

std::shared_ptr<psr::parallel_scheduler_backend> __default_parallel_scheduler_backend() {
  // Constructed on first use; destroyed (its threads joined) at exit.
  static const std::shared_ptr<psr::parallel_scheduler_backend> __backend = std::make_shared<thread_pool_backend>();
  return __backend;
}
}}} // namespace __ycxx::__detail::__exec
} // extern "C++"
