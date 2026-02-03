cmake_minimum_required(VERSION 3.13)

set(CMAKE_CXX_STANDARD 20)

project(scheme)

set(CMAKE_MODULE_PATH              "${CMAKE_SOURCE_DIR}/cmake")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_EXPORT_COMPILE_COMMANDS  ON)

include(cmake/BuildFlags.cmake)
include(cmake/TestSolution.cmake)

include(FetchContent)

find_package(Catch REQUIRED)

add_subdirectory(allocations_checker)

set(SCHEME_TESTS
    # from tokenizer
    tests/test_tokenizer.cpp

    # from parser
    tests/test_parser.cpp

    # from basic
    tests/test_boolean.cpp
    tests/test_eval.cpp
    tests/test_integer.cpp
    tests/test_list.cpp
    tests/test_fuzzing_2.cpp

    tests/test_symbol.cpp
    tests/test_pair_mut.cpp
    tests/test_control_flow.cpp
    tests/test_lambda.cpp)

add_catch(test_scheme
    ${SCHEME_TESTS})

include(src/sources.cmake)

target_include_directories(scheme PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    common)

target_link_libraries(test_scheme
    scheme
    allocations_checker)

add_executable(scheme_repl repl/main.cpp)
target_link_libraries(scheme_repl scheme)
