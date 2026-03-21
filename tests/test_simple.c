/*
 * test_simple.c - Simple test for comp_ptr transformation
 * 
 * This test creates a simple scenario where comp_ptr is used
 * and the LLVM plugin should transform it.
 */

#include <stdint.h>

// Define comp_ptr with annotation
typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

// External function to prevent inlining
extern void use_ptr(void *p);
extern void *get_ptr(void);

// Test function: Store and load comp_ptr
void test_store_load() {
    comp_ptr c;              // alloca i32 - should be marked as comp_ptr
    void *p = get_ptr();     // Get a pointer
    
    c = (comp_ptr)p;         // Store: should compress
    
    void *q = (void *)c;     // Load: should decompress
    use_ptr(q);
}

// Test function: Just store
void test_store(void *p) {
    comp_ptr c;
    c = (comp_ptr)p;         // Store: should compress
    use_ptr((void *)c);
}

// Test function: Just load  
void *test_load(comp_ptr c) {
    return (void *)c;        // Load: should decompress
}
