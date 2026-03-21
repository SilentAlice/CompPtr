/*
 * test_struct.c - Test comp_ptr in structs and arrays
 * 
 * Tests:
 * - comp_ptr as struct member
 * - Array of comp_ptr
 * - comp_ptr to struct
 */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

#define BASE 0x100000000ULL
#define SHIFT 3

static inline void *manual_decompress(uint32_t cptr) {
    return (void *)(BASE + ((uint64_t)cptr << SHIFT));
}

static inline uint32_t manual_compress(void *ptr) {
    return (ptr == NULL) ? 0 : (uint32_t)(((uint64_t)ptr - BASE) >> SHIFT);
}

// Struct with comp_ptr member
struct Node {
    int value;
    comp_ptr next;  // Compressed pointer to next node
};

// Struct with regular pointer for comparison
struct NodeRaw {
    int value;
    void *next;
};

int main() {
    printf("=== Struct and Array Tests ===\n\n");
    
    // Test 1: Struct with comp_ptr
    printf("Test 1: Struct with comp_ptr member\n");
    
    struct Node node1, node2;
    node1.value = 10;
    node2.value = 20;
    
    // Store compressed pointer
    void *ptr_to_node2 = (void *)(BASE + 0x2000);
    node1.next = manual_compress(ptr_to_node2);
    node2.next = 0;  // NULL
    
    printf("  node1.value = %d\n", node1.value);
    printf("  node1.next (compressed) = 0x%x\n", node1.next);
    printf("  node1.next (decompressed) = %p (expected %p)\n",
           manual_decompress(node1.next), ptr_to_node2);
    
    if (manual_decompress(node1.next) != ptr_to_node2) {
        printf("  FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    // Test 2: Array of comp_ptr
    printf("Test 2: Array of comp_ptr\n");
    
    comp_ptr ptr_array[4];
    void *raw_ptrs[4] = {
        (void *)(BASE + 0x1000),
        (void *)(BASE + 0x2000),
        (void *)(BASE + 0x3000),
        (void *)(BASE + 0x4000)
    };
    
    // Store compressed pointers
    for (int i = 0; i < 4; i++) {
        ptr_array[i] = manual_compress(raw_ptrs[i]);
    }
    
    printf("  Array contents (compressed):\n");
    for (int i = 0; i < 4; i++) {
        printf("    [%d] = 0x%x\n", i, ptr_array[i]);
    }
    
    printf("  Array contents (decompressed):\n");
    bool pass = true;
    for (int i = 0; i < 4; i++) {
        void *decomp = manual_decompress(ptr_array[i]);
        printf("    [%d] = %p (expected %p)\n", i, decomp, raw_ptrs[i]);
        if (decomp != raw_ptrs[i]) {
            pass = false;
        }
    }
    
    if (!pass) {
        printf("  FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    // Test 3: Linked list traversal simulation
    printf("Test 3: Linked list traversal simulation\n");
    
    struct Node nodes[3];
    nodes[0].value = 100;
    nodes[1].value = 200;
    nodes[2].value = 300;
    
    // Link them together: 0 -> 1 -> 2 -> NULL
    nodes[0].next = manual_compress((void *)&nodes[1]);
    nodes[1].next = manual_compress((void *)&nodes[2]);
    nodes[2].next = 0;
    
    // Traverse and verify
    struct Node *current = &nodes[0];
    int expected_values[] = {100, 200, 300};
    int idx = 0;
    
    printf("  Traversing linked list:\n");
    while (current != NULL && idx < 3) {
        printf("    Node %d: value=%d", idx, current->value);
        
        if (current->value != expected_values[idx]) {
            printf(" (expected %d) - FAIL\n", expected_values[idx]);
            return 1;
        }
        printf(" - OK\n");
        
        // Move to next (decompress next pointer)
        if (current->next != 0) {
            current = (struct Node *)manual_decompress(current->next);
        } else {
            current = NULL;
        }
        idx++;
    }
    
    if (idx != 3) {
        printf("  Traversal incomplete - FAIL\n");
        return 1;
    }
    printf("  PASS\n\n");
    
    // Test 4: Size verification
    printf("Test 4: Size verification\n");
    printf("  sizeof(struct Node) with comp_ptr: %zu bytes\n", sizeof(struct Node));
    printf("  sizeof(struct NodeRaw) with raw ptr: %zu bytes\n", sizeof(struct NodeRaw));
    printf("  sizeof(comp_ptr): %zu bytes\n", sizeof(comp_ptr));
    printf("  sizeof(void*): %zu bytes\n", sizeof(void*));
    
    if (sizeof(comp_ptr) == 4) {
        printf("  comp_ptr is 4 bytes - PASS\n");
    } else {
        printf("  comp_ptr is not 4 bytes - FAIL\n");
        return 1;
    }
    
    if (sizeof(struct Node) < sizeof(struct NodeRaw)) {
        printf("  struct with comp_ptr is smaller - PASS\n");
    } else {
        printf("  struct size benefit not achieved - INFO\n");
    }
    
    printf("\n=== ALL STRUCT/ARRAY TESTS PASSED ===\n");
    return 0;
}
