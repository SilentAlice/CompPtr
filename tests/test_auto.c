/*
 * test_auto.c - Test for automatic comp_ptr transformation
 * 
 * This test writes code as if comp_ptr were a real pointer type,
 * and expects the LLVM pass to transform the loads/stores.
 */

#include <stdint.h>

// Define comp_ptr - the pass will transform uses of this
typedef uint32_t comp_ptr;

// External functions
extern void use_ptr(void *p);
extern void *get_ptr(void);

// Helper to force the annotation
#define COMP_PTR_ATTR __attribute__((annotate("comp_ptr")))

// Test: Store pointer to comp_ptr, then load and use as pointer
// The pass should:
// 1. On store: compress the pointer
// 2. On load: decompress back to pointer
void test_auto_compress() {
    COMP_PTR_ATTR uint32_t storage;
    
    void *p = get_ptr();           // Get a pointer
    storage = (uint32_t)p;         // Store: should be transformed to compression
    
    uint32_t loaded = storage;     // Load
    void *q = (void *)loaded;      // Use as pointer: should be transformed to decompression
    use_ptr(q);
}

// Test: Pointer arithmetic on comp_ptr
void test_arith() {
    COMP_PTR_ATTR uint32_t cptr;
    
    void *p = get_ptr();
    cptr = (uint32_t)p;            // Compress
    
    // Pointer arithmetic in compressed space
    // Adding 1 in compressed space = adding 8 bytes in decompressed space
    uint32_t cptr2 = cptr + 1;
    
    void *q = (void *)cptr2;       // Decompress
    use_ptr(q);
}
