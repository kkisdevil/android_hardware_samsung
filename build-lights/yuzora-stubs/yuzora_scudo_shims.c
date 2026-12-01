/* Run #359 shims for the libscudo stub (yuzora-stubs/Android.bp).
 * Static file in the fork at build-lights/yuzora-stubs/yuzora_scudo_shims.c,
 * copied into the tree by the prune step (same mechanism as the run #350
 * gwp_asan sources and the run #342 hwbinder headers). It CANNOT be a
 * heredoc in the workflow file: the workflow is ~503 KB vs GitHub's
 * 512,000-byte limit (the run #187 lesson).
 *
 * Why this exists: at AOSP r32 / LineageOS lineage-22.2, bionic's libc
 * links the REAL libscudo (external/scudo) in whole_static_libs via the
 * libc_native_allocator_defaults cc_defaults (bionic/libc/Android.bp),
 * compiled with -DUSE_SCUDO, so malloc_common.cpp / malloc_common_dynamic.cpp
 * / malloc_limit.cpp / gwp_asan_wrappers.cpp / heap_tagging.cpp /
 * libc_init_common.cpp call scudo_* for every allocation. external/scudo
 * is NOT synced (same rule as external/gwp-asan), so the runs #155 stub
 * defines only yuzora_stub_empty - and run #358 died at the libc.so link
 * on 20 undefined scudo symbols (lld stops at 20; the full union is the
 * 26 defined here). Latent since #155; masked until #358 because every
 * earlier run died before the libc.so link. The run #357 llvmlibc fix
 * HELD (zero bsearch/strlcat/strlcpy/duplicate-symbol lines in #358).
 *
 * Minimal self-contained allocator, same class as the run #347 sha256.c
 * and the run #358 llvmlibc shims: one mmap per allocation (no free
 * lists, no shared mutable state, so thread-safe by construction), raw
 * syscalls only - no libc calls, so no recursion through malloc itself.
 * The built libc.so is only a link intermediate for the HAL services;
 * on the device the real vendor libc runs, so this allocator never
 * executes in production. Compiled with -fno-builtin (stub cflags) so
 * clang cannot rewrite the copy/zero loops into calls to memcpy/memset.
 */
#include <errno.h>
#include <malloc.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#define YUZORA_SCUDO_MAGIC 0x59555a53u
#define YUZORA_SCUDO_PAGE 4096u
#define YUZORA_SCUDO_VALLOC_ALIGN 16384u

struct yuzora_scudo_hdr {
    void *base;
    size_t total;
    size_t size;
    unsigned int magic;
};

static size_t yuzora_scudo_align_up(size_t v, size_t a) {
    return (v + a - 1) & ~(a - 1);
}

static int yuzora_scudo_is_pow2(size_t v) {
    return v != 0 && (v & (v - 1)) == 0;
}

static void *yuzora_scudo_alloc(size_t size, size_t align) {
    size_t total;
    void *base;
    uintptr_t user;
    struct yuzora_scudo_hdr *hdr;

    if (size == 0) size = 1;
    if (align < sizeof(void *)) align = sizeof(void *);
    total = yuzora_scudo_align_up(size + sizeof(struct yuzora_scudo_hdr) + align,
                                  YUZORA_SCUDO_PAGE);
    base = (void *)syscall(SYS_mmap, 0, total, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) return 0;
    user = yuzora_scudo_align_up((uintptr_t)base + sizeof(struct yuzora_scudo_hdr), align);
    hdr = (struct yuzora_scudo_hdr *)(user - sizeof(struct yuzora_scudo_hdr));
    hdr->base = base;
    hdr->total = total;
    hdr->size = size;
    hdr->magic = YUZORA_SCUDO_MAGIC;
    return (void *)user;
}

static struct yuzora_scudo_hdr *yuzora_scudo_hdr_of(const void *ptr) {
    struct yuzora_scudo_hdr *hdr;
    if (ptr == 0) return 0;
    hdr = (struct yuzora_scudo_hdr *)((const char *)ptr - sizeof(struct yuzora_scudo_hdr));
    if (hdr->magic != YUZORA_SCUDO_MAGIC) return 0;
    return hdr;
}

void *scudo_malloc(size_t size) {
    return yuzora_scudo_alloc(size, sizeof(void *));
}

