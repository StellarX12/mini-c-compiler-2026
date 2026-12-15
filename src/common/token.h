// #13 的 Token 部分，暂时用于测试。
// #13 正式词法头文件设计好以后，要核对字段是否一致，以及序列末尾的 EOF 怎么表示，仓库里只保留一份定义，不能两份并存
// =============================================================================
//  slr-parser-phase-5：【运行移进归约分析】，词法与语法模块共用的单词及起始位置。
#pragma once
#include <string>

struct Token {
    std::string kind;
    std::string lexeme;
    int line = 1;
    int column = 1;
};
