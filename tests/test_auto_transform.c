/*
 * test_auto_transform.c - Test automatic comp_ptr transformation
 * 
 * This test stores pointers directly to comp_ptr locations,
 * expecting the LLVM pass to insert compression code.
 */

#include <stdint.h>
#include <stdlib.h>

// comp_ptr type - struct wrapper
typedef struct {
    uint32_t __comp_ptr;
} comp_ptr;

// Node with comp_ptr
struct Node {
    int value;
    comp_ptr next;
};

// External functions to prevent optimization
extern void use_node(struct Node *n);
extern struct Node *get_node(void);

// Test 1: Store pointer to comp_ptr member
// The pass should transform: node->next = other_node;
// Into: node->next.__comp_ptr = (other_node - BASE) >> 3;
void test_store_direct() {
    struct Node *node = (struct Node *)malloc(sizeof(struct Node));
    struct Node *next = get_node();
    
    // Store pointer directly - LLVM pass should compress
    // Since comp_ptr is a struct, we can't assign directly
    // Instead, we use inline assembly or cast to trick the compiler
    
    // Approach: Use pointer cast to store raw pointer value
    // The pass will see this as storing a pointer to i32 location
    uint32_t *next_slot = (uint32_t *)&node->next;
    *next_slot = (uint32_t)next;  // Truncated pointer - pass should compress properly
    
    use_node(node);
}

// Test 2: Load comp_ptr as pointer
// The pass should transform: ptr = (struct Node *)node->next;
// Into: ptr = BASE + (node->next.__comp_ptr << 3);
void *test_load_direct() {
    struct Node *node = get_node();
    
    // Load as pointer - LLVM pass should decompress
    uint32_t *next_slot = (uint32_t *)&node->next;
    uint32_t compressed = *next_slot;
    
    // Return as pointer - pass should decompress
    return (void *)(uintptr_t)compressed;
}

// Test 3: The pattern we really want - simple assignment
// This requires clang plugin to recognize comp_ptr type
void test_simple_assignment() {
    struct Node *node = (struct Node *)malloc(sizeof(struct Node));
    struct Node *other = get_node();
    
    // Ideally we'd write: node->next = other;
    // But since comp_ptr is a struct, we need special handling
    // For now, the runtime functions are the cleanest approach
    
    use_node(node);
}

int main() {
    test_store_direct();
    test_load_direct();
    test_simple_assignment();
    return 0;
}
