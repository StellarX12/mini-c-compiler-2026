cmake_minimum_required(VERSION 3.16)
project(mini-c LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(lexer-demo
    src/lexer/main.cpp
    src/lexer/lexer.cpp
)
target_include_directories(lexer-demo PRIVATE ${CMAKE_SOURCE_DIR}/src)

if(MSVC)
    target_compile_options(lexer-demo PRIVATE /utf-8)
endif()

set_target_properties(lexer-demo PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
)
