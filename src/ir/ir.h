#pragma once

#include "../ast/ast.h"
#include "../common/diagnostic.h"
#include <iosfwd>
#include <string>
#include <vector>

// 未使用的字段在内存中保留空串，写文件时才显示为 "-"。
struct Quadruple {
    std::string op;
    std::string arg1;
    std::string arg2;
    std::string result;
};

Result<std::vector<Quadruple>> generateIr(const Ast& root);
void writeIr(const std::vector<Quadruple>& code, std::ostream& output);
