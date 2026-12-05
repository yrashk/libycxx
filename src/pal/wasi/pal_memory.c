// libycxx WASI preview 1 platform abstraction layer: memory layer (DECISIONS §18).
// Compiled only when 'memory' is in YCXX_HOSTED_LAYERS.
#define _GNU_SOURCE
#include <ycxx/pal.h>

#include <stdalign.h>
#include <stddef.h>
#include <stdlib.h>

enum { pal_malloc_align = alignof(max_align_t) };

void* ycxx_pal_allocate(ycxx_pal_size size, ycxx_pal_size align) {
  if (align == 0 || (align & (align - 1)) != 0)
    return NULL;
  if (align <= pal_malloc_align)
    return malloc(size);
  void* p = NULL;
  if (align < sizeof(void*))
    align = sizeof(void*);
  return posix_memalign(&p, align, size) == 0 ? p : NULL;
}

void ycxx_pal_deallocate(void* p, ycxx_pal_size size, ycxx_pal_size align) {
  (void)size;
  (void)align;
  free(p);
}
