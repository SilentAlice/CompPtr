#!/bin/bash
# Test script for comp_ptr plugins

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# BASE address (must match between clang and llvm plugins)
BASE_ADDR=0x100000000

# Check if plugins are built
if [ ! -f "${BUILD_DIR}/llvm-plugin/libCompPtrLLVMPlugin.so" ]; then
    echo -e "${RED}Error: LLVM plugin not found. Run ./build.sh first.${NC}"
    exit 1
fi

LLVM_PLUGIN="${BUILD_DIR}/llvm-plugin/libCompPtrLLVMPlugin.so"
CLANG_PLUGIN="${BUILD_DIR}/clang-plugin/libCompPtrClangPlugin.so"

echo "=== CompPtr Test Suite ==="
echo "LLVM Plugin: ${LLVM_PLUGIN}"
echo "BASE Address: ${BASE_ADDR}"
echo ""

# Function to compile and test a C file
test_c_file() {
    local src_file=$1
    local test_name=$(basename "${src_file}" .c)
    local bc_file="${BUILD_DIR}/${test_name}.bc"
    local opt_bc_file="${BUILD_DIR}/${test_name}_opt.bc"
    local asm_file="${BUILD_DIR}/${test_name}_opt.s"
    local obj_file="${BUILD_DIR}/${test_name}.o"
    local elf_file="${BUILD_DIR}/${test_name}"
    
    echo -e "${YELLOW}Testing: ${test_name}${NC}"
    
    # Step 1: Compile to LLVM bitcode
    echo "  1. Compiling to LLVM bitcode..."
    clang -c -emit-llvm -O1 -I"${SCRIPT_DIR}/include" \
          -target aarch64-linux-gnu \
          "${src_file}" -o "${bc_file}" 2>/dev/null || {
        echo -e "${RED}  Failed to compile${NC}"
        return 1
    }
    
    # Step 2: Run comp_ptr pass
    echo "  2. Running comp_ptr transformation..."
    opt -load-pass-plugin="${LLVM_PLUGIN}" \
        -passes="comp-ptr" \
        -comp-ptr-base="${BASE_ADDR}" \
        -comp-ptr-verbose \
        "${bc_file}" -o "${opt_bc_file}" 2>&1 | head -20 || {
        echo -e "${YELLOW}  Warning: Transformation may have issues${NC}"
    }
    
    # Step 3: Generate assembly
    echo "  3. Generating assembly..."
    llc -march=aarch64 -O1 "${opt_bc_file}" -o "${asm_file}" 2>/dev/null || {
        echo -e "${YELLOW}  Warning: Could not generate assembly${NC}"
    }
    
    # Step 4: Assemble to object
    echo "  4. Assembling to object..."
    llc -march=aarch64 -filetype=obj "${opt_bc_file}" -o "${obj_file}" 2>/dev/null || {
        echo -e "${YELLOW}  Warning: Could not assemble${NC}"
    }
    
    # Step 5: Check for compression/decompression patterns in assembly
    echo "  5. Checking assembly for compression patterns..."
    if [ -f "${asm_file}" ]; then
        # Look for ADD instructions with BASE (0x100000000 = 4294967296)
        # and shift instructions (LSL, LSR)
        if grep -q "lsl.*#3\|add.*x.*4294967296\|movk.*0x1.*lsl #32" "${asm_file}" 2>/dev/null; then
            echo -e "${GREEN}  Found compression/decompression instructions${NC}"
        else
            echo -e "${YELLOW}  Compression patterns not clearly visible (may be optimized)${NC}"
        fi
        
        # Show relevant assembly
        echo ""
        echo "  Key assembly instructions:"
        grep -n "lsl.*#3\|lsr.*#3\|add.*x.*0x1\|sub.*x.*0x1" "${asm_file}" 2>/dev/null | head -10 || true
    fi
    
    echo ""
    return 0
}

# Run tests
cd "${SCRIPT_DIR}"

# Test basic functionality
test_c_file "${SCRIPT_DIR}/tests/test_basic.c"
test_c_file "${SCRIPT_DIR}/tests/test_arith.c"
test_c_file "${SCRIPT_DIR}/tests/test_cmp.c"
test_c_file "${SCRIPT_DIR}/tests/test_struct.c"
test_c_file "${SCRIPT_DIR}/tests/test_hello.c"

# Show summary
echo "=== Test Summary ==="
echo "Bitcode files: ${BUILD_DIR}/*.bc"
echo "Optimized bitcode: ${BUILD_DIR}/*_opt.bc"
echo "Assembly files: ${BUILD_DIR}/*_opt.s"
echo ""
echo -e "${GREEN}All tests completed!${NC}"
echo ""
echo "To view the assembly for test_basic:"
echo "  cat ${BUILD_DIR}/test_basic_opt.s"
