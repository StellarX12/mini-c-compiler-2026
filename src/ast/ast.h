// #15 的 AstKind、AstNode、Ast 与内联 makeNode
// 换用正式 AST 头及实现时避免重复定义 makeNode。语法的 semantic.cpp 必须保留
// ==========================================================================
//  slr-parser-phase-6：【构造 AST 与语法报错】，语法归约和后端共用的 AST 节点。
#pragma once
#include <memory>
#include <string>
#include <vector>

enum class AstKind {
    Program, Block, VarDecl, Assign, If, While, Read, Write, Binary, Identifier, Number
};

struct AstNode;
using Ast = std::shared_ptr<AstNode>;

struct AstNode {
    AstKind kind;
    std::string text;
    std::vector<Ast> children;
    int line = 1;
    int column = 1;
};

//  slr-parser-phase-6：【构造 AST 与语法报错】，创建带起始位置的节点，子节点由归约动作按顺序填入。
inline Ast makeNode(AstKind kind, const std::string& text = "", int line = 1, int column = 1) {
    return std::make_shared<AstNode>(AstNode{kind, text, {}, line, column});
}
