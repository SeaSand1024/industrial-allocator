#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "allocator.h"

int main(void) {
    printf("=== Industrial Allocator Debug Test ===\n\n");

    printf("Step 1: allocator_init...\n");
    int ret = allocator_init(0);
    printf("  Result: %d\n", ret);

    printf("\nStep 2: allocator_malloc(64)...\n");
    void* p1 = allocator_malloc(64);
    printf("  Result: %p\n", p1);

    if (p1 == NULL) {
        printf("  FAILED - trying more allocations to debug...\n");

        // Try several sizes
        size_t sizes[] = {16, 32, 48, 64, 96, 128, 256, 512, 1024, 2048};
        for (int i = 0; i < 10; i++) {
            void* p = allocator_malloc(sizes[i]);
            printf("  malloc(%zu) = %p\n", sizes[i], p);
        }
    } else {
        memset(p1, 0xAA, 64);
        printf("  Success! memset worked.\n");
        allocator_free(p1);
        printf("  Freed.\n");
    }

    printf("\nStep 3: allocator_dump...\n");
    allocator_dump(false);

    allocator_shutdown();
    printf("\nDone.\n");
    return 0;
}
