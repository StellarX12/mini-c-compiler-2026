cmake_minimum_required(VERSION 3.16)
project(mini_c LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/bin")
endforeach()
if(MSVC)
    add_compile_options(/utf-8 /W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(mini_c_parser
    src/parser/grammar.cpp
    src/parser/first_follow.cpp
    src/parser/lr0.cpp
    src/parser/slr_table.cpp
    src/parser/semantic.cpp
    src/parser/parser.cpp
)
target_include_directories(mini_c_parser PUBLIC src)

add_library(mini_c_ast src/ast/ast.cpp)
target_include_directories(mini_c_ast PUBLIC src)

add_library(mini_c_ir src/ir/ir.cpp)
target_include_directories(mini_c_ir PUBLIC src)

# 统一入口链接四个模块，独立的语法、AST 和 IR 测试仍可单独构建。
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/lexer/lexer.cpp")
    add_library(mini_c_lexer src/lexer/lexer.cpp)
    target_include_directories(mini_c_lexer PUBLIC src)

    add_executable(lexer-demo src/lexer/main.cpp)
    target_link_libraries(lexer-demo PRIVATE mini_c_lexer)

    add_executable(mini-c src/main.cpp)
    target_link_libraries(mini-c PRIVATE mini_c_lexer mini_c_parser mini_c_ast mini_c_ir)
    if(MINGW)
        target_link_options(mini-c PRIVATE -municode)
    endif()
else()
    message(STATUS "Lexer sources are unavailable. Building AST, parser and IR only.")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(parser_test tests/parser/parser_test.cpp)
    target_link_libraries(parser_test PRIVATE mini_c_parser)
    add_test(NAME parser_test COMMAND parser_test)

    # slr-final-phase-3：【生成器验证】，验证规则再生成、冲突和输出失败。
    add_executable(parser_generator_test tests/parser/generator_test.cpp)
    target_link_libraries(parser_generator_test PRIVATE mini_c_parser mini_c_ast)
    add_test(NAME parser_generator_test COMMAND parser_generator_test)
    set_tests_properties(parser_generator_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

    add_executable(ir_test tests/ir/ir_test.cpp)
    target_link_libraries(ir_test PRIVATE mini_c_ir)
    add_test(NAME ir_test COMMAND ir_test)

    add_executable(ast_test tests/ast/ast_test.cpp)
    target_link_libraries(ast_test PRIVATE mini_c_ast mini_c_parser)
    add_test(NAME ast_test COMMAND ast_test)

    set_tests_properties(parser_test ir_test ast_test PROPERTIES
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

    if(TARGET mini_c_lexer)
        add_executable(lexer_test tests/lexer/lexer_test.cpp)
        target_link_libraries(lexer_test PRIVATE mini_c_lexer)
        add_test(NAME lexer_test COMMAND lexer_test)
        set_tests_properties(lexer_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

        # slr-final-phase-4：【完整语法验收】，复用正式扫描器和 AST，单独验证语法输出。
        add_executable(parser_final_test tests/parser/final_test.cpp)
        target_link_libraries(parser_final_test PRIVATE mini_c_lexer mini_c_parser mini_c_ast)
        add_test(NAME parser_final_test COMMAND parser_final_test)
        set_tests_properties(parser_final_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

        add_executable(ast_source_test tests/ast/source_test.cpp)
        target_link_libraries(ast_source_test PRIVATE mini_c_lexer mini_c_parser mini_c_ast mini_c_ir)
        add_test(NAME ast_source_test COMMAND ast_source_test)
        set_tests_properties(ast_source_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

        add_test(NAME compiler_cli_test
            COMMAND "${CMAKE_COMMAND}" "-DCOMPILER=$<TARGET_FILE:mini-c>"
                    "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli-tests"
                    -P "${PROJECT_SOURCE_DIR}/tests/ir/check_cli.cmake")
        set_tests_properties(compiler_cli_test PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    endif()
endif()
