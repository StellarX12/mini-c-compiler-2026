// 手工构造 ast-demo.mc 对应的树；不代替词法和语法分析。
#include "ast/ast.h"
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    try {
        const auto dir = argc > 1 ? std::filesystem::u8path(argv[1])
                                  : std::filesystem::path("output/ast-demo");
        std::filesystem::create_directories(dir);
        auto root = makeNode(AstKind::Program);
        auto decl = makeNode(AstKind::VarDecl, "a");
        auto assign = makeNode(AstKind::Assign, "a", 2, 1);
        auto add = makeNode(AstKind::Binary, "+", 2, 5);
        auto multiply = makeNode(AstKind::Binary, "*", 2, 9);
        multiply->children = {makeNode(AstKind::Number, "3", 2, 9),
                              makeNode(AstKind::Number, "4", 2, 13)};
        add->children = {makeNode(AstKind::Number, "2", 2, 5), multiply};
        assign->children = {add};
        auto write = makeNode(AstKind::Write, "", 3, 1);
        write->children = {makeNode(AstKind::Identifier, "a", 3, 7)};
        root->children = {decl, assign, write};
        std::ofstream text(dir / "ast.txt");
        printAst(root, text);
        text.close();
        if (!text) throw std::runtime_error("Cannot save ast.txt");
        exportAstDot(root, (dir / "ast.dot").u8string());
        exportAstSvg(root, (dir / "ast.svg").u8string());
        printAst(root, std::cout);
        std::cout << "Saved AST text, DOT and SVG to " << dir << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
