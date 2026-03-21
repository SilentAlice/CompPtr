# Clang Plugin for comp_ptr

# Create the clang plugin library
add_library(CompPtrClangPlugin SHARED CompPtrPlugin.cpp)

# Set plugin properties
set_target_properties(CompPtrClangPlugin PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
)

# For clang plugins, we should NOT link against LLVM libraries
# because they're already provided by the host (clang)
# We only need the include directories

# Get Clang include directories
if(Clang_FOUND)
    target_include_directories(CompPtrClangPlugin PRIVATE
        ${CLANG_INCLUDE_DIRS}
        ${LLVM_INCLUDE_DIRS}
    )
endif()

# Include directories
target_include_directories(CompPtrClangPlugin PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

# Install target
install(TARGETS CompPtrClangPlugin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)
