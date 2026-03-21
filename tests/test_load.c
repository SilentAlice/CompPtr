/*
 * test_load.c - Test comp_ptr load transformation
 */

#include <stdint.h>

typedef uint32_t comp_ptr;
#define COMP_PTR_ATTR __attribute__((annotate("comp_ptr")))

// Use external function to prevent optimization
extern void use_ptr(void *p);
extern void clobber(void);

// Test: Force actual load from memory
void test_load() {
    COMP_PTR_ATTR comp_ptr storage;
    
    // Store
    void *p = (void *)0x100001000ULL;  // Known address above BASE
    storage = (comp_ptr)p;
    
    // Clobber to prevent optimization
    clobber();
    
    // Load - should decompress
    comp_ptr loaded = storage;
    void *q = (void *)(uint64_t)loaded;
    use_ptr(q);
}
