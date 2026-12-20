#pragma once

#include "ir.h"
#include <cstddef>

// 每次调用 generateIr 都创建一个新对象，同一棵树共用一套编号。
class IrBuilder {
public:
    std::vector<Quadruple> code;

    std::string newTemp() {
        return "%t" + std::to_string(nextTemp++);
    }

    std::string newLabel() {
        return "@L" + std::to_string(nextLabel++);
    }

    void emit(const std::string& op, const std::string& arg1,
              const std::string& arg2, const std::string& result) {
        code.push_back({op, arg1, arg2, result});
    }

private:
    std::size_t nextTemp = 1;
    std::size_t nextLabel = 1;
};
