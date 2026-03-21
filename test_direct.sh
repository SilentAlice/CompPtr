#!/bin/bash
# Direct compilation test using clang with LLVM pass plugin

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/build"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

# Check for plugins
if [ ! -f "${BUILD_DIR}/llvm-plugin/libCompPtrLLVMPlugin.so" ]; then
    echo -e "${RED}Error: LLVM plugin not found. Run ./build.sh first.${NC}"
    exit 1
fi

LLVM_PLUGIN="${BUILD_DIR}/llvm-plugin/libCompPtrLLVMPlugin.so"
BASE_ADDR=0x100000000

echo -e "${BLUE}=== CompPtr Direct Compilation Test ===${NC}"
echo ""

# Test function
run_test() {
    local name=$1
    local src=$2
    local extra_flags=$3
    
    echo -e "${YELLOW}Test: ${name}${NC}"
    
    local out_base="${BUILD_DIR}/${name}"
    
    # Compile with pass plugin
    echo "  Compiling with comp_ptr pass..."
    clang -O1 -g0 -I"${SCRIPT_DIR}/include" \
          -fpass-plugin="${LLVM_PLUGIN}" \
          -mllvm -comp-ptr-base="${BASE_ADDR}" \
          -mllvm -comp-ptr-verbose \
          ${extra_flags} \
          "${src}" -o "${out_base}" 2>&1 | tee "${out_base}.log" | grep -E "\[CompPtr\]|PASS|FAIL|Error" || true
    
    # Check if binary was created
    if [ -f "${out_base}" ]; then
        echo -e "${GREEN}  Binary created: ${out_base}${NC}"
        
        # Disassemble and look for patterns
        echo "  Disassembling..."
        aarch64-linux-gnu-objdump -d "${out_base}" > "${out_base}.dis" 2>/dev/null || \
            objdump -d "${out_base}" > "${out_base}.dis" 2>/dev/null || \
            llvm-objdump -d "${out_base}" > "${out_base}.dis" 2>/dev/null || true
        
        if [ -f "${out_base}.dis" ]; then
            # Look for patterns:
            # - lsl with #3 (shift left by 3)
            # - add with large immediate (BASE address)
            # - lsr with #3 (shift right by 3)
            # - movk with 0x1, lsl #32 (setting up upper 32 bits)
            
            local patterns=$(grep -c "lsl.*#3\|lsr.*#3\|movk.*0x1.*lsl #32\|add.*0x100000000" "${out_base}.dis" 2>/dev/null || echo "0")
            
            if [ "$patterns" -gt 0 ]; then
                echo -e "${GREEN}  Found ${patterns} compression/decompression patterns${NC}"
                echo "  Sample instructions:"
                grep -E "lsl.*#3|lsr.*#3|movk.*0x1.*lsl #32|add.*x.*#.*,#32" "${out_base}.dis" 2>/dev/null | head -5 | sed 's/^/    /'
            else
                echo -e "${YELLOW}  No obvious compression patterns found (may be optimized or test doesn't trigger)${NC}"
            fi
        fi
        
        # Try to run (may not work if not on arm64)
        echo "  Attempting to run..."
        if qemu-aarch64-static "${out_base}" 2>/dev/null; then
            echo -e "${GREEN}  Execution successful${NC}"
        else
            echo -e "${YELLOW}  Could not execute (expected if not on ARM64 or qemu not available)${NC}"
        fi
    else
        echo -e "${RED}  Binary creation failed${NC}"
    fi
    
    echo ""
}

# Alternative: use opt for more control
test_with_opt() {
    local name=$1
    local src=$2
    
    echo -e "${YELLOW}Test with opt: ${name}${NC}"
    
    local out_base="${BUILD_DIR}/${name}_opt"
    
    # Step 1: Compile to LLVM IR
    echo "  1. Generating LLVM IR..."
    clang -S -emit-llvm -O1 -I"${SCRIPT_DIR}/include" \
          "${src}" -o "${out_base}.ll" 2>/dev/null
    
    # Step 2: Run pass
    echo "  2. Running comp_ptr pass..."
    opt -load-pass-plugin="${LLVM_PLUGIN}" \
        -passes=comp-ptr \
        -comp-ptr-base="${BASE_ADDR}" \
        -comp-ptr-verbose \
        "${out_base}.ll" -o "${out_base}.bc" 2>&1 | tee "${out_base}_pass.log" | grep -E "\[CompPtr\]|Processing|Found|Transforming" || true
    
    # Step 3: Generate assembly
    echo "  3. Generating ARM64 assembly..."
    llc -march=aarch64 -O1 "${out_base}.bc" -o "${out_base}.s" 2>/dev/null
    
    # Show relevant parts
    if [ -f "${out_base}.s" ]; then
        echo "  Generated assembly (compression related):"
        grep -E "lsl|lsr|movk|add.*x|sub.*x" "${out_base}.s" 2>/dev/null | head -10 | sed 's/^/    /' || true
    fi
    
    echo ""
}

# Main tests
cd "${SCRIPT_DIR}"

# Clean old results
rm -f "${BUILD_DIR}"/*.dis "${BUILD_DIR}"/*.log "${BUILD_DIR}"/*.ll "${BUILD_DIR}"/*.bc "${BUILD_DIR}"/*.s

# Test with direct compilation
echo -e "${BLUE}--- Direct Compilation Tests ---${NC}"
run_test "test_basic" "${SCRIPT_DIR}/tests/test_basic.c" ""

# Test with opt pipeline
echo -e "${BLUE}--- Opt Pipeline Tests ---${NC}"
test_with_opt "test_basic" "${SCRIPT_DIR}/tests/test_basic.c"
test_with_opt "test_arith" "${SCRIPT_DIR}/tests/test_arith.c"
test_with_opt "test_cmp" "${SCRIPT_DIR}/tests/test_cmp.c"
test_with_opt "test_struct" "${SCRIPT_DIR}/tests/test_struct.c"
test_with_opt "test_hello" "${SCRIPT_DIR}/tests/test_hello.c"

echo -e "${BLUE}=== Test Summary ===${NC}"
echo "Output files in: ${BUILD_DIR}/"
echo "  *.ll - LLVM IR before transformation"
echo "  *_opt.ll - LLVM IR after transformation"  
echo "  *_opt.s - ARM64 assembly"
echo "  *.dis - Disassembled binary"
echo ""
echo "To examine the transformation:"
echo "  diff ${BUILD_DIR}/test_basic.ll ${BUILD_DIR}/test_basic_opt.ll 2>/dev/null || true"
echo "  cat ${BUILD_DIR}/test_basic_opt.s"
