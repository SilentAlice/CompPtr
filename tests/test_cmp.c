/*
 * test_cmp.c - Test comparisons with comp_ptr
 * 
 * Tests:
 * - comp_ptr == comp_ptr
 * - comp_ptr != comp_ptr  
 * - comp_ptr < comp_ptr (less than)
 * - comp_ptr > comp_ptr (greater than)
 * - comp_ptr == NULL (null check)
 */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

#define BASE 0x100000000ULL
#define SHIFT 3

static inline void *manual_decompress(uint32_t cptr) {
    return (void *)(BASE + ((uint64_t)cptr << SHIFT));
}

static inline uint32_t manual_compress(void *ptr) {
    return (ptr == NULL) ? 0 : (uint32_t)(((uint64_t)ptr - BASE) >> SHIFT);
}

// Comparison helpers
// Note: For correct comparison, we should compare the decompressed pointers
// In compressed space, the ordering is preserved due to monotonicity
static inline bool cptr_eq(comp_ptr a, comp_ptr b) {
    return a == b;
}

static inline bool cptr_lt(comp_ptr a, comp_ptr b) {
    return a < b;
}

static inline bool cptr_gt(comp_ptr a, comp_ptr b) {
    return a > b;
}

int main() {
    void *ptr1 = (void *)(BASE + 0x1000);
    void *ptr2 = (void *)(BASE + 0x2000);
    void *ptr3 = (void *)(BASE + 0x1000);  // Same as ptr1
    
    comp_ptr cptr1 = manual_compress(ptr1);  // 0x200
    comp_ptr cptr2 = manual_compress(ptr2);  // 0x400
    comp_ptr cptr3 = manual_compress(ptr3);  // 0x200 (same as cptr1)
    comp_ptr null_cptr = 0;
    
    printf("=== Comparison Tests ===\n\n");
    
    // Test 1: Equality
    printf("Test 1: Equality (cptr1 == cptr3)\n");
    printf("  cptr1 = 0x%x (ptr=%p)\n", cptr1, ptr1);
    printf("  cptr3 = 0x%x (ptr=%p)\n", cptr3, ptr3);
    
    if (cptr_eq(cptr1, cptr3)) {
        printf("  Result: EQUAL - PASS\n");
    } else {
        printf("  Result: NOT EQUAL - FAIL\n");
        return 1;
    }
    
    // Test 2: Inequality
    printf("\nTest 2: Inequality (cptr1 != cptr2)\n");
    printf("  cptr1 = 0x%x (ptr=%p)\n", cptr1, ptr1);
    printf("  cptr2 = 0x%x (ptr=%p)\n", cptr2, ptr2);
    
    if (!cptr_eq(cptr1, cptr2)) {
        printf("  Result: NOT EQUAL - PASS\n");
    } else {
        printf("  Result: EQUAL - FAIL\n");
        return 1;
    }
    
    // Test 3: Less than
    printf("\nTest 3: Less than (cptr1 < cptr2)\n");
    if (cptr_lt(cptr1, cptr2)) {
        printf("  Result: cptr1 < cptr2 - PASS\n");
    } else {
        printf("  Result: cptr1 >= cptr2 - FAIL\n");
        return 1;
    }
    
    // Test 4: Greater than
    printf("\nTest 4: Greater than (cptr2 > cptr1)\n");
    if (cptr_gt(cptr2, cptr1)) {
        printf("  Result: cptr2 > cptr1 - PASS\n");
    } else {
        printf("  Result: cptr2 <= cptr1 - FAIL\n");
        return 1;
    }
    
    // Test 5: NULL comparison
    printf("\nTest 5: NULL comparison\n");
    printf("  null_cptr = 0x%x\n", null_cptr);
    
    if (null_cptr == 0) {
        printf("  Result: null_cptr == 0 - PASS\n");
    } else {
        printf("  Result: null_cptr != 0 - FAIL\n");
        return 1;
    }
    
    // Test 6: NULL vs non-NULL
    printf("\nTest 6: NULL vs non-NULL\n");
    if (null_cptr != cptr1) {
        printf("  Result: null_cptr != cptr1 - PASS\n");
    } else {
        printf("  Result: null_cptr == cptr1 - FAIL\n");
        return 1;
    }
    
    // Test 7: Ordering preservation
    printf("\nTest 7: Ordering preservation\n");
    printf("  Decompressed cptr1: %p\n", manual_decompress(cptr1));
    printf("  Decompressed cptr2: %p\n", manual_decompress(cptr2));
    
    // In compressed space: cptr1 < cptr2
    // In decompressed space: decompress(cptr1) < decompress(cptr2)
    bool compressed_order = cptr_lt(cptr1, cptr2);
    bool decompressed_order = manual_decompress(cptr1) < manual_decompress(cptr2);
    
    if (compressed_order == decompressed_order) {
        printf("  Ordering preserved - PASS\n");
    } else {
        printf("  Ordering NOT preserved - FAIL\n");
        return 1;
    }
    
    printf("\n=== ALL COMPARISON TESTS PASSED ===\n");
    return 0;
}
