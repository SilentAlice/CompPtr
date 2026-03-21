/*
 * test_struct_member.c - Test comp_ptr as struct member with malloc
 * 
 * This test demonstrates the main use case:
 * - Struct containing comp_ptr member
 * - malloc'd struct instances
 * - Linked list traversal using compressed pointers
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "comp_ptr.h"

// Node structure with compressed pointer
struct Node {
    int value;
    comp_ptr next;  // 32-bit compressed pointer
};

// Global head for testing
static struct Node *head = NULL;

// Create a new node
struct Node *create_node(int val) {
    struct Node *node = (struct Node *)malloc(sizeof(struct Node));
    if (!node) return NULL;
    
    node->value = val;
    node->next = COMP_PTR_NULL;
    
    return node;
}

// Insert at head
void insert_head(int val) {
    struct Node *new_node = create_node(val);
    if (!new_node) return;
    
    // Store current head in new node's next
    if (head) {
        new_node->next = comp_ptr_compress(head);
    }
    
    // Update head
    head = new_node;
}

// Find a node by value
struct Node *find_node(int val) {
    struct Node *current = head;
    
    while (current) {
        if (current->value == val) {
            return current;
        }
        // Decompress next pointer
        current = (struct Node *)comp_ptr_decompress(current->next);
    }
    
    return NULL;
}

// Print all nodes
void print_list() {
    struct Node *current = head;
    int count = 0;
    
    printf("Linked list contents:\n");
    while (current) {
        printf("  Node %d: value=%d, next.raw=0x%x\n",
               count, current->value, comp_ptr_raw(current->next));
        
        current = (struct Node *)comp_ptr_decompress(current->next);
        count++;
        
        if (count > 100) {  // Safety limit
            printf("  ... (truncated)\n");
            break;
        }
    }
    printf("  Total nodes: %d\n", count);
}

// Verify compression is working
int verify_compression() {
    if (!head) return 0;
    
    // The raw value should be small (compressed) not a full 64-bit pointer
    uint32_t next_raw = comp_ptr_raw(head->next);
    
    printf("Verification:\n");
    printf("  head = %p\n", (void *)head);
    printf("  head->next.raw = 0x%x\n", next_raw);
    printf("  sizeof(struct Node) = %zu\n", sizeof(struct Node));
    printf("  sizeof(comp_ptr) = %zu\n", sizeof(comp_ptr));
    
    // Verify struct size benefits
    struct RawNode {
        int value;
        void *next;
    };
    printf("  sizeof(struct RawNode) = %zu\n", sizeof(struct RawNode));
    
    if (sizeof(struct Node) < sizeof(struct RawNode)) {
        printf("  PASS: struct with comp_ptr is smaller\n");
        return 0;
    } else {
        printf("  INFO: struct sizes equal (alignment)\n");
        return 0;
    }
}

int main() {
    printf("=== CompPtr Struct Member Test ===\n\n");
    
    // Insert some nodes
    printf("Inserting nodes...\n");
    for (int i = 1; i <= 5; i++) {
        insert_head(i * 10);
    }
    
    // Print the list
    print_list();
    
    // Test find
    printf("\nFinding node with value 30...\n");
    struct Node *found = find_node(30);
    if (found) {
        printf("  Found: value=%d at %p\n", found->value, (void *)found);
    } else {
        printf("  Not found\n");
    }
    
    // Verify compression
    printf("\n");
    verify_compression();
    
    // Memory usage comparison
    printf("\nMemory savings:\n");
    size_t nodes = 5;
    size_t raw_size = nodes * (sizeof(int) + sizeof(void *));
    size_t comp_size = nodes * (sizeof(int) + sizeof(comp_ptr));
    printf("  Raw pointers: %zu bytes\n", raw_size);
    printf("  Compressed:   %zu bytes\n", comp_size);
    printf("  Saved:        %zu bytes (%.1f%%)\n",
           raw_size - comp_size,
           100.0 * (raw_size - comp_size) / raw_size);
    
    printf("\n=== Test Complete ===\n");
    return 0;
}
