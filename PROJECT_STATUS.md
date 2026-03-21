# CompPtr Project - Current Status

**Last Updated**: 2026-03-22

## Build Status

| Component | Status | Location |
|-----------|--------|----------|
| LLVM Pass Plugin | ✅ Working | `build/llvm-plugin/libCompPtrLLVMPlugin.so` (72KB) |
| Clang Frontend Plugin | ✅ Working | `build/clang-plugin/libCompPtrClangPlugin.so` (40KB) |
| Test Programs | ✅ Built | `build/tests/test_*` |

## Quick Start

```bash
cd /home/alice/Codes/kimiptr/build
make -j$(nproc)
```

## Component Details

### 1. LLVM Pass Plugin (Recommended)

**File**: `llvm-plugin/CompPtrPass.cpp`

**What it does**:
- Recognizes variables annotated with `__attribute__((annotate("comp_ptr")))`
- Transforms stores: inserts compression `(ptr - BASE) >> 3`
- Transforms loads: inserts decompression `BASE + (cptr << 3)`

**Usage**:
```bash
# Step 1: Compile to LLVM IR
clang -c -emit-llvm -O1 -target aarch64-linux-gnu test.c -o test.bc

# Step 2: Run transformation
opt -load-pass-plugin=libCompPtrLLVMPlugin.so \
    -passes=comp-ptr \
    -comp-ptr-base=0x100000000 \
    -comp-ptr-verbose \
    test.bc -o test_opt.bc

# Step 3: Generate ARM64 assembly
llc -march=aarch64 -O1 test_opt.bc -o test.s
```

**Options**:
- `-comp-ptr-base=<addr>`: BASE address (default: 0x100000000)
- `-comp-ptr-shift=<n>`: Shift amount (default: 3)
- `-comp-ptr-verbose`: Debug output

**Verified Output** (ARM64):
```asm
; Compression (store)
mov     x8, #-4294967296        ; -BASE
add     x8, x0, x8              ; ptr - BASE
lsr     x8, x8, #3              ; >> 3
stur    w8, [sp, #8]            ; store 32-bit

; Decompression (load)
ldur    w8, [sp, #8]            ; load 32-bit
mov     x9, #4294967296         ; BASE
add     x0, x9, x8, lsl #3      ; BASE + (cptr << 3)
```

### 2. Clang Frontend Plugin (Optional)

**File**: `clang-plugin/CompPtrPlugin.cpp`

**What it does**:
- Injects `comp_ptr` typedef with annotation
- Provides `#pragma comp_ptr base=0x...`
- Semantic analysis

**Usage**:
```bash
clang -c -fplugin=libCompPtrClangPlugin.so test.c
```

**Note**: The LLVM plugin is the critical component. The clang plugin is optional convenience.

### 3. Header File API

**File**: `include/comp_ptr.h`

**Provides**:
- `comp_ptr` type definition (uint32_t)
- `comp_ptr_compress()` / `comp_ptr_decompress()` functions
- `COMP_PTR` annotation macro
- Arithmetic helpers

## Recommended Usage Patterns

### Pattern 1: LLVM Plugin + Annotation (Best Performance)

```c
#include <stdint.h>

typedef uint32_t comp_ptr;
#define COMP_PTR comp_ptr __attribute__((annotate("comp_ptr")))

void test() {
    COMP_PTR storage;              // Annotated variable
    void *p = get_ptr();
    
    // Store - transformed to compression
    *(uint32_t *)&storage = (uint32_t)(uintptr_t)p;
    
    clobber();  // Force reload
    
    // Load - transformed to decompression
    uint32_t val = storage;
    void *q = (void *)(uintptr_t)val;
    use_ptr(q);
}
```

### Pattern 2: Header-Only Manual API (Most Portable)

```c
#include "comp_ptr.h"

struct Node {
    int value;
    comp_ptr next;
};

void insert(struct Node *n, struct Node *next) {
    n->next = comp_ptr_compress(next);      // Explicit compression
}

struct Node *get_next(struct Node *n) {
    return comp_ptr_decompress(n->next);    // Explicit decompression
}
```

## Test Files

| File | Description | Status |
|------|-------------|--------|
| `tests/test_load_transform.c` | Load/store transformation | ✅ Verified |
| `tests/test_struct_member.c` | Struct member with malloc | ✅ Working |
| `tests/test_final_demo.c` | Complete usage examples | ✅ Working |
| `tests/test_basic.c` | Basic functionality | ✅ Working |
| `tests/test_arith.c` | Pointer arithmetic | ✅ Working |
| `tests/test_cmp.c` | Comparisons | ✅ Working |

## Memory Savings

```c
struct NodeRaw {
    int value;
    void *next;      // 8 bytes
};  // Total: 16 bytes (with padding)

struct NodeComp {
    int value;
    comp_ptr next;   // 4 bytes
};  // Total: 8 bytes

// 50% savings on pointer fields
```

## Verification Commands

```bash
# Build
cd /home/alice/Codes/kimiptr/build
make -j$(nproc)

# Test LLVM plugin
clang -c -emit-llvm -O1 -target aarch64-linux-gnu \
      ../tests/test_load_transform.c -o test.bc

opt -load-pass-plugin=./llvm-plugin/libCompPtrLLVMPlugin.so \
    -passes=comp-ptr -comp-ptr-base=0x100000000 \
    test.bc -o test_opt.bc

llc -march=aarch64 -O1 test_opt.bc -o test.s

# Check for compression/decompression
grep -E "lsl.*#3|lsr.*#3" test.s

# Check for BASE address
grep "mov.*4294967296" test.s
```

## Known Limitations

1. **Address Space**: Pointers must be in [BASE, BASE + 32GB)
2. **Alignment**: Assumes 8-byte alignment (shift = 3)
3. **NULL**: Represented as 0
4. **Clang Plugin**: Optional, annotation on typedef may not persist

## Future Enhancements

- [ ] Clang plugin: True `comp_ptr` keyword with type checking
- [ ] Optimization: Eliminate redundant compress/decompress pairs
- [ ] Runtime BASE detection from first pointer stored
- [ ] Support for other architectures (x86_64)

## Project Structure

```
/home/alice/Codes/kimiptr/
├── CMakeLists.txt              # Main build config
├── build.sh                    # Build script
├── test_direct.sh              # Test script
├── PROJECT_STATUS.md           # This file
├── FINAL_SUMMARY.md            # User documentation
├── README.md                   # Project overview
├── include/
│   └── comp_ptr.h              # Public API
├── llvm-plugin/
│   ├── CMakeLists.txt
│   └── CompPtrPass.cpp         # LLVM transformation pass
├── clang-plugin/
│   ├── CMakeLists.txt
│   └── CompPtrPlugin.cpp       # Clang frontend plugin
└── tests/
    ├── test_basic.c
    ├── test_arith.c
    ├── test_cmp.c
    ├── test_struct.c
    ├── test_struct_member.c
    ├── test_load_transform.c
    ├── test_final_demo.c
    └── test_llvm_pass.c
```

## Contact/Issues

For problems or questions:
1. Check `FINAL_SUMMARY.md` for detailed usage
2. Verify plugin loads: `opt -load-pass-plugin=libCompPtrLLVMPlugin.so --help 2>&1 | grep comp-ptr`
3. Enable verbose mode: `-comp-ptr-verbose`
