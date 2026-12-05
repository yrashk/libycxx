// libycxx raw WASI preview 1 platform abstraction layer: memory layer.
// Coalescing address-ordered free-list allocator backed solely by WebAssembly linear memory
// growth (__builtin_wasm_memory_grow / __builtin_wasm_memory_size), with zero C library or
// linker-symbol (__heap_base) coupling. Supports arbitrary power-of-two alignments with prefix
// and suffix splitting and exact header recovery on deallocation.
#include <ycxx/pal.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
  wasi_granule = 16,
  wasi_min_split = 2 * wasi_granule,
  wasi_page_size = 65536
};

struct free_block {
  size_t size;
  struct free_block* next;
};

struct alloc_header {
  size_t size;   // total block size from block start
  size_t offset; // payload address minus block start
};

_Static_assert(sizeof(struct free_block) <= wasi_granule, "free_block fits in one granule");
_Static_assert(sizeof(struct alloc_header) <= wasi_granule, "alloc_header fits in one granule");

static struct free_block* free_list = NULL;

static bool align_up_checked(uintptr_t v, size_t a, uintptr_t* out) {
  uintptr_t mask = (uintptr_t)(a - 1);
  if (v > (uintptr_t)-1 - mask)
    return false;
  *out = (v + mask) & ~mask;
  return true;
}

static bool size_align_up_checked(size_t v, size_t a, size_t* out) {
  size_t mask = a - 1;
  if (v > (size_t)-1 - mask)
    return false;
  *out = (v + mask) & ~mask;
  return true;
}

// Insert a contiguous region [base, base + size) into the address-ordered free list, coalescing
// with adjacent previous and next free blocks only when physically contiguous.
static void insert_free_block(uintptr_t base, size_t size) {
  struct free_block* b = (struct free_block*)base;
  b->size = size;
  struct free_block* prev = NULL;
  struct free_block* next = free_list;
  while (next != NULL && (uintptr_t)next < base) {
    prev = next;
    next = next->next;
  }
  b->next = next;
  if (next != NULL && base + b->size == (uintptr_t)next) {
    b->size += next->size;
    b->next = next->next;
  }
  if (prev != NULL) {
    prev->next = b;
    if ((uintptr_t)prev + prev->size == base) {
      prev->size += b->size;
      prev->next = b->next;
    }
  } else {
    free_list = b;
  }
}

static void* try_alloc(size_t size, size_t align) {
  for (struct free_block **link = &free_list, *f; (f = *link) != NULL; link = &f->next) {
    uintptr_t start = (uintptr_t)f;
    uintptr_t block_end = start + f->size;
    if (start > (uintptr_t)-1 - sizeof(struct alloc_header))
      continue;
    uintptr_t payload = 0;
    if (!align_up_checked(start + sizeof(struct alloc_header), align, &payload))
      continue;
    if (size > (uintptr_t)-1 - payload)
      continue;
    uintptr_t end = 0;
    if (!align_up_checked(payload + size, wasi_granule, &end))
      continue;
    if (end > block_end)
      continue;

    struct free_block* next_block = f->next;
    // Keep prefix before the header if it is large enough to form a free block.
    uintptr_t alloc_start = payload - wasi_granule;
    size_t prefix = alloc_start - start;
    struct free_block** tail_link = link;
    if (prefix >= wasi_min_split) {
      f->size = prefix;
      tail_link = &f->next;
    } else {
      alloc_start = start;
    }

    uintptr_t alloc_end = end;
    size_t suffix = block_end - end;
    if (suffix >= wasi_min_split) {
      struct free_block* tail = (struct free_block*)end;
      tail->size = suffix;
      tail->next = next_block;
      *tail_link = tail;
    } else {
      *tail_link = next_block;
      alloc_end = block_end;
    }

    struct alloc_header* h = (struct alloc_header*)payload - 1;
    h->size = alloc_end - alloc_start;
    h->offset = payload - alloc_start;
    return (void*)payload;
  }
  return NULL;
}

static bool grow_heap(size_t size, size_t align) {
  size_t size_aligned = 0;
  if (!size_align_up_checked(size, wasi_granule, &size_aligned))
    return false;
  if (align > (size_t)-1 - size_aligned)
    return false;
  // A freshly grown region starts at a 64 KiB boundary; aligning base + sizeof(header) up to
  // align >= granule adds at most `align` bytes before payload.
  size_t need = align + size_aligned;
  if (need > (size_t)-1 - (wasi_page_size - 1))
    return false;
  size_t pages = (need + (wasi_page_size - 1)) / wasi_page_size;
  if (pages == 0)
    pages = 1;

  size_t cur_pages = __builtin_wasm_memory_size(0);
  if (cur_pages > (size_t)-1 / wasi_page_size)
    return false;
  if (pages > (size_t)-1 / wasi_page_size)
    return false;
  size_t prev_pages = __builtin_wasm_memory_grow(0, pages);
  if (prev_pages == (size_t)-1)
    return false;
  if (prev_pages > (size_t)-1 / wasi_page_size)
    return false;
  size_t base = prev_pages * wasi_page_size;
  size_t bytes = pages * wasi_page_size;
  if (base > (size_t)-1 - bytes)
    return false;

  insert_free_block((uintptr_t)base, bytes);
  return true;
}

void* ycxx_pal_allocate(ycxx_pal_size size, ycxx_pal_size align) {
  if (align == 0 || (align & (align - 1)) != 0)
    return NULL;
  if (align < wasi_granule)
    align = wasi_granule;
  if (size == 0)
    size = 1;

  void* p = try_alloc(size, align);
  if (p != NULL)
    return p;
  if (!grow_heap(size, align))
    return NULL;
  return try_alloc(size, align);
}

void ycxx_pal_deallocate(void* p, ycxx_pal_size size, ycxx_pal_size align) {
  (void)size;
  (void)align;
  if (p == NULL)
    return;
  const struct alloc_header* h = (const struct alloc_header*)p - 1;
  uintptr_t block_start = (uintptr_t)p - h->offset;
  size_t block_size = h->size;
  insert_free_block(block_start, block_size);
}
