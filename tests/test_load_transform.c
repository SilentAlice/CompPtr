/*
 * test_load_transform.c - Test load transformation
 * Force actual load from memory by using external functions
 */

#include <stdint.h>

typedef uint32_t comp_ptr;
#define COMP_PTR comp_ptr __attribute__((annotate("comp_ptr")))

extern void use_ptr(void *p);
extern void *get_ptr(void);
extern void clobber(void);

void test_load() {
    COMP_PTR storage;
    void *p = get_ptr();
    
    // Store
    storage = (comp_ptr)(uintptr_t)p;
    
    // Clobber to force reload
    clobber();
    
    // Load and use as pointer
    comp_ptr loaded = storage;
    void *q = (void *)(uintptr_t)loaded;
    use_ptr(q);
}

void test_store() {
    COMP_PTR storage;
    void *p = get_ptr();
    
    // This store should be transformed
    storage = (comp_ptr)(uintptr_t)p;
    
    // Prevent optimization
    clobber();
}
