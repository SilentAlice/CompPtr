# LLVM Plugin for comp_ptr transformation

# Create the LLVM pass plugin
add_library(CompPtrLLVMPlugin SHARED CompPtrPass.cpp)

# Set plugin properties
set_target_properties(CompPtrLLVMPlugin PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
)

# Get LLVM libraries
llvm_map_components_to_libnames(LLVM_LIBS
    Core
    Support
    Analysis
    TransformUtils
    Passes
)

# Link against LLVM shared library if available, otherwise use component libraries
if(LLVM_LINK_LLVM_DYLIB)
    target_link_libraries(CompPtrLLVMPlugin LLVM)
else()
    target_link_libraries(CompPtrLLVMPlugin ${LLVM_LIBS})
endif()

# Include directories
target_include_directories(CompPtrLLVMPlugin PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

# Install target
install(TARGETS CompPtrLLVMPlugin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)
