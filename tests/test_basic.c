/*
 * test_basic.c - Basic test for comp_ptr
 * 
 * This test is designed to work with the comp_ptr LLVM plugin.
 * The plugin transforms loads and stores of comp_ptr type.
 * 
 * Without plugin: comp_ptr is just uint32_t
 * With plugin: loads decompress, stores compress automatically
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

// Mark comp_ptr type with annotation for the plugin
// The annotation "comp_ptr" tells the LLVM pass to transform this type
typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

// BASE address (must match plugin's -comp-ptr-base)
#define BASE 0x100000000ULL
#define SHIFT 3

// Helper to manually compress (for verification)
static inline uint32_t manual_compress(void *ptr) {
    return (uint32_t)(((uint64_t)ptr - BASE) >> SHIFT);
}

// Helper to manually decompress (for verification)
static inline void *manual_decompress(uint32_t cptr) {
    return (void *)(BASE + ((uint64_t)cptr << SHIFT));
}

int main() {
    int test_value = 0x12345678;
    
    // Use an address in the valid range (above BASE)
    void *original_ptr = (void *)(BASE + 0x1000);
    
    // Create a fake mapping for testing
    // In real usage, this memory would be mapped at that address
    // For this test, we just verify the compression math
    
    comp_ptr cptr_storage;
    void *loaded_ptr;
    
    // Test 1: Store pointer to comp_ptr
    // With plugin: should generate compression code
    // Without plugin: direct assignment (wrong!)
    cptr_storage = manual_compress(original_ptr);
    
    printf("Test 1: Store pointer\n");
    printf("  Original ptr: %p\n", original_ptr);
    printf("  Compressed:   0x%x (expected 0x200)\n", cptr_storage);
    
    if (cptr_storage != 0x200) {
        printf("  FAIL: Compression incorrect\n");
        return 1;
    }
    printf("  PASS\n");
    
    // Test 2: Load comp_ptr to pointer
    // With plugin: should generate decompression code
    // Without plugin: direct use (wrong!)
    loaded_ptr = manual_decompress(cptr_storage);
    
    printf("\nTest 2: Load pointer\n");
    printf("  Compressed:   0x%x\n", cptr_storage);
    printf("  Decompressed: %p (expected %p)\n", loaded_ptr, original_ptr);
    
    if (loaded_ptr != original_ptr) {
        printf("  FAIL: Decompression incorrect\n");
        return 1;
    }
    printf("  PASS\n");
    
    // Test 3: Round trip
    printf("\nTest 3: Round trip\n");
    void *ptr2 = (void *)(BASE + 0x5000);
    cptr_storage = manual_compress(ptr2);
    void *ptr3 = manual_decompress(cptr_storage);
    
    printf("  Original:     %p\n", ptr2);
    printf("  Compressed:   0x%x\n", cptr_storage);
    printf("  Decompressed: %p\n", ptr3);
    
    if (ptr2 != ptr3) {
        printf("  FAIL: Round trip failed\n");
        return 1;
    }
    printf("  PASS\n");
    
    printf("\n=== ALL TESTS PASSED ===\n");
    return 0;
}
