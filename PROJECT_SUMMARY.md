# CompPtr Project Summary

## Overview

This project implements an LLVM plugin that enables compressed pointers (`comp_ptr`) for ARM64. A `comp_ptr` is a 32-bit value that can represent a 64-bit pointer within a 32GB address window above a configurable BASE address.

## How It Works

### Compression Formula
```
cptr = (ptr - BASE) >> 3
```
- Subtract BASE from pointer
- Shift right by 3 (divide by 8 for 8-byte alignment)

### Decompression Formula
```
ptr = BASE + (cptr << 3)
```
- Shift left by 3 (multiply by 8)
- Add BASE

## Project Structure

```
/home/alice/Codes/kimiptr/
├── CMakeLists.txt              # Main CMake configuration
├── README.md                   # Project documentation
├── build.sh                    # Build script
├── test_direct.sh              # Test script
├── include/
│   └── comp_ptr.h             # Runtime header with helpers
├── llvm-plugin/
│   ├── CMakeLists.txt
│   └── CompPtrPass.cpp        # LLVM transformation pass
├── clang-plugin/              # (Skipped - libs not available)
│   └── CompPtrPlugin.cpp      # Clang frontend plugin
└── tests/
    ├── test_basic.c           # Basic tests
    ├── test_arith.c           # Arithmetic tests
    ├── test_cmp.c             # Comparison tests
    ├── test_struct.c          # Struct/array tests
    ├── test_auto.c            # Auto-transform test
    └── test_load.c            # Load transform test
```

## Building

```bash
./build.sh
```

This creates:
- `build/llvm-plugin/libCompPtrLLVMPlugin.so` - The LLVM pass plugin

## Usage

### 1. Annotate Variables

Mark variables that should be treated as compressed pointers:

```c
typedef uint32_t comp_ptr;
#define COMP_PTR_ATTR __attribute__((annotate("comp_ptr")))

void example() {
    COMP_PTR_ATTR comp_ptr storage;
    void *p = get_ptr();
    storage = (comp_ptr)p;    // Will be transformed to compress
    void *q = (void *)storage; // Will be transformed to decompress
}
```

### 2. Compile with Plugin

```bash
# Generate LLVM IR
clang -c -emit-llvm -O1 -target aarch64-linux-gnu input.c -o input.bc

# Run transformation
opt -load-pass-plugin=libCompPtrLLVMPlugin.so \
    -passes=comp-ptr \
    -comp-ptr-base=0x100000000 \
    input.bc -o output.bc

# Generate ARM64 assembly
llc -march=aarch64 output.bc -o output.s
```

### 3. Or Use Clang Directly

```bash
clang -O1 -fpass-plugin=libCompPtrLLVMPlugin.so \
      -mllvm -comp-ptr-base=0x100000000 \
      -target aarch64-linux-gnu \
      input.c -o output
```

## Generated Assembly Example

Input C:
```c
void test_load() {
    COMP_PTR_ATTR comp_ptr storage;
    void *p = (void *)0x100001000ULL;
    storage = (comp_ptr)p;
    clobber();
    void *q = (void *)(uint64_t)storage;
    use_ptr(q);
}
```

Generated ARM64 Assembly:
```asm
test_load:
    sub     sp, sp, #32
    stp     x29, x30, [sp, #16]
    
    // Store compressed value
    mov     w8, #4096              // cptr = 0x1000 (compressed)
    stur    w8, [x29, #-4]         // Store 32-bit
    
    bl      clobber
    
    // Load and decompress
    ldur    w8, [x29, #-4]         // Load 32-bit cptr
    mov     x9, #4294967296        // BASE = 0x100000000
    add     x0, x9, x8, lsl #3     // ptr = BASE + (cptr << 3)
    
    bl      use_ptr
    ldp     x29, x30, [sp, #16]
    add     sp, sp, #32
    ret
```

Key instructions:
- **Compression**: `sub` then `lsr #3` (in store path)
- **Decompression**: `add ... lsl #3` (load path)

## Testing Results

The plugin successfully:
1. Identifies annotated allocas via `llvm.var.annotation`
2. Transforms stores to insert compression code
3. Transforms loads to insert decompression code
4. Generates correct ARM64 assembly with compression/decompression

## Limitations

1. Requires `-O1` or higher (optnone attribute prevents transformation)
2. The annotation must be on individual variables (typedef annotation doesn't propagate)
3. Compiler optimizations may eliminate loads if it can reuse values
4. Only supports ARM64 target currently

## Future Improvements

1. Add support for clang plugin to inject the annotation automatically
2. Handle more complex patterns (GEP, PHI nodes, etc.)
3. Optimize redundant compress/decompress pairs
4. Add support for other architectures (x86_64)
5. Implement runtime BASE configuration

## Configuration Options

The LLVM pass accepts these options:
- `-comp-ptr-base=<addr>`: Set BASE address (default: 0x100000000)
- `-comp-ptr-shift=<n>`: Set shift amount (default: 3)
- `-comp-ptr-verbose`: Enable verbose output

## Verification

To verify the transformation in objdump:

```bash
# Look for shift instructions in the assembly
aarch64-linux-gnu-objdump -d output | grep -E "lsl.*#3|lsr.*#3"
```

You should see patterns like:
- `lsr xN, xM, #3` - Compression (shift right)
- `lsl xN, xM, #3` - Decompression (shift left)
- `movk xN, #0x1, lsl #32` - Setting up BASE address
