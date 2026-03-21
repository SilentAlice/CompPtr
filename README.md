# CompPtr - Compressed Pointer for ARM64

**Save 50% memory on pointer fields by compressing 64-bit pointers to 32 bits.**

## Overview

CompPtr enables compressed pointers for ARM64, allowing 32-bit storage of 64-bit pointers within a 32GB address window.

- **32-bit storage** for 64-bit pointers
- **Automatic compression/decompression** via LLVM plugin
- **32GB addressable range** above configurable BASE
- **Zero runtime overhead** - all transformations at compile time

## Quick Start

```bash
# Build
cd build && make -j$(nproc)

# Test
./test_direct.sh
```

## How It Works

### Compression Formula
```
cptr = (ptr - BASE) >> 3
```

### Decompression Formula
```
ptr = BASE + (cptr << 3)
```

### Generated Assembly
```asm
; Store (compress)
lsr     x8, x8, #3              ; >> 3
stur    w8, [sp, #8]            ; store 32-bit

; Load (decompress)
ldur    w8, [sp, #8]            ; load 32-bit
add     x0, x9, x8, lsl #3      ; BASE + (cptr << 3)
```

## Usage

### Method 1: LLVM Plugin (Recommended)

```c
typedef uint32_t comp_ptr;
#define COMP_PTR comp_ptr __attribute__((annotate("comp_ptr")))

void test() {
    COMP_PTR storage;
    void *p = get_ptr();
    
    // Store - automatically compressed
    *(uint32_t *)&storage = (uint32_t)(uintptr_t)p;
    
    // Load - automatically decompressed
    uint32_t val = storage;
    void *q = (void *)(uintptr_t)val;
}
```

Compile with LLVM plugin:
```bash
clang -c -emit-llvm -O1 test.c -o test.bc
opt -load-pass-plugin=libCompPtrLLVMPlugin.so -passes=comp-ptr test.bc -o test_opt.bc
llc -march=aarch64 test_opt.bc -o test.s
```

### Method 2: Manual API

```c
#include "comp_ptr.h"

struct Node {
    int value;
    comp_ptr next;
};

node->next = comp_ptr_compress(next);
struct Node *n = comp_ptr_decompress(node->next);
```

## Documentation

- **[PROJECT_STATUS.md](PROJECT_STATUS.md)** - Current build status and verification
- **[FINAL_SUMMARY.md](FINAL_SUMMARY.md)** - Detailed usage guide
- **[include/comp_ptr.h](include/comp_ptr.h)** - API reference

## Components

| Component | File | Status |
|-----------|------|--------|
| LLVM Pass | `llvm-plugin/CompPtrPass.cpp` | ✅ Working |
| Clang Plugin | `clang-plugin/CompPtrPlugin.cpp` | ✅ Optional |
| Header API | `include/comp_ptr.h` | ✅ Working |

## Memory Savings

```c
struct Node { int value; void *next; };      // 16 bytes
struct Node { int value; comp_ptr next; };   // 8 bytes
// 50% savings!
```

## Requirements

- LLVM 18+
- ARM64 target (for assembly)
- C compiler with `__attribute__((annotate()))` support

## License

MIT License
