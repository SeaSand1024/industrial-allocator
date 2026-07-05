/**
 * @file allocator.h
 * @brief Industrial-Grade Memory Allocator Header
 *
 * A high-performance memory allocator inspired by tcmalloc/jemalloc,
 * featuring:
 * - Segregated free lists by size class
 * - Thread-local allocation caches
 * - Coalescing adjacent free blocks
 * - Memory alignment
 * - Comprehensive statistics
 *
 * Based on CSAPP Chapter 9: Virtual Memory concepts
 */

#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdalign.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuration Constants
 * ============================================================================ */

#define ALLOCATOR_VERSION "1.0.0"
#define ALLOCATOR_NAME    "Industrial Memory Allocator"

// Page size (typically 4KB on most systems)
#define PAGE_SIZE         4096

// Minimum allocation size
#define MIN_ALLOC_SIZE    16

// Maximum allocation size (256KB for direct mmap)
#define MAX_ALLOC_SIZE     (256 * 1024)

// Number of size classes
#define NUM_SIZE_CLASSES  44

// Number of thread-local bins
#define NUM_THREAD_BINS   128

// Small object threshold
#define SMALL_OBJECT_MAX  1024

// Header alignment
#define ALIGNMENT         16

// Redzone size for debugging (bytes on each side)
#define REDZONE_SIZE       8

/* ============================================================================
 * Size Class Configuration
 * ============================================================================ */

// Size class definition
typedef struct size_class_config {
    size_t  size;       // Block size
    size_t  num_blocks; // Blocks per page
    int     index;       // Class index
} size_class_config_t;

// Get size class index from request size
static inline int size_to_class(size_t size) {
    if (size <= 32)    return 0;
    if (size <= 64)    return 1;
    if (size <= 96)    return 2;
    if (size <= 128)   return 3;
    if (size <= 192)   return 4;
    if (size <= 256)   return 5;
    if (size <= 320)   return 6;
    if (size <= 384)   return 7;
    if (size <= 512)   return 8;
    if (size <= 768)   return 9;
    if (size <= 1024)  return 10;
    // Continue logarithmic growth...
    if (size <= 2048)  return 11;
    if (size <= 3072)  return 12;
    if (size <= 4096)  return 13;
    if (size <= 6144)   return 14;
    if (size <= 8192)  return 15;
    if (size <= 12288) return 16;
    if (size <= 16384) return 17;
    if (size <= 24576) return 18;
    if (size <= 32768) return 19;
    if (size <= 49152) return 20;
    if (size <= 65536) return 21;
    if (size <= 98304) return 22;
    if (size <= 131072) return 23;
    if (size <= 196608) return 24;
    if (size <= 262144) return 25;
    return -1; // Too large
}

// Get actual size for a class
static inline size_t class_to_size(int class_idx) {
    static const size_t sizes[NUM_SIZE_CLASSES] = {
        16, 32, 48, 64, 96, 128, 192, 256, 320, 384, 512, 768, 1024,
        1536, 2048, 3072, 4096, 6144, 8192, 12288, 16384, 24576,
        32768, 49152, 65536, 98304, 131072, 196608, 262144
    };
    if (class_idx < 0 || class_idx >= NUM_SIZE_CLASSES) return 0;
    return sizes[class_idx];
}

/* ============================================================================
 * Memory Block Header
 * ============================================================================ */

// Block header (stored at the beginning of each allocated/free block)
typedef struct block_header {
    uint32_t magic;           // Magic number for validation
    uint16_t size_class;      // Size class index
    uint16_t flags;           // Block flags
    uint32_t thread_id;        // Owner thread ID
    struct block_header* next; // Next block in free list
    struct block_header* prev; // Previous block in free list
    size_t requested_size;    // Originally requested size
    uint64_t alloc_time;      // Allocation timestamp
} block_header_t;

// Block flags
#define BLOCK_FLAG_BUSY       0x01  // Block is allocated
#define BLOCK_FLAG_SLAB       0x02  // Part of a slab
#define BLOCK_FLAG_LARGE      0x04  // Large allocation (direct mmap)
#define BLOCK_FLAG_THREAD     0x08  // Thread-local

#define BLOCK_MAGIC           0xDEADBEEF

// Calculate actual block size including header
static inline size_t block_total_size(size_t user_size, int size_class) {
    size_t base = class_to_size(size_class);
    return sizeof(block_header_t) + base;
}

// Get user pointer from block header
static inline void* block_to_user(block_header_t* block) {
    return (void*)((char*)block + sizeof(block_header_t));
}

// Get block header from user pointer
static inline block_header_t* user_to_block(void* user_ptr) {
    return (block_header_t*)((char*)user_ptr - sizeof(block_header_t));
}

/* ============================================================================
 * Free Slab
 * ============================================================================ */

// A slab is a page-sized chunk containing blocks of the same size class
typedef struct slab_header {
    uint32_t magic;
    uint16_t size_class;
    uint16_t num_blocks;
    uint32_t num_free;
    struct slab_header* next_slab;
    struct slab_header* prev_slab;
    block_header_t* free_list;
} slab_header_t;

#define SLAB_MAGIC           0xCAFEBABE

/* ============================================================================
 * Thread-Local Cache (Thread Arena)
 * ============================================================================ */

