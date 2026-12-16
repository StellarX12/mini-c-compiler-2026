// 跨模块 Result 和 Diagnostic，按 #9 集成设计补齐
// =================================================================
//  slr-parser-phase-1：【编写文法文件】，各编译阶段共用的结果与错误位置。
#pragma once

#include <string>
#include <variant>

struct Diagnostic {
    std::string message;
    int line = 0;
    int column = 0;
};

template<class T>
using Result = std::variant<T, Diagnostic>;
