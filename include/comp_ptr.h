/*
 * comp_ptr.h - Compressed Pointer Type for ARM64
 * 
 * This header provides the comp_ptr type and operations.
 * 
 * For automatic transformation by the LLVM plugin:
 * 1. Define comp_ptr as uint32_t (not struct)
 * 2. Use COMP_PTR_STORE and COMP_PTR_LOAD macros
 * 3. The LLVM pass will transform the loads/stores
 * 
 * For manual compression (no plugin needed):
 * 1. Use comp_ptr_compress() and comp_ptr_decompress()
 */

#ifndef COMP_PTR_H
#define COMP_PTR_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef COMP_PTR_BASE
#define COMP_PTR_BASE 0x100000000ULL
#endif

#ifndef COMP_PTR_SHIFT
#define COMP_PTR_SHIFT 3
#endif

/*
 * comp_ptr type definition
 * 
 * IMPORTANT: For LLVM plugin transformation to work, comp_ptr must be
 * a simple typedef, not a struct. The plugin recognizes stores/loads
 * through annotated pointers.
 */
typedef uint32_t comp_ptr;

/*
 * Manual compression/decompression functions
 * Use these when not using the LLVM plugin
 */

static inline comp_ptr comp_ptr_compress(const void *ptr) {
    if (ptr == NULL) return 0;
    return (uint32_t)(((uint64_t)ptr - COMP_PTR_BASE) >> COMP_PTR_SHIFT);
}

static inline void *comp_ptr_decompress(comp_ptr cptr) {
    if (cptr == 0) return NULL;
    return (void *)(COMP_PTR_BASE + ((uint64_t)cptr << COMP_PTR_SHIFT));
}

/*
 * Annotated pointer type for LLVM plugin
 * 
 * Usage:
 *   struct Node {
 *       int value;
 *       COMP_PTR_FIELD(next);
 *   };
 * 
 *   struct Node *node = malloc(...);
 *   COMP_PTR_STORE(&node->next, other_node);  // Compressed store
 *   struct Node *next = COMP_PTR_LOAD(&node->next);  // Decompressed load
 */

#define COMP_PTR_FIELD(name) \
    comp_ptr __attribute__((annotate("comp_ptr"))) name

#define COMP_PTR_STORE(field_ptr, ptr_val) \
    do { *(field_ptr) = comp_ptr_compress(ptr_val); } while(0)

#define COMP_PTR_LOAD(field_ptr) \
    comp_ptr_decompress(*(field_ptr))

/*
 * Arithmetic and comparison helpers
 */

static inline comp_ptr comp_ptr_add(comp_ptr cptr, size_t n) {
    return cptr + (comp_ptr)n;
}

static inline comp_ptr comp_ptr_sub(comp_ptr cptr, size_t n) {
    return cptr - (comp_ptr)n;
}

static inline ptrdiff_t comp_ptr_diff(comp_ptr a, comp_ptr b) {
    return (ptrdiff_t)a - (ptrdiff_t)b;
}

static inline int comp_ptr_is_null(comp_ptr cptr) {
    return cptr == 0;
}

#define COMP_PTR_NULL 0

#ifdef __cplusplus
}
#endif

#endif /* COMP_PTR_H */
