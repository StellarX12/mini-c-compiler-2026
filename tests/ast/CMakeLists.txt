cmake_minimum_required(VERSION 3.16)
project(mini_c_ast_checks LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
add_library(ast_visualization "${REPO_ROOT}/src/ast/ast.cpp")
target_include_directories(ast_visualization PUBLIC "${REPO_ROOT}/src")
if(MSVC)
    add_compile_options(/utf-8 /W4)
    target_compile_options(ast_visualization PRIVATE /utf-8 /W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    target_compile_options(ast_visualization PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_executable(ast_demo "${REPO_ROOT}/examples/ast_demo.cpp")
target_link_libraries(ast_demo PRIVATE ast_visualization)
add_library(parser_for_ast
    "${REPO_ROOT}/src/parser/grammar.cpp"
    "${REPO_ROOT}/src/parser/first_follow.cpp"
    "${REPO_ROOT}/src/parser/lr0.cpp"
    "${REPO_ROOT}/src/parser/slr_table.cpp"
    "${REPO_ROOT}/src/parser/semantic.cpp"
    "${REPO_ROOT}/src/parser/parser.cpp")
target_link_libraries(parser_for_ast PUBLIC ast_visualization)
add_executable(ast_test ast_test.cpp)
target_link_libraries(ast_test PRIVATE parser_for_ast)
add_executable(parser_regression "${REPO_ROOT}/tests/parser/parser_test.cpp")
target_link_libraries(parser_regression PRIVATE parser_for_ast)
enable_testing()
add_test(NAME ast_checks COMMAND ast_test)
add_test(NAME parser_regression COMMAND parser_regression)
set_tests_properties(ast_checks parser_regression PROPERTIES WORKING_DIRECTORY "${REPO_ROOT}")
