/* libycxx direct-syscall Linux PAL: aligned mmap-backed allocator (layer 'memory').
 *
 * Small allocations (<= 2048 bytes, alignment <= 2048) are served from power-of-two slab
 * freelists carved out of 64 KiB anonymous mmap chunks. Larger or over-aligned allocations are
 * served directly via anonymous mmap/munmap with a header stored immediately before the user
 * pointer so `ycxx_pal_deallocate` works even when `size == 0`.
 */
#include "syscall.h"

enum {
  YCXX_PAGE_SIZE = 4096,
  YCXX_SLAB_CHUNK = 65536,
  YCXX_NUM_BINS = 9,       /* 16, 32, 64, 128, 256, 512, 1024, 2048, 4096 */
  YCXX_MIN_BIN_SHIFT = 4,  /* 16 bytes */
  YCXX_MAX_SLAB_SIZE = 2048
};

struct ycxx_alloc_header {
  ycxx_pal_size map_base;
  ycxx_pal_size map_len;
  ycxx_pal_size bin_index; /* < YCXX_NUM_BINS for slab; ~0 for direct mmap */
  ycxx_pal_size magic;
};

enum { YCXX_ALLOC_MAGIC = 0x594358584D454D31ULL };

struct ycxx_free_node {
  struct ycxx_free_node* next;
};

static ycxx_pal_u32 alloc_lock_word = 0;
static struct ycxx_free_node* slab_bins[YCXX_NUM_BINS];

static void alloc_lock(void) {
  for (;;) {
    ycxx_pal_u32 expected = 0;
    if (__atomic_compare_exchange_n(&alloc_lock_word, &expected, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
    if (expected == 1) {
      __atomic_compare_exchange_n(&alloc_lock_word, &expected, 2, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
    }
    (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)&alloc_lock_word,
                        _YCXX_FUTEX_WAIT | _YCXX_FUTEX_PRIVATE_FLAG, 2, 0, 0, 0);
  }
}

static void alloc_unlock(void) {
  if (__atomic_exchange_n(&alloc_lock_word, 0, __ATOMIC_RELEASE) == 2) {
    (void)__ycxx_syscall6(_YCXX_NR_futex, (__ycxx_sys_long)&alloc_lock_word,
                        _YCXX_FUTEX_WAKE | _YCXX_FUTEX_PRIVATE_FLAG, 1, 0, 0, 0);
  }
}

static void* mmap_anon(ycxx_pal_size len) {
  __ycxx_sys_long r = __ycxx_syscall6(_YCXX_NR_mmap, 0, (__ycxx_sys_long)len,
                                  _YCXX_PROT_READ | _YCXX_PROT_WRITE,
                                  _YCXX_MAP_PRIVATE | _YCXX_MAP_ANONYMOUS, -1, 0);
  if (__ycxx_sys_err(r) != 0) return 0;
  return (void*)r;
}

static ycxx_pal_size align_up(ycxx_pal_size v, ycxx_pal_size a) {
  return (v + a - 1) & ~(a - 1);
}

static int bin_for(ycxx_pal_size total) {
  ycxx_pal_size b = 0;
  ycxx_pal_size cap = (ycxx_pal_size)1 << YCXX_MIN_BIN_SHIFT;
  while (b < YCXX_NUM_BINS && cap < total) {
    cap <<= 1;
    ++b;
  }
  return b < YCXX_NUM_BINS ? (int)b : -1;
}

void* ycxx_pal_allocate(ycxx_pal_size size, ycxx_pal_size align) {
  if (align < sizeof(void*)) align = sizeof(void*);
  /* Require power-of-two alignment. */
  if ((align & (align - 1)) != 0) return 0;
  if (size == 0) size = 1;

  const ycxx_pal_size hdr_size = sizeof(struct ycxx_alloc_header);
  /* Small slab path when header + payload fits in a slab bin and alignment <= slot size. */
  if (size <= YCXX_MAX_SLAB_SIZE && align <= YCXX_MAX_SLAB_SIZE) {
    ycxx_pal_size slot_need = align_up(hdr_size, align) + size;
    if (slot_need < align * 2) slot_need = align * 2;
    int b = bin_for(slot_need);
    if (b >= 0) {
      ycxx_pal_size slot_size = (ycxx_pal_size)1 << (YCXX_MIN_BIN_SHIFT + (ycxx_pal_size)b);
      if (slot_size >= align + hdr_size) {
        alloc_lock();
        struct ycxx_free_node* node = slab_bins[b];
        if (!node) {
          unsigned char* chunk = (unsigned char*)mmap_anon(YCXX_SLAB_CHUNK);
          if (!chunk) {
            alloc_unlock();
            return 0;
          }
          ycxx_pal_size count = YCXX_SLAB_CHUNK / slot_size;
          for (ycxx_pal_size i = 0; i < count; ++i) {
            struct ycxx_free_node* cur = (struct ycxx_free_node*)(chunk + i * slot_size);
            cur->next = node;
            node = cur;
          }
          slab_bins[b] = node;
        }
        slab_bins[b] = node->next;
        alloc_unlock();

        ycxx_pal_size base = (ycxx_pal_size)node;
        ycxx_pal_size user = align_up(base + hdr_size, align);
        struct ycxx_alloc_header* hdr = (struct ycxx_alloc_header*)(user - hdr_size);
        hdr->map_base = base;
        hdr->map_len = slot_size;
        hdr->bin_index = (ycxx_pal_size)b;
        hdr->magic = YCXX_ALLOC_MAGIC;
        return (void*)user;
      }
    }
  }

  /* Direct mmap path for large or over-aligned allocations. */
  if (size > (~(ycxx_pal_size)0) - align - hdr_size - YCXX_PAGE_SIZE) return 0;
  ycxx_pal_size map_len = align_up(size + align + hdr_size, YCXX_PAGE_SIZE);
  void* raw = mmap_anon(map_len);
  if (!raw) return 0;
  ycxx_pal_size base = (ycxx_pal_size)raw;
  ycxx_pal_size user = align_up(base + hdr_size, align);
  struct ycxx_alloc_header* hdr = (struct ycxx_alloc_header*)(user - hdr_size);
  hdr->map_base = base;
  hdr->map_len = map_len;
  hdr->bin_index = ~(ycxx_pal_size)0;
  hdr->magic = YCXX_ALLOC_MAGIC;
  return (void*)user;
}

void ycxx_pal_deallocate(void* p, ycxx_pal_size size, ycxx_pal_size align) {
  (void)size;
  (void)align;
  if (!p) return;
  struct ycxx_alloc_header* hdr = (struct ycxx_alloc_header*)((unsigned char*)p - sizeof(struct ycxx_alloc_header));
  if (hdr->magic != YCXX_ALLOC_MAGIC) ycxx_pal_abort("libycxx: invalid pointer passed to ycxx_pal_deallocate");
  ycxx_pal_size base = hdr->map_base;
  ycxx_pal_size len = hdr->map_len;
  ycxx_pal_size bin = hdr->bin_index;
  hdr->magic = 0;

  if (bin < YCXX_NUM_BINS) {
    struct ycxx_free_node* node = (struct ycxx_free_node*)base;
    alloc_lock();
    node->next = slab_bins[bin];
    slab_bins[bin] = node;
    alloc_unlock();
    return;
  }
  (void)__ycxx_syscall2(_YCXX_NR_munmap, (__ycxx_sys_long)base, (__ycxx_sys_long)len);
}
