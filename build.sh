#!/bin/bash
# Build script for comp_ptr plugins

set -e

echo "=== Building CompPtr Plugins ==="

# Create build directory
mkdir -p build
cd build

# Configure with CMake
echo "Configuring with CMake..."
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
echo "Building..."
make -j$(nproc)

echo ""
echo "=== Build Complete ==="
echo "Plugins built:"
ls -la clang-plugin/*.so llvm-plugin/*.so 2>/dev/null || true
