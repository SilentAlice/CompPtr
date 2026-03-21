/*
 * test_final_demo.c - Final demonstration of comp_ptr with LLVM plugin
 * 
 * This shows the recommended approach for using comp_ptr with the LLVM plugin:
 * 1. Define comp_ptr as uint32_t
 * 2. Use COMP_PTR annotation on variables/fields
 * 3. Store/load pointers through casts (for LLVM plugin to transform)
 * 4. Or use the manual compress/decompress functions
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

/*
 * Method 1: For LLVM Plugin Transformation
 * 
 * Mark comp_ptr variables with annotation.
 * The LLVM plugin will transform stores/loads to insert compression.
 */
typedef uint32_t comp_ptr;
#define COMP_PTR comp_ptr __attribute__((annotate("comp_ptr")))

struct Node {
    int value;
    COMP_PTR next;  // Annotated comp_ptr field
};

/* External functions to prevent optimization */
extern void clobber(void);
extern struct Node *get_node(void);
extern void use_node(struct Node *n);

/*
 * Example 1: Store with LLVM plugin transformation
 * 
 * Before plugin:  store i32 trunc(ptrtoint ptr), ptr %field
 * After plugin:   store i32 ((ptr - BASE) >> 3), ptr %field
 */
void store_with_plugin(struct Node *node, struct Node *next) {
    // The LLVM plugin transforms this pattern
    *(uint32_t *)&node->next = (uint32_t)(uintptr_t)next;
}

/*
 * Example 2: Load with LLVM plugin transformation
 * 
 * Before plugin:  inttoptr zext(load i32) to ptr
 * After plugin:   BASE + ((load i32) << 3)
 */
struct Node *load_with_plugin(struct Node *node) {
    // The LLVM plugin transforms this pattern
    uint32_t val = *(uint32_t *)&node->next;
    return (struct Node *)(uintptr_t)val;
}

/*
 * Example 3: Local variable with annotation
 */
void local_variable_demo() {
    COMP_PTR storage;
    struct Node *p = get_node();
    
    // Store - transformed by plugin
    *(uint32_t *)&storage = (uint32_t)(uintptr_t)p;
    
    clobber();
    
    // Load - transformed by plugin
    uint32_t loaded = storage;
    struct Node *q = (struct Node *)(uintptr_t)loaded;
    
    use_node(q);
}

/*
 * Example 4: Manual compression (works without plugin)
 * 
 * Use this when you can't use the plugin or need explicit control.
 */
struct Node *create_node_manual(int val) {
    struct Node *node = (struct Node *)malloc(sizeof(struct Node));
    if (!node) return NULL;
    
    node->value = val;
    // Manual compression
    node->next = (uint32_t)((((uintptr_t)NULL) - 0x100000000ULL) >> 3);
    
    return node;
}

struct Node *get_next_manual(struct Node *node) {
    // Manual decompression
    uintptr_t decomp = 0x100000000ULL + (((uintptr_t)node->next) << 3);
    return (struct Node *)decomp;
}

/*
 * Example 5: Linked list with comp_ptr
 */
struct List {
    struct Node *head;
};

void list_insert(struct List *list, int val) {
    struct Node *new_node = (struct Node *)malloc(sizeof(struct Node));
    if (!new_node) return;
    
    new_node->value = val;
    
    // Store compressed pointer to next
    COMP_PTR *next_field = (COMP_PTR *)&new_node->next;
    *next_field = (uint32_t)((uintptr_t)list->head - 0x100000000ULL) >> 3;
    
    list->head = new_node;
}

struct Node *list_find(struct List *list, int val) {
    struct Node *current = list->head;
    
    while (current) {
        if (current->value == val) {
            return current;
        }
        
        // Load and decompress next pointer
        COMP_PTR *next_field = (COMP_PTR *)&current->next;
        uintptr_t next_addr = 0x100000000ULL + (((uintptr_t)*next_field) << 3);
        current = (struct Node *)next_addr;
    }
    
    return NULL;
}

int main() {
    printf("CompPtr Demo - Compile with LLVM plugin for automatic transformation\n");
    printf("Plugin: opt -load-pass-plugin=libCompPtrLLVMPlugin.so -passes=comp-ptr\n");
    return 0;
}
