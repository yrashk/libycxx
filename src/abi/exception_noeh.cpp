// libycxx ABI runtime (YCXX_EXCEPTIONS=OFF): terminate handlers, uncaught_exceptions,
// __cxa_current_exception_type, and exception_ptr storage without <unwind.h> or an unwinder.
#include <cstddef>
#include <exception>
#include <typeinfo>
#include <ycxx/pal.h>

#include "entry.hpp"
#include "internal.hpp"

namespace [[__gnu__::__visibility__("hidden")]] __ycxx { namespace __abi {
namespace {

struct noeh_header {
  std::size_t ref_count;
  std::size_t alloc_size;
  const std::type_info* type;
  void (*destroy)(void*);
};

constexpr std::size_t object_alignment = 64;
constexpr std::size_t header_pad =
    (sizeof(noeh_header) + object_alignment - 1) / object_alignment * object_alignment - sizeof(noeh_header);
static_assert(header_pad % alignof(noeh_header) == 0);
static_assert((header_pad + sizeof(noeh_header)) % object_alignment == 0);

noeh_header* header_of(void* __obj) noexcept { return static_cast<noeh_header*>(__obj) - 1; }

noeh_header* allocate_noeh(std::size_t __obj_size) noexcept {
  const std::size_t size = header_pad + sizeof(noeh_header) + __obj_size;
  void* p = ycxx_pal_allocate(size, object_alignment);
  if (!p)
    ycxx_pal_abort("cannot allocate an exception object");
  noeh_header* h = reinterpret_cast<noeh_header*>(static_cast<unsigned char*>(p) + header_pad);
  h->ref_count = 1;
  h->alloc_size = size;
  h->type = nullptr;
  h->destroy = nullptr;
  return h;
}

void free_noeh(noeh_header* h) noexcept {
  unsigned char* block = reinterpret_cast<unsigned char*>(h) - header_pad;
  ycxx_pal_deallocate(block, h->alloc_size, object_alignment);
}

constinit thread_local bool in_default_terminate = false;

void default_terminate() {
  if (in_default_terminate)
    ycxx_pal_abort("terminate called recursively");
  in_default_terminate = true;
  ycxx_pal_abort("terminate called without an active exception");
}

std::terminate_handler terminate_handler_v = default_terminate;

[[noreturn]] void call_terminate_handler(std::terminate_handler __f) noexcept {
  __f();
  ycxx_pal_abort("terminate handler returned");
}

} // namespace
}} // namespace __ycxx::__abi

extern "C" {

[[noreturn]] void __ycxx_abi_terminate() noexcept {
  __ycxx::__abi::call_terminate_handler(std::get_terminate());
}

std::type_info* __ycxx_abi_current_exception_type() noexcept { return nullptr; }

[[__gnu__::__visibility__("hidden")]] std::type_info* __cxa_current_exception_type() noexcept { return nullptr; }

} // extern "C"

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] std { inline namespace __y1 {

terminate_handler set_terminate(terminate_handler __f) noexcept {
  return __atomic_exchange_n(&__ycxx::__abi::terminate_handler_v, __f ? __f : __ycxx::__abi::default_terminate,
                             __ATOMIC_ACQ_REL);
}

terminate_handler get_terminate() noexcept {
  return __atomic_load_n(&__ycxx::__abi::terminate_handler_v, __ATOMIC_ACQUIRE);
}

int uncaught_exceptions() noexcept { return 0; }

}} // namespace std

namespace [[__gnu__::__visibility__(_YCXX_VISIBILITY)]] __ycxx { namespace __abi {

void __exception_ptr_retain(void* __object) noexcept {
  __atomic_fetch_add(&header_of(__object)->ref_count, 1, __ATOMIC_RELAXED);
}

void __exception_ptr_release(void* __object) noexcept {
  noeh_header* h = header_of(__object);
  if (__atomic_sub_fetch(&h->ref_count, 1, __ATOMIC_ACQ_REL) == 0) {
    if (h->destroy)
      h->destroy(__object);
    free_noeh(h);
  }
}

void* __current_exception_object() noexcept { return nullptr; }

[[noreturn]] void __rethrow_exception_object(void*) { std::terminate(); }

void* __exception_object_create(std::size_t size, const std::type_info* type, void (*destroy)(void*)) noexcept {
  noeh_header* h = allocate_noeh(size);
  h->type = type;
  h->destroy = destroy;
  return h + 1;
}

const void* __exception_object_as(void* __object, const std::type_info& __handler) noexcept {
  noeh_header* h = header_of(__object);
  void* adjusted = __object;
  if (!__catch_matches(&__handler, h->type, &adjusted))
    return nullptr;
  return adjusted;
}

}} // namespace __ycxx::__abi
