#pragma once

#include <string>
#include <variant>

struct Diagnostic {
    std::string message;
    int line = 0;
    int column = 0;
};

template <typename T>
using Result = std::variant<T, Diagnostic>;
