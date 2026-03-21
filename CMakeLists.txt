cmake_minimum_required(VERSION 3.16)
project(CompPtrPlugin VERSION 1.0.0 LANGUAGES CXX C)

# C++17 required for LLVM
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find LLVM
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "LLVM dir: ${LLVM_DIR}")

# Include LLVM directories
include_directories(${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})

# Export compile commands for debugging
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Check if clang libraries are available
if(EXISTS "${LLVM_LIBRARY_DIR}/libclangBasic.a" OR 
   EXISTS "${LLVM_LIBRARY_DIR}/libclangBasic.so")
    find_package(Clang CONFIG QUIET)
    if(Clang_FOUND)
        message(STATUS "Found Clang: ${Clang_DIR}")
        include_directories(${CLANG_INCLUDE_DIRS})
        add_subdirectory(clang-plugin)
    else()
        message(WARNING "Clang CMake config not found - skipping clang plugin")
    endif()
else()
    message(WARNING "Clang libraries not found - skipping clang plugin")
endif()

# Subdirectories
add_subdirectory(llvm-plugin)

# Testing
enable_testing()
add_subdirectory(tests)