void *scudo_calloc(size_t n_elements, size_t elem_size) {
    size_t total;
    void *ptr;
    size_t i;
    if (n_elements != 0 && elem_size > (size_t)-1 / n_elements) return 0;
    total = n_elements * elem_size;
    ptr = yuzora_scudo_alloc(total, sizeof(void *));
    if (ptr == 0) return 0;
    i = 0;
    while (i < total) {
        ((char *)ptr)[i] = 0;
        i++;
    }
    return ptr;
}

void scudo_free(void *ptr) {
    struct yuzora_scudo_hdr *hdr = yuzora_scudo_hdr_of(ptr);
    if (hdr == 0) return;
    syscall(SYS_munmap, hdr->base, hdr->total);
}

void *scudo_realloc(void *ptr, size_t size) {
    struct yuzora_scudo_hdr *hdr;
    void *next;
    size_t n;
    size_t i;
    if (ptr == 0) return yuzora_scudo_alloc(size, sizeof(void *));
    if (size == 0) {
        scudo_free(ptr);
        return 0;
    }
    hdr = yuzora_scudo_hdr_of(ptr);
    if (hdr == 0) return 0;
    next = yuzora_scudo_alloc(size, sizeof(void *));
    if (next == 0) return 0;
    n = hdr->size < size ? hdr->size : size;
    i = 0;
    while (i < n) {
        ((char *)next)[i] = ((const char *)ptr)[i];
        i++;
    }
    scudo_free(ptr);
    return next;
}

void *scudo_memalign(size_t alignment, size_t size) {
    if (!yuzora_scudo_is_pow2(alignment)) return 0;
    return yuzora_scudo_alloc(size, alignment);
}

int scudo_posix_memalign(void **memptr, size_t alignment, size_t size) {
    void *ptr;
    if (memptr == 0) return EINVAL;
    if (!yuzora_scudo_is_pow2(alignment) || (alignment % sizeof(void *)) != 0) return EINVAL;
    ptr = yuzora_scudo_alloc(size, alignment);
    if (ptr == 0) return ENOMEM;
    *memptr = ptr;
    return 0;
}

void *scudo_aligned_alloc(size_t alignment, size_t size) {
    if (!yuzora_scudo_is_pow2(alignment)) return 0;
    return yuzora_scudo_alloc(size, alignment);
}

void *scudo_pvalloc(size_t size) {
    return yuzora_scudo_alloc(size, YUZORA_SCUDO_VALLOC_ALIGN);
}

void *scudo_valloc(size_t size) {
    return yuzora_scudo_alloc(size, YUZORA_SCUDO_VALLOC_ALIGN);
}

size_t scudo_malloc_usable_size(const void *ptr) {
    struct yuzora_scudo_hdr *hdr = yuzora_scudo_hdr_of(ptr);
    if (hdr == 0) return 0;
    return hdr->size;
}

struct mallinfo scudo_mallinfo(void) {
    struct mallinfo mi = {0};
    return mi;
}

int scudo_mallopt(int param, int value) {
    (void)param;
    (void)value;
    return 1;
}

int scudo_malloc_info(int options, FILE *fp) {
    (void)options;
    (void)fp;
    return 0;
}

int scudo_malloc_iterate(uintptr_t base, size_t size,
                         void (*callback)(uintptr_t, size_t, void *), void *arg) {
    (void)base;
    (void)size;
    (void)callback;
    (void)arg;
    return 0;
}

void scudo_malloc_disable(void) {
}

void scudo_malloc_enable(void) {
}

void scudo_malloc_set_zero_contents(int zero_contents) {
    (void)zero_contents;
}

void scudo_malloc_set_pattern_fill_contents(int pattern_fill) {
    (void)pattern_fill;
}

void scudo_malloc_set_add_large_allocation_slack(int add_slack) {
    (void)add_slack;
}

void scudo_malloc_disable_memory_tagging(void) {
}

void scudo_malloc_set_track_allocation_stacks(int track) {
    (void)track;
}

/* The __scudo_get_* values are only stored into libc globals by
 * __libc_init_malloc / SetHeapTaggingLevel and read back bounded by
 * the *_size values (0 here); nothing dereferences them at init.
 * Point them at zeroed static storage so any read is safe.
 */
static char yuzora_scudo_dummy[64];

const char *__scudo_get_stack_depot_addr(void) {
    return yuzora_scudo_dummy;
}

const char *__scudo_get_region_info_addr(void) {
    return yuzora_scudo_dummy;
}

const char *__scudo_get_ring_buffer_addr(void) {
    return yuzora_scudo_dummy;
}

size_t __scudo_get_ring_buffer_size(void) {
    return 0;
}

size_t __scudo_get_stack_depot_size(void) {
    return 0;
}
