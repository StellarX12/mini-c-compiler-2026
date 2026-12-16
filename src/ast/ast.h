// 语法归约、可视化和三地址代码共用的节点定义。
#pragma once
#include <iosfwd>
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

// 不修改 AST；空根、空子节点、环和输出失败时抛出 std::runtime_error。
void printAst(const Ast& root, std::ostream& output);
void exportAstDot(const Ast& root, const std::string& outputPath);
// 直接导出可用浏览器打开的树图，不依赖外部绘图程序。
void exportAstSvg(const Ast& root, const std::string& outputPath);
