#include "ir/ir.h"
#include "ir/ir_builder.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// 单独验证编号、指令顺序和输出格式。这里手工给出指令，不经过 AST 翻译。
void testBuilder() {
    IrBuilder builder;
    builder.emit("decl", "", "", "a");
    auto product = builder.newTemp();
    builder.emit("*", "3", "4", product);
    auto sum = builder.newTemp();
    builder.emit("+", "2", product, sum);
    builder.emit("=", sum, "", "a");
    builder.emit("write", "a", "", "");

    std::ostringstream actual;
    writeIr(builder.code, actual);
    std::ifstream expected("tests/expected/ir-demo.txt");
    check(expected.is_open(), "Cannot open ir-demo.txt");
    std::string line, text;
    while (std::getline(expected, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        text += line + '\n';
    }
    check(actual.str() == text, "Unexpected quadruple output");
    check(builder.code.front().arg1.empty(), "Output changed an empty operand");
    check(IrBuilder{}.newTemp() == "%t1", "Temporary number did not reset");
    std::cout << actual.str();
}

void testRoot() {
    auto root = makeNode(AstKind::Program, "", 3, 2);
    auto empty = generateIr(root);
    check(std::get<std::vector<Quadruple>>(empty).empty(), "Expected empty program");
    check(std::holds_alternative<Diagnostic>(generateIr(nullptr)), "Accepted null AST");
    auto wrong = generateIr(makeNode(AstKind::Number, "1", 4, 6));
    check(std::get<Diagnostic>(wrong).column == 6, "Wrong root position");
    root->children.push_back(nullptr);
    auto missing = generateIr(root);
    const auto& error = std::get<Diagnostic>(missing);
    check(error.line == 3 && error.column == 2, "Missing statement position");
}

void testInitializer() {
    auto root = makeNode(AstKind::Program);
    auto decl = makeNode(AstKind::VarDecl, "a");
    auto product = makeNode(AstKind::Binary, "*");
    product->children = {makeNode(AstKind::Number, "3"), makeNode(AstKind::Number, "4")};
    auto sum = makeNode(AstKind::Binary, "+");
    sum->children = {makeNode(AstKind::Number, "2"), product};
    decl->children = {sum};
    auto write = makeNode(AstKind::Write);
    write->children = {makeNode(AstKind::Identifier, "a")};
    root->children = {decl, write};

    auto code = generateIr(root);
    check(std::holds_alternative<std::vector<Quadruple>>(code), "Cannot translate initializer");
    std::ostringstream output;
    writeIr(std::get<std::vector<Quadruple>>(code), output);
    check(output.str() == "(decl, -, -, a)\n(*, 3, 4, %t1)\n(+, 2, %t1, %t2)\n"
                          "(=, %t2, -, a)\n(write, a, -, -)\n",
          "Incorrect initializer translation");

    product->children[1].reset();
    check(std::holds_alternative<Diagnostic>(generateIr(root)), "Accepted a missing operand");
}
}

int main() {
    try {
        testBuilder();
        testRoot();
        testInitializer();
        std::cout << "IR output, root and initializer checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
