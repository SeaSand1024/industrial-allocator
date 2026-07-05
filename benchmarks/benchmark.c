/**
 * @file benchmark.c
 * @brief Memory Allocator Benchmark Suite
 *
 * Comprehensive benchmarks including:
 * - Single-threaded allocation/free
 * - Multi-threaded stress test
 * - Locality patterns
 * - Fragmentation analysis
 * - Comparison with system malloc
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>

#include "allocator.h"

/* ============================================================================
 * Benchmark Configuration
 * ============================================================================ */

#define NUM_THREADS         4
#define OPERATIONS_PER_THREAD 100000
#define WARMUP_OPS         10000

typedef struct {
    const char* name;
    void* (*alloc_fn)(size_t);
    void (*free_fn)(void*);
} allocator_t;

typedef struct {
    double alloc_time_ms;
    double free_time_ms;
    double total_time_ms;
    uint64_t ops_per_sec;
    double latency_avg_ns;
    double latency_p99_ns;
} benchmark_result_t;

/* ============================================================================
 * Timing Utilities
 * ============================================================================ */

static uint64_t get_timestamp_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static double get_elapsed_ms(uint64_t start, uint64_t end) {
    return (end - start) / 1000.0;
}

/* ============================================================================
 * Benchmark: Basic Allocation
 * ============================================================================ */

static benchmark_result_t benchmark_basic(
    void* (*alloc_fn)(size_t),
    void (*free_fn)(void*),
    size_t size,
    uint64_t num_ops
) {
    benchmark_result_t result = {0};

    void** ptrs = malloc(sizeof(void*) * num_ops);
    if (ptrs == NULL) {
        return result;
    }

    uint64_t start = get_timestamp_us();

    // Allocation phase
    for (uint64_t i = 0; i < num_ops; i++) {
        ptrs[i] = alloc_fn(size);
        if (ptrs[i] == NULL) {
            fprintf(stderr, "Allocation failed at op %lu\n", i);
            break;
        }
    }

    uint64_t alloc_end = get_timestamp_us();

    // Free phase
    for (uint64_t i = 0; i < num_ops; i++) {
        if (ptrs[i] != NULL) {
            free_fn(ptrs[i]);
        }
    }

    uint64_t end = get_timestamp_us();

    result.alloc_time_ms = get_elapsed_ms(start, alloc_end);
    result.free_time_ms = get_elapsed_ms(alloc_end, end);
    result.total_time_ms = get_elapsed_ms(start, end);
    result.ops_per_sec = num_ops / (result.total_time_ms / 1000.0);
    result.latency_avg_ns = (result.total_time_ms * 1000000.0) / num_ops;

    free(ptrs);
    return result;
}

/* ============================================================================
 * Benchmark: Random Sizes
 * ============================================================================ */

static benchmark_result_t benchmark_random_sizes(
    void* (*alloc_fn)(size_t),
    void (*free_fn)(void*),
    size_t min_size,
    size_t max_size,
    uint64_t num_ops
) {
    benchmark_result_t result = {0};

    void** ptrs = malloc(sizeof(void*) * num_ops);
    size_t* sizes = malloc(sizeof(size_t) * num_ops);

    if (ptrs == NULL || sizes == NULL) {
        free(ptrs);
        free(sizes);
        return result;
    }

    // Generate random sizes
    srand(42);
    for (uint64_t i = 0; i < num_ops; i++) {
        sizes[i] = min_size + (rand() % (max_size - min_size));
    }

    uint64_t start = get_timestamp_us();

    // Allocation
    for (uint64_t i = 0; i < num_ops; i++) {
        ptrs[i] = alloc_fn(sizes[i]);
    }

    uint64_t alloc_end = get_timestamp_us();

    // Free
    for (uint64_t i = 0; i < num_ops; i++) {
        if (ptrs[i] != NULL) {
            free_fn(ptrs[i]);
        }
    }

    uint64_t end = get_timestamp_us();

    result.alloc_time_ms = get_elapsed_ms(start, alloc_end);
    result.free_time_ms = get_elapsed_ms(alloc_end, end);
    result.total_time_ms = get_elapsed_ms(start, end);
    result.ops_per_sec = num_ops / (result.total_time_ms / 1000.0);

    free(ptrs);
    free(sizes);
    return result;
}

