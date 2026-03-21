/*
 * test_transform.c - Test for comp_ptr LLVM transformation
 * 
 * This file is specifically designed to test the LLVM plugin transformation.
 * It uses comp_ptr in ways that the plugin should transform.
 */

#include <stdio.h>
#include <stdint.h>

typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

// Global variable for testing
typedef struct {
    int data;
    comp_ptr ptr;  // This should be transformed
} TestStruct;

// Test function: simple load/store
int test_simple(void *input_ptr) {
    comp_ptr storage;
    
    // Store: plugin should compress
    storage = (comp_ptr)input_ptr;  // ptrtoint, store
    
    // Load: plugin should decompress  
    void *output_ptr = (void *)storage;  // load, inttoptr
    
    return (output_ptr == input_ptr) ? 0 : 1;
}

// Test function: pointer arithmetic
void *test_arith(comp_ptr base, int offset) {
    // comp_ptr arithmetic
    comp_ptr result = base + offset;  // Add in compressed space
    return (void *)result;  // Decompress
}

// Test function: comparison
int test_cmp(comp_ptr a, comp_ptr b) {
    // Comparison: should decompress both and compare
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

// Test function: struct member access
void *test_struct(TestStruct *s) {
    // Load from struct member
    void *p = (void *)s->ptr;  // gep, load, decompress
    return p;
}

// Test function: array access
void *test_array(comp_ptr *arr, int idx) {
    // Array indexing
    comp_ptr val = arr[idx];  // gep, load
    return (void *)val;  // decompress
}

int main() {
    printf("CompPtr transformation test\n");
    printf("Compile with: clang -fpass-plugin=../llvm-plugin/libCompPtrLLVMPlugin.so ...\n");
    printf("Then check assembly with: objdump -d\n");
    return 0;
}