typedef struct thread_cache {
    uint32_t thread_id;
    block_header_t* bins[NUM_THREAD_BINS]; // Free block lists per size class
    size_t bin_counts[NUM_THREAD_BINS];   // Count per bin
    size_t total_stored;                  // Total bytes cached
    struct thread_cache* next;
    struct thread_cache* prev;
} thread_cache_t;

// Max blocks per thread cache bin
#define THREAD_CACHE_MAX_PER_BIN  64

/* ============================================================================
 * Global Allocator State
 * ============================================================================ */

typedef struct allocator_stats {
    uint64_t total_allocated;      // Total bytes allocated
    uint64_t total_freed;          // Total bytes freed
    uint64_t current_allocated;    // Current bytes in use
    uint64_t peak_allocated;       // Peak memory usage
    uint64_t num_allocations;       // Total allocation count
    uint64_t num_frees;            // Total free count
    uint64_t num_large_alloc;      // Large allocations (mmap)
    uint64_t num_small_alloc;      // Small allocations
    uint64_t num_thread_cache_hits; // Thread cache hits
    uint64_t num_slab_requests;    // Slab allocations
    uint64_t num_coalesces;        // Block coalesces
    uint64_t num_splits;           // Block splits
    uint64_t wasted_bytes;         // Internal fragmentation
} allocator_stats_t;

typedef struct allocator_state {
    void* heap_start;              // Start of heap
    void* heap_end;                // End of heap
    size_t heap_size;              // Total heap size

    // Segregated free lists (one per size class)
    block_header_t* free_lists[NUM_SIZE_CLASSES];

    // Slab management
    slab_header_t* slab_list;

    // Thread caches
    thread_cache_t* thread_caches;
    uint32_t next_thread_id;

    // Statistics
    allocator_stats_t stats;

    // Configuration
    bool thread_cache_enabled;
    bool redzone_enabled;
    bool zero_memory;
    size_t max_heap_size;

    // Synchronization
    void* arena_lock;
} allocator_state_t;

/* ============================================================================
 * Public API
 * ============================================================================ */

/**
 * @brief Initialize the memory allocator
 * @param max_heap Maximum heap size (0 = unlimited)
 * @return 0 on success, -1 on failure
 */
int allocator_init(size_t max_heap);

/**
 * @brief Shutdown the allocator and release resources
 */
void allocator_shutdown(void);

/**
 * @brief Allocate memory
 * @param size Number of bytes to allocate
 * @return Pointer to allocated memory, or NULL on failure
 */
void* allocator_malloc(size_t size);

/**
 * @brief Allocate zero-initialized memory
 * @param nmemb Number of elements
 * @param size Size of each element
 * @return Pointer to allocated memory
 */
void* allocator_calloc(size_t nmemb, size_t size);

/**
 * @brief Reallocate memory
 * @param ptr Original pointer
 * @param size New size
 * @return Pointer to reallocated memory
 */
void* allocator_realloc(void* ptr, size_t size);

/**
 * @brief Free memory
 * @param ptr Pointer to memory to free
 */
void allocator_free(void* ptr);

/**
 * @brief Allocate aligned memory
 * @param alignment Alignment requirement (must be power of 2)
 * @param size Size to allocate
 * @return Aligned pointer
 */
void* allocator_memalign(size_t alignment, size_t size);

/* ============================================================================
 * Utility Functions
 * ============================================================================ */

/**
 * @brief Get allocator statistics
 * @return Pointer to statistics structure
 */
const allocator_stats_t* allocator_get_stats(void);

/**
 * @brief Get current heap size
 * @return Heap size in bytes
 */
size_t allocator_heap_size(void);

/**
 * @brief Validate a pointer
 * @param ptr Pointer to validate
 * @return true if valid, false otherwise
 */
bool allocator_validate(void* ptr);

/**
 * @brief Dump allocator state (for debugging)
 * @param verbose Include verbose output
 */
void allocator_dump(bool verbose);

/**
 * @brief Reset allocator statistics
 */
void allocator_reset_stats(void);

/**
 * @brief Get version string
 * @return Version string
 */
const char* allocator_version(void);

/* ============================================================================
 * Debug Functions
 * ============================================================================ */

typedef struct alloc_info {
    size_t requested_size;
    size_t actual_size;
    uint32_t thread_id;
    uint64_t alloc_time;
    bool is_large;
    void* block_addr;
} alloc_info_t;

/**
 * @brief Get allocation info for a pointer
 * @param ptr Pointer
 * @param info Output info structure
 * @return true if found
 */
bool allocator_get_info(void* ptr, alloc_info_t* info);

/**
 * @brief Check for memory leaks
 * @return Number of leaked blocks
 */
uint64_t allocator_check_leaks(void);

/**
 * @brief Check for buffer overruns
 * @return Number of corrupted blocks
 */
uint64_t allocator_check_overruns(void);

/* ============================================================================
 * Alignment Helpers
 * ============================================================================ */

// Round up to nearest multiple
static inline size_t round_up(size_t size, size_t alignment) {
    return ((size + alignment - 1) / alignment) * alignment;
}

// Check if power of 2
static inline bool is_power_of_2(size_t n) {
    return (n & (n - 1)) == 0;
}

#ifdef __cplusplus
}
#endif

#endif /* ALLOCATOR_H */