/* ============================================================================
 * Benchmark: Thread-local Pattern (simulates allocation + immediate free)
 * ============================================================================ */

static void* thread_local_worker(void* arg) {
    uint64_t ops = *(uint64_t*)arg;
    size_t sizes[] = {32, 64, 128, 256, 512};

    srand(pthread_self() ^ time(NULL));

    for (uint64_t i = 0; i < ops; i++) {
        size_t size = sizes[rand() % 5];
        void* ptr = allocator_malloc(size);
        if (ptr) {
            // Work with memory briefly
            memset(ptr, 0x42, size);
            allocator_free(ptr);
        }
    }

    return NULL;
}

static benchmark_result_t benchmark_thread_local(
    uint64_t num_threads,
    uint64_t ops_per_thread
) {
    benchmark_result_t result = {0};
    pthread_t* threads = malloc(sizeof(pthread_t) * num_threads);

    if (threads == NULL) {
        return result;
    }

    uint64_t start = get_timestamp_us();

    for (uint64_t i = 0; i < num_threads; i++) {
        pthread_create(&threads[i], NULL, thread_local_worker, &ops_per_thread);
    }

    for (uint64_t i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    uint64_t end = get_timestamp_us();

    uint64_t total_ops = num_threads * ops_per_thread;
    result.total_time_ms = get_elapsed_ms(start, end);
    result.ops_per_sec = total_ops / (result.total_time_ms / 1000.0);

    free(threads);
    return result;
}

/* ============================================================================
 * Benchmark: Allocation Pattern (allocation -> use -> free)
 * ============================================================================ */

typedef struct {
    size_t min_size;
    size_t max_size;
    uint64_t keep_probability; // 0-100
    uint64_t num_ops;
} allocation_pattern_t;

static benchmark_result_t benchmark_pattern(
    void* (*alloc_fn)(size_t),
    void (*free_fn)(void*),
    allocation_pattern_t* pattern
) {
    benchmark_result_t result = {0};

    // Simple stack-based pattern
    void** stack = malloc(sizeof(void*) * 10000);
    int stack_top = 0;

    srand(42);

    uint64_t start = get_timestamp_us();

    for (uint64_t i = 0; i < pattern->num_ops; i++) {
        if ((rand() % 100) < pattern->keep_probability && stack_top > 0) {
            // Free something
            allocator_free(stack[--stack_top]);
        } else {
            // Allocate new
            size_t size = pattern->min_size +
                          (rand() % (pattern->max_size - pattern->min_size));
            void* ptr = alloc_fn(size);
            if (ptr && stack_top < 10000) {
                stack[stack_top++] = ptr;
            }
        }
    }

    // Free remaining
    while (stack_top > 0) {
        allocator_free(stack[--stack_top]);
    }

    uint64_t end = get_timestamp_us();
    result.total_time_ms = get_elapsed_ms(start, end);
    result.ops_per_sec = pattern->num_ops / (result.total_time_ms / 1000.0);

    free(stack);
    return result;
}

/* ============================================================================
 * Benchmark: Sequential Pattern
 * ============================================================================ */

static benchmark_result_t benchmark_sequential(
    void* (*alloc_fn)(size_t),
    void (*free_fn)(void*),
    size_t sizes[],
    int num_sizes,
    uint64_t iterations
) {
    benchmark_result_t result = {0};
    uint64_t total_ops = 0;

    uint64_t start = get_timestamp_us();

    for (uint64_t iter = 0; iter < iterations; iter++) {
        void** ptrs = malloc(sizeof(void*) * num_sizes);

        // Allocate all
        for (int i = 0; i < num_sizes; i++) {
            ptrs[i] = alloc_fn(sizes[i]);
        }

        // Touch memory
        for (int i = 0; i < num_sizes; i++) {
            if (ptrs[i]) {
                memset(ptrs[i], 0xAA, sizes[i]);
            }
        }

        // Free all
        for (int i = 0; i < num_sizes; i++) {
            if (ptrs[i]) {
                free_fn(ptrs[i]);
            }
        }

        total_ops += num_sizes;
        free(ptrs);
    }

    uint64_t end = get_timestamp_us();

    result.total_time_ms = get_elapsed_ms(start, end);
    result.ops_per_sec = total_ops / (result.total_time_ms / 1000.0);

    return result;
}

/* ============================================================================
 * Main Benchmark Driver
 * ============================================================================ */

static void print_result(const char* name, benchmark_result_t* result) {
    printf("%-30s: %10.2f ops/sec  (%.2f ms total)\n",
           name, result->ops_per_sec, result->total_time_ms);
}

int main(int argc, char* argv[]) {
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║     Industrial Memory Allocator - Benchmark Suite          ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    // Initialize our allocator
    allocator_init(0);
    printf("Custom Allocator initialized\n");

    // Get system info
    printf("\n--- System Configuration ---\n");
    printf("Page size: %d bytes\n", PAGE_SIZE);
    printf("Small object max: %d bytes\n", SMALL_OBJECT_MAX);
    printf("Size classes: %d\n", NUM_SIZE_CLASSES);
    printf("\n");

    uint64_t num_ops = OPERATIONS_PER_THREAD;

    // Warmup
    printf("--- Warmup ---\n");
    for (int i = 0; i < WARMUP_OPS; i++) {
        void* p = allocator_malloc(64);
        allocator_free(p);
    }
    printf("Warmup complete\n\n");

    // Benchmark 1: Basic small allocation (64 bytes)
    printf("--- Benchmark 1: Basic Small Allocation (64 bytes) ---\n");
    benchmark_result_t r1 = benchmark_basic(
        allocator_malloc, allocator_free, 64, num_ops);
    print_result("Custom (64B)", &r1);

    benchmark_result_t r1_sys = benchmark_basic(
        malloc, free, 64, num_ops);
    print_result("System malloc (64B)", &r1_sys);

    double speedup1 = r1_sys.total_time_ms / r1.total_time_ms;
    printf("  Speedup: %.2fx\n\n", speedup1);

    // Benchmark 2: Various sizes
    printf("--- Benchmark 2: Random Sizes (32-1024 bytes) ---\n");
    benchmark_result_t r2 = benchmark_random_sizes(
        allocator_malloc, allocator_free, 32, 1024, num_ops);
    print_result("Custom (random)", &r2);

    benchmark_result_t r2_sys = benchmark_random_sizes(
        malloc, free, 32, 1024, num_ops);
    print_result("System malloc (random)", &r2_sys);

    double speedup2 = r2_sys.total_time_ms / r2.total_time_ms;
    printf("  Speedup: %.2fx\n\n", speedup2);

    // Benchmark 3: Thread-local pattern
    printf("--- Benchmark 3: Multi-threaded (alloc+free) ---\n");
    printf("  %d threads x %lu operations\n", NUM_THREADS, num_ops / 10);

    benchmark_result_t r3 = benchmark_thread_local(NUM_THREADS, num_ops / 10);
    print_result("Custom (MT)", &r3);
    printf("\n");

    // Benchmark 4: Sequential allocation pattern
    printf("--- Benchmark 4: Sequential Pattern ---\n");
    size_t seq_sizes[] = {32, 64, 128, 256, 512, 1024};
    benchmark_result_t r4 = benchmark_sequential(
        allocator_malloc, allocator_free, seq_sizes, 6, num_ops / 100);
    print_result("Custom (sequential)", &r4);
    printf("\n");

    // Benchmark 5: Mixed allocation/free pattern
    printf("--- Benchmark 5: Mixed Keep/Free Pattern ---\n");
    allocation_pattern_t pattern = {
        .min_size = 64,
        .max_size = 512,
        .keep_probability = 50,
        .num_ops = num_ops
    };
    benchmark_result_t r5 = benchmark_pattern(
        allocator_malloc, allocator_free, &pattern);
    print_result("Custom (50%% keep)", &r5);

    pattern.keep_probability = 80;
    benchmark_result_t r5b = benchmark_pattern(
        allocator_malloc, allocator_free, &pattern);
    print_result("Custom (80%% keep)", &r5b);
    printf("\n");

    // Dump allocator stats
    printf("--- Allocator Statistics ---\n");
    allocator_dump(true);

    allocator_shutdown();

    printf("\nBenchmark complete!\n");
    return 0;
}
