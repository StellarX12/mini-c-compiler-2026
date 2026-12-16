#include "ast/ast.h"
#include "parser/parser.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
std::string read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot read " + path.string());
    return {std::istreambuf_iterator<char>(input), {}};
}
std::string text(const Ast& ast) {
    std::ostringstream out;
    printAst(ast, out);
    return out.str();
}
template<class F> void fails(F action, const std::string& fragment) {
    try { action(); }
    catch (const std::runtime_error& e) {
        check(std::string(e.what()).find(fragment) != std::string::npos, e.what());
        return;
    }
    throw std::runtime_error("Expected failure: " + fragment);
}
template<class T> T success(Result<T> result) {
    if (auto error = std::get_if<Diagnostic>(&result)) throw std::runtime_error(error->message);
    return std::move(std::get<T>(result));
}
// 手工提供 Token，不是词法分析器，避免本次测试依赖尚未合入的词法模块。
std::vector<Token> tokens(const std::string& words) {
    std::istringstream input(words);
    std::vector<Token> result;
    int column = 1;
    for (std::string word; input >> word;) {
        auto kind = word;
        if (word == "a" || word == "b") kind = "IDENT";
        if (word.front() >= '0' && word.front() <= '9') kind = "NUMBER";
        result.push_back({kind, word, 1, column});
        column += static_cast<int>(word.size()) + 1;
    }
    result.push_back({"EOF", "", 1, column});
    return result;
}
}

int main() {
    try {
        const std::filesystem::path dir = "tmp/build/ast-test";
        std::filesystem::create_directories(dir);
        auto config = success(buildParser("rules/grammar.txt"));
        auto root = success(parse(config, tokens("int a ; a = 2 + 3 * 4 ; write ( a ) ;"))).root;
        auto expected = read("tests/expected/ast-demo.txt");
        // Git 在 Windows 可能将预期文件检出为 CRLF。
        std::string normalized;
        for (char c : expected) if (c != '\r') normalized += c;
        check(text(root) == normalized, "parser AST/text differs from expected");
        check(root->children[1]->children[0]->children[1]->kind == AstKind::Binary,
              "multiplication precedence");
        exportAstDot(root, (dir / "parsed.dot").string());
        exportAstSvg(root, (dir / "parsed.svg").string());
        check(read(dir / "parsed.dot").find("n0 -> n1;") != std::string::npos, "DOT edge");
        const auto snapshot = text(root);
        exportAstDot(root, (dir / "again.dot").string());
        check(read(dir / "parsed.dot") == read(dir / "again.dot"), "DOT IDs must reset");
        check(text(root) == snapshot, "export modified AST");

        auto subtract = success(parse(config, tokens("a = 8 - 3 - 1 ;"))).root->children[0]->children[0];
        check(subtract->text == "-" && subtract->children[0]->text == "-" &&
              subtract->children[1]->text == "1", "subtraction left associativity");
        auto empty = success(parse(config, tokens(""))).root;
        check(text(empty) == "Program\n", "empty program");
        exportAstSvg(empty, (dir / "empty.svg").string());
        auto nested = success(parse(config, tokens(
            "read ( a ) ; while ( a < 3 ) { if ( a ) if ( b ) { } else { } }"))).root;
        const auto branch = nested->children[1]->children[1]->children[0];
        check(branch->children.size() == 2 && branch->children[1]->children.size() == 3,
              "nearest if");
        exportAstDot(nested, (dir / "nested.dot").string());
        exportAstSvg(nested, (dir / "nested.svg").string());

        auto special = makeNode(AstKind::Identifier, "a\"\\\n<&");
        exportAstDot(special, (dir / "special.dot").string());
        exportAstSvg(special, (dir / "special.svg").string());
        check(read(dir / "special.dot").find("a\\\"\\\\\\n<&") != std::string::npos,
              "DOT escaping");
        check(read(dir / "special.svg").find("&lt;&amp;") != std::string::npos, "SVG escaping");
        auto repeated = makeNode(AstKind::Block);
        auto leaf = makeNode(AstKind::Number, "1");
        repeated->children = {leaf, leaf};
        exportAstDot(repeated, (dir / "repeated.dot").string());
        check(read(dir / "repeated.dot").find("n2 [label=\"Number: 1\"]") != std::string::npos,
              "repeated values need distinct occurrence IDs");

        fails([] { text(nullptr); }, "null");
        fails([&] { exportAstDot(nullptr, (dir / "null.dot").string()); }, "null");
        fails([&] { exportAstSvg(nullptr, (dir / "null.svg").string()); }, "null");
        auto bad = makeNode(AstKind::Block);
        bad->children = {nullptr};
        fails([&] { text(bad); }, "null");
        bad->children = {bad};
        fails([&] { text(bad); }, "cycle");
        fails([&] { exportAstDot(bad, (dir / "cycle.dot").string()); }, "cycle");
        fails([&] { exportAstSvg(bad, (dir / "cycle.svg").string()); }, "cycle");
        bad->children.clear(); // 释放测试故意构造的共享指针环。
        fails([&] { exportAstDot(root, dir.string()); }, "open");
        fails([&] { exportAstSvg(root, dir.string()); }, "open");
        std::ostringstream broken;
        broken.setstate(std::ios::badbit);
        fails([&] { printAst(root, broken); }, "write");
        check(std::holds_alternative<Diagnostic>(parse(config, tokens("int a"))), "syntax error");
        std::cout << "AST checks passed: parser integration, precedence, associativity, "
                     "text/DOT/SVG, escaping and failure paths\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
