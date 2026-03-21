/*
 * test_direct.c - Direct test for comp_ptr transformation
 * 
 * Uses explicit annotation on variables to ensure the LLVM pass recognizes them.
 */

#include <stdint.h>

// Define comp_ptr
typedef uint32_t comp_ptr;

// External functions
extern void use_ptr(void *p);
extern void *get_ptr(void);

// Test 1: Simple store and load through comp_ptr
void test_simple() {
    // Use explicit annotation on the alloca
    uint32_t __attribute__((annotate("comp_ptr"))) c;
    void *p = get_ptr();
    
    // Store pointer to comp_ptr (should compress)
    uint32_t compressed = (uint32_t)(((uint64_t)p - 0x100000000ULL) >> 3);
    c = compressed;
    
    // Load from comp_ptr (should decompress)
    uint32_t loaded = c;
    void *q = (void *)(0x100000000ULL + ((uint64_t)loaded << 3));
    use_ptr(q);
}

// Test 2: Function that takes comp_ptr and returns pointer
void *decompress_test(uint32_t __attribute__((annotate("comp_ptr"))) c) {
    return (void *)(0x100000000ULL + ((uint64_t)c << 3));
}

// Test 3: Function that takes pointer and returns comp_ptr  
uint32_t __attribute__((annotate("comp_ptr"))) compress_test(void *p) {
    return (uint32_t)(((uint64_t)p - 0x100000000ULL) >> 3);
}

// Test 4: The pattern we want to transform
// comp_ptr stored in local variable, then loaded
void test_pattern() {
    uint32_t __attribute__((annotate("comp_ptr"))) storage;
    
    void *p = get_ptr();
    // Store: ptr -> comp_ptr (compress)
    storage = (uint32_t)(((uint64_t)p - 0x100000000ULL) >> 3);
    
    // Load: comp_ptr -> ptr (decompress)
    uint32_t val = storage;
    void *q = (void *)(0x100000000ULL + ((uint64_t)val << 3));
    use_ptr(q);
}
