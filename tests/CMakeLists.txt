# Tests for comp_ptr

# Simple test program
add_executable(test_basic test_basic.c)
target_include_directories(test_basic PRIVATE ${CMAKE_SOURCE_DIR}/include)

# Test with pointer arithmetic
add_executable(test_arith test_arith.c)
target_include_directories(test_arith PRIVATE ${CMAKE_SOURCE_DIR}/include)

# Test with comparisons
add_executable(test_cmp test_cmp.c)
target_include_directories(test_cmp PRIVATE ${CMAKE_SOURCE_DIR}/include)

# Test with arrays/structs
add_executable(test_struct test_struct.c)
target_include_directories(test_struct PRIVATE ${CMAKE_SOURCE_DIR}/include)

add_executable(test_hello test_hello.c)
target_include_directories(test_hello PRIVATE ${CMAKE_SOURCE_DIR}/include)


# Install test sources
install(FILES 
    test_basic.c
    test_arith.c
    test_cmp.c
    test_struct.c
    test_hello.c
    DESTINATION share/comp_ptr/tests
)

# Custom target to run tests with the plugin
add_custom_target(run-tests
    COMMAND ${CMAKE_SOURCE_DIR}/tests/run_tests.sh
    DEPENDS CompPtrClangPlugin CompPtrLLVMPlugin
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Running comp_ptr tests"
)
