#pragma once

#include <string>

struct Token {
    std::string kind;
    std::string lexeme;
    int line = 1;
    int column = 1;
};
