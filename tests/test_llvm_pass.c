/*
 * test_llvm_pass.c - Test for LLVM pass transformation
 * 
 * This test uses the annotation approach that the LLVM pass can recognize.
 */

#include <stdint.h>
#include <stdlib.h>

typedef uint32_t comp_ptr;

// Annotated comp_ptr - LLVM pass will transform accesses
#define COMP_PTR comp_ptr __attribute__((annotate("comp_ptr")))

struct Node {
    int value;
    COMP_PTR next;  // Annotated field
};

extern void use_node(struct Node *n);
extern struct Node *get_node(void);

// Test: Store pointer with annotation
// LLVM pass should compress: next = (ptr - BASE) >> 3
void test_store() {
    struct Node *node = (struct Node *)malloc(sizeof(struct Node));
    struct Node *other = get_node();
    
    // This should be transformed:
    // Store ptr (i64) to i32 location -> compress
    *((uint32_t *)&node->next) = (uint32_t)(uintptr_t)other;
    
    use_node(node);
}

// Test: Load and use as pointer
// LLVM pass should decompress: ptr = BASE + (next << 3)
void *test_load() {
    struct Node *node = get_node();
    
    // This should be transformed:
    // Load i32, use as ptr -> decompress
    uint32_t val = *((uint32_t *)&node->next);
    return (void *)(uintptr_t)val;
}

// Test: Direct pattern without cast
void test_direct() {
    COMP_PTR storage;
    void *p = get_node();
    
    // Store pattern: ptr -> i32
    storage = (comp_ptr)(uintptr_t)p;
    
    // Load pattern: i32 -> ptr
    comp_ptr loaded = storage;
    void *q = (void *)(uintptr_t)loaded;
    
    use_node(q);
}

int main() {
    test_store();
    test_load();
    test_direct();
    return 0;
}
