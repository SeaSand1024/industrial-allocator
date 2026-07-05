/**
 * @file test_allocator.c
 * @brief Test Suite for Industrial Memory Allocator
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <pthread.h>

#include "allocator.h"

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %s... ", #name); \
    test_##name(); \
    printf("PASSED\n"); \
    tests_passed++; \
} while(0)

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        printf("FAILED: %s\n", msg); \
        tests_failed++; \
        return; \
    } \
} while(0)

/***** Basic Tests *****/

TEST(basic_alloc) {
    void* p = allocator_malloc(64);
    ASSERT(p != NULL, "Basic allocation failed");
    ASSERT(allocator_validate(p), "Invalid pointer returned");
    allocator_free(p);
}

TEST(basic_alloc_zero) {
    void* p = allocator_calloc(100, 4);
    ASSERT(p != NULL, "Calloc failed");
    // Check memory is zero
    char* c = (char*)p;
    for (int i = 0; i < 400; i++) {
        ASSERT(c[i] == 0, "Memory not zeroed");
    }
    allocator_free(p);
}

TEST(multiple_alloc) {
    void* ptrs[100];
    for (int i = 0; i < 100; i++) {
        ptrs[i] = allocator_malloc(64);
        ASSERT(ptrs[i] != NULL, "Allocation failed");
    }
    for (int i = 0; i < 100; i++) {
        allocator_free(ptrs[i]);
    }
}

TEST(free_null) {
    // Should not crash
    allocator_free(NULL);
}

TEST(realloc_basic) {
    void* p = allocator_malloc(64);
    ASSERT(p != NULL, "Initial alloc failed");

    memset(p, 0xAA, 64);

    void* p2 = allocator_realloc(p, 128);
    ASSERT(p2 != NULL, "Realloc failed");

    // Old data should be preserved
    char* c = (char*)p2;
    for (int i = 0; i < 64; i++) {
        ASSERT(c[i] == 0xAA, "Data not preserved");
    }

    allocator_free(p2);
}

TEST(realloc_null) {
    void* p = allocator_realloc(NULL, 64);
    ASSERT(p != NULL, "Realloc NULL failed");
    allocator_free(p);
}

TEST(realloc_zero) {
    void* p = allocator_malloc(64);
    void* p2 = allocator_realloc(p, 0);
    // p2 may or may not be NULL depending on implementation
    // p is already freed
}

/***** Size Tests *****/

TEST(size_classes) {
    // Test various sizes
    size_t sizes[] = {1, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};

    for (size_t i = 0; i < 10; i++) {
        void* p = allocator_malloc(sizes[i]);
        ASSERT(p != NULL, "Allocation failed for size");
        memset(p, 0, sizes[i]);
        allocator_free(p);
    }
}

TEST(alignment) {
    // All allocations should be aligned
    for (int i = 0; i < 1000; i++) {
        void* p = allocator_malloc((i % 100) + 1);
        ASSERT(p != NULL, "Allocation failed");

        uintptr_t addr = (uintptr_t)p;
        ASSERT((addr % ALIGNMENT) == 0, "Pointer not aligned");

        allocator_free(p);
    }
}

TEST(large_alloc) {
    // Large allocation (directly via mmap)
    void* p = allocator_malloc(1024 * 1024); // 1MB
    ASSERT(p != NULL, "Large allocation failed");

    // Touch the memory
    memset(p, 0xFF, 1024 * 1024);

    allocator_free(p);
}

/***** Stress Tests *****/

TEST(stress_many_small) {
    void* ptrs[10000];
    for (int i = 0; i < 10000; i++) {
        ptrs[i] = allocator_malloc(32);
        ASSERT(ptrs[i] != NULL, "Allocation failed");
    }
    for (int i = 0; i < 10000; i++) {
        allocator_free(ptrs[i]);
    }
}

TEST(stress_random) {
    srand(42);
    void* ptrs[5000];
    int alloc_count = 0;

    for (int i = 0; i < 5000; i++) {
        int op = rand() % 3;
        if (op == 0 || alloc_count < 1000) {
            size_t size = (rand() % 512) + 16;
            ptrs[alloc_count] = allocator_malloc(size);
            ASSERT(ptrs[alloc_count] != NULL, "Alloc failed");
            alloc_count++;
        } else if (alloc_count > 0) {
            int idx = rand() % alloc_count;
            allocator_free(ptrs[idx]);
            ptrs[idx] = ptrs[alloc_count - 1];
            alloc_count--;
        }
    }

    while (alloc_count > 0) {
        allocator_free(ptrs[--alloc_count]);
    }
}

/***** Thread Safety Tests *****/

static void* thread_worker(void* arg) {
    int id = *(int*)arg;

    for (int i = 0; i < 1000; i++) {
        size_t size = 64 + (i % 10) * 64;
        void* p = allocator_malloc(size);
        if (p == NULL) {
            continue; // Skip on failure
        }

        memset(p, id & 0xFF, size);
        allocator_free(p);
    }

    return NULL;
}

TEST(thread_safety) {
    pthread_t threads[4];
    int ids[4] = {1, 2, 3, 4};

    for (int i = 0; i < 4; i++) {
        pthread_create(&threads[i], NULL, thread_worker, &ids[i]);
    }

    for (int i = 0; i < 4; i++) {
        pthread_join(threads[i], NULL);
    }
}

/***** Statistics Tests *****/

TEST(stats_basic) {
    const allocator_stats_t* stats = allocator_get_stats();
    ASSERT(stats != NULL, "Stats unavailable");

    size_t before = stats->current_allocated;

    void* p = allocator_malloc(1024);
    ASSERT(p != NULL, "Alloc failed");

    size_t after = allocator_get_stats()->current_allocated;
    ASSERT(after > before, "Stats not updated");

    allocator_free(p);
}

/***** Validation Tests *****/

TEST(validate_invalid) {
    ASSERT(!allocator_validate(NULL), "NULL validated as valid");
    ASSERT(!allocator_validate((void*)0x1), "Invalid address validated");
}

/***** Main *****/

int main(void) {
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║     Industrial Memory Allocator - Test Suite            ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    allocator_init(0);

    printf("Running tests...\n\n");

    // Basic tests
    printf("[Basic Tests]\n");
    RUN_TEST(basic_alloc);
    RUN_TEST(basic_alloc_zero);
    RUN_TEST(multiple_alloc);
    RUN_TEST(free_null);
    RUN_TEST(realloc_basic);
    RUN_TEST(realloc_null);
    RUN_TEST(realloc_zero);

    // Size tests
    printf("\n[Size Tests]\n");
    RUN_TEST(size_classes);
    RUN_TEST(alignment);
    RUN_TEST(large_alloc);

    // Stress tests
    printf("\n[Stress Tests]\n");
    RUN_TEST(stress_many_small);
    RUN_TEST(stress_random);

    // Thread tests
    printf("\n[Thread Safety Tests]\n");
    RUN_TEST(thread_safety);

    // Stats tests
    printf("\n[Statistics Tests]\n");
    RUN_TEST(stats_basic);

    // Validation tests
    printf("\n[Validation Tests]\n");
    RUN_TEST(validate_invalid);

    allocator_shutdown();

    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║  Results: %2d passed, %2d failed                            ║\n",
           tests_passed, tests_failed);
    printf("╚══════════════════════════════════════════════════════════════╝\n");

    return tests_failed > 0 ? 1 : 0;
}
