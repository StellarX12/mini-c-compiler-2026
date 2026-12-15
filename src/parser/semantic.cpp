//  slr-parser-phase-6：【构造 AST 与语法报错】，将 mini-C 产生式对应到 AST 构造动作。
#include "semantic.h"
#include <algorithm>

namespace {
//  slr-parser-phase-6：【构造 AST 与语法报错】，用语句列表恢复源码顺序，并为程序或语句块确定起点。
Ast sequence(std::vector<Ast>& statements, const Token* brace) {
    std::reverse(statements.begin(), statements.end());
    auto root = makeNode(brace ? AstKind::Block : AstKind::Program);
    if (brace) {
        root->line = brace->line;
        root->column = brace->column;
    } else if (!statements.empty()) {
        root->line = statements.front()->line;
        root->column = statements.front()->column;
    }
    root->children = std::move(statements);
    return root;
}
}

//  slr-parser-phase-6：【构造 AST 与语法报错】，按规则内容选择语义动作，避免改变文法行序后误用旧编号。
Result<SemanticValue> reduceValue(const Grammar& g, const Production& p,
                                  std::vector<SemanticValue>& rhs) {
    const auto& lhs = g.names[p.lhs];
    std::string rule = lhs + " ->";
    for (auto id : p.rhs) rule += " " + g.names[id];
    //  slr-parser-phase-6：【构造 AST 与语法报错】，取出右部指定位置的节点。
    auto node = [&](std::size_t i) { return std::get<Ast>(rhs.at(i)); };
    //  slr-parser-phase-6：【构造 AST 与语法报错】，取出右部指定位置的终结符。
    auto token = [&](std::size_t i) -> const Token& { return std::get<Token>(rhs.at(i)); };
    //  slr-parser-phase-6：【构造 AST 与语法报错】，以首个 Token 定位语句或叶子。
    auto make = [&](AstKind kind, const std::string& text, std::vector<Ast> children) {
        auto result = makeNode(kind, text, token(0).line, token(0).column);
        result->children = std::move(children);
        return SemanticValue{result};
    };
    try {
        if (rule == "Program -> StatementList")
            return SemanticValue{sequence(std::get<std::vector<Ast>>(rhs[0]), nullptr)};
        if (rule == "StatementList ->") return SemanticValue{std::vector<Ast>{}};
        if (rule == "StatementList -> Statement StatementList") {
            auto& list = std::get<std::vector<Ast>>(rhs[1]);
            list.push_back(node(0));
            return std::move(rhs[1]);
        }
        if (rule == "CompoundStmt -> { StatementList }")
            return SemanticValue{sequence(std::get<std::vector<Ast>>(rhs[1]), &token(0))};
        if (rule == "VarDecl -> int IDENT ;") return make(AstKind::VarDecl, token(1).lexeme, {});
        if (rule == "VarDecl -> int IDENT = Expr ;") return make(AstKind::VarDecl, token(1).lexeme, {node(3)});
        if (rule == "AssignStmt -> IDENT = Expr ;") return make(AstKind::Assign, token(0).lexeme, {node(2)});
        if (rule == "ReadStmt -> read ( IDENT ) ;") return make(AstKind::Read, token(2).lexeme, {});
        if (rule == "WriteStmt -> write ( Expr ) ;") return make(AstKind::Write, "", {node(2)});
        if (rule == "WhileStmt -> while ( Expr ) Statement")
            return make(AstKind::While, "", {node(2), node(4)});
        if (rule == "IfStmt -> if ( Expr ) Statement")
            return make(AstKind::If, "", {node(2), node(4)});
        if (rule == "IfStmt -> if ( Expr ) Statement else Statement")
            return make(AstKind::If, "", {node(2), node(4), node(6)});
        if (rule == "Factor -> IDENT") return make(AstKind::Identifier, token(0).lexeme, {});
        if (rule == "Factor -> NUMBER") return make(AstKind::Number, token(0).lexeme, {});
        if (rule == "Factor -> ( Expr )") return std::move(rhs[1]);
        if (rhs.size() == 3 && (lhs == "RelExpr" || lhs == "AddExpr" || lhs == "Term")) {
            auto left = node(0);
            auto op = makeNode(AstKind::Binary, token(1).kind, left->line, left->column);
            op->children = {left, node(2)};
            return SemanticValue{op};
        }
        if (rhs.size() == 1 && std::holds_alternative<Ast>(rhs[0])) return std::move(rhs[0]);
    } catch (const std::bad_variant_access&) {
        return Diagnostic{"Invalid semantic values for " + rule, p.line};
    }
    return Diagnostic{"No mini-C AST action for " + rule, p.line};
}
