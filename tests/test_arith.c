/*
 * test_arith.c - Test pointer arithmetic with comp_ptr
 * 
 * Tests:
 * - comp_ptr + offset (pointer arithmetic)
 * - comp_ptr - offset
 * - comp_ptr - comp_ptr (difference)
 */

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

#define BASE 0x100000000ULL
#define SHIFT 3

// Manual operations for comparison
static inline void *manual_decompress(uint32_t cptr) {
    return (void *)(BASE + ((uint64_t)cptr << SHIFT));
}

static inline uint32_t manual_compress(void *ptr) {
    return (uint32_t)(((uint64_t)ptr - BASE) >> SHIFT);
}

// comp_ptr arithmetic helpers
// For comp_ptr + n: in compressed space, adding n elements
// means adding n to the compressed value (since each element is 8 bytes)
static inline comp_ptr cptr_add(comp_ptr p, size_t n) {
    return p + (comp_ptr)n;  // Simple add in compressed space
}

static inline comp_ptr cptr_sub_offset(comp_ptr p, size_t n) {
    return p - (comp_ptr)n;
}

static inline ptrdiff_t cptr_diff(comp_ptr a, comp_ptr b) {
    return (ptrdiff_t)a - (ptrdiff_t)b;
}

int main() {
    void *base_ptr = (void *)(BASE + 0x1000);
    void *ptr2 = (void *)(BASE + 0x2000);  // 0x1000 bytes apart
    
    printf("=== Pointer Arithmetic Tests ===\n\n");
    
    // Test 1: Addition
    printf("Test 1: comp_ptr + offset\n");
    comp_ptr cptr = manual_compress(base_ptr);
    printf("  Base comp_ptr: 0x%x (ptr=%p)\n", cptr, base_ptr);
    
    // Add 4 elements (each element is 8 bytes in decompressed space)
    // In compressed space, we just add 4
    comp_ptr cptr_plus = cptr_add(cptr, 4);
    void *decompressed = manual_decompress(cptr_plus);
    void *expected = (char *)base_ptr + 4 * 8;  // 4 elements * 8 bytes
    
    printf("  After +4:      0x%x -> %p\n", cptr_plus, decompressed);
    printf("  Expected:      %p\n", expected);
    
    if (decompressed != expected) {
        printf("  FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    // Test 2: Subtraction of offset
    printf("Test 2: comp_ptr - offset\n");
    comp_ptr start = manual_compress((void *)(BASE + 0x3000));
    comp_ptr result = cptr_sub_offset(start, 2);
    void *decomp_result = manual_decompress(result);
    void *expected2 = (void *)(BASE + 0x3000 - 2 * 8);
    
    printf("  Start:    0x%x -> %p\n", start, manual_decompress(start));
    printf("  After -2: 0x%x -> %p\n", result, decomp_result);
    printf("  Expected: %p\n", expected2);
    
    if (decomp_result != expected2) {
        printf("  FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    // Test 3: Difference between comp_ptrs
    printf("Test 3: comp_ptr - comp_ptr (difference)\n");
    comp_ptr cptr1 = manual_compress(base_ptr);      // 0x200
    comp_ptr cptr2 = manual_compress(ptr2);           // 0x400 (0x1000/8 apart)
    
    ptrdiff_t diff = cptr_diff(cptr2, cptr1);
    ptrdiff_t expected_diff = 0x200;  // 0x400 - 0x200 = 0x200 elements
                                      // = 0x1000 bytes / 8
    
    printf("  cptr1: 0x%x -> %p\n", cptr1, base_ptr);
    printf("  cptr2: 0x%x -> %p\n", cptr2, ptr2);
    printf("  Difference: %ld elements\n", (long)diff);
    printf("  Expected:   %ld elements\n", (long)expected_diff);
    
    if (diff != expected_diff) {
        printf("  FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    printf("=== ALL ARITHMETIC TESTS PASSED ===\n");
    return 0;
}
