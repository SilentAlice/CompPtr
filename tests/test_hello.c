/*
 * Copyright (C) SilentAlice All rights reserved.
 * Author: SilentAlice <https://www.silentming.net>
 * Create:  Sun Mar 22 17:04:10 2026 
 * 
 * Test file demonstrating comp_ptr usage patterns:
 * 1. Store pointer to comp_ptr (compression)
 * 2. Load comp_ptr as pointer (decompression)
 * 3. Pointer arithmetic on comp_ptr
 * 4. Comparison between comp_ptr and pointer
 * 5. Dereference through comp_ptr
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint32_t __attribute__((annotate("comp_ptr"))) comp_ptr;

struct test_s {
    void *nptr;      // Normal pointer (64-bit)
    comp_ptr cptr;   // Compressed pointer (32-bit storage, decompressed when used)
};

/* Test function demonstrating comp_ptr operations */
int test_func(void *_p_test)
{
    struct test_s *ptest = (struct test_s *)_p_test;

    // Normal pointer arithmetic
    ptest->nptr += 1;

    // comp_ptr arithmetic: decompress, add, compress back
    ptest->cptr = (comp_ptr)((void *)ptest->cptr + 2);

    // Comparison: comp_ptr is decompressed to 64-bit before comparison
    if ((void *)ptest->cptr > ptest->nptr) {
        return 1;
    } else if ((void *)ptest->cptr == ptest->nptr) {
        return 0;
    } else {
        return -1;
    }
}

/* Test function with local variables */
int test_func2(void)
{
    int a[3] = {233, 234, 235};
    struct test_s *ptr_test = (struct test_s *)malloc(sizeof(struct test_s));

    // Store pointer to comp_ptr - triggers compression
    ptr_test->nptr = a;
    ptr_test->cptr = (comp_ptr)a;

    // Arithmetic on comp_ptr - decompress, add, compress
    ptr_test->cptr = (comp_ptr)((void *)ptr_test->cptr + 1);

    // Compare decompressed cptr with nptr
    if ((void *)ptr_test->cptr > ptr_test->nptr)
        return 0;

    free(ptr_test);
    return -1;
}

int main(void)
{
    struct test_s *ptr_test = (struct test_s *)malloc(sizeof(struct test_s));
    int a[3] = {233, 234, 235};

    ptr_test->nptr = a;
    ptr_test->cptr = (comp_ptr)a;  // Store pointer - triggers compression

    int ret = test_func(ptr_test);
    int ret2 = test_func2();

    printf("<dbg>; ptr_test@%p\n", ptr_test);
    printf("<dbg>; nptr@%p, content:%p, value:%d\n", 
           &ptr_test->nptr, ptr_test->nptr, ((int *)(ptr_test->nptr))[2]);
    printf("<dbg>; nptr+1 content:%p, value:%d\n", 
           ptr_test->nptr + 1, *((int *)(ptr_test->nptr + 1)));

    // comp_ptr is decompressed to pointer before dereference
    printf("<dbg>; cptr@%p, content:0x%x\n", 
           &ptr_test->cptr, ptr_test->cptr);
    printf("<dbg>; cptr dereference value:%d\n", 
           *((int *)(void *)ptr_test->cptr));
    printf("<dbg>; cptr+1 dereference value:%d\n", 
           *((int *)((void *)ptr_test->cptr + 1)));

    printf("<ret>: return is = %d\n", ret);
    printf("<ret2>: return2 is = %d\n", ret2);

    free(ptr_test);
    return 0;
}
