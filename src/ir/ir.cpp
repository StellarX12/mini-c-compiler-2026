#include "ir.h"
#include "ir_builder.h"
#include <optional>
#include <ostream>
#include <utility>

namespace {
const char* field(const std::string& value) {
    return value.empty() ? "-" : value.c_str();
}

Result<std::string> translateExpr(const Ast& expr, IrBuilder& builder) {
    if (!expr) {
        return Diagnostic{"Missing expression"};
    }
    if (expr->kind == AstKind::Binary && expr->children.size() == 2) {
        if (!expr->children[0] || !expr->children[1]) {
            return Diagnostic{"Missing operand", expr->line, expr->column};
        }
        auto operand1 = translateExpr(expr->children[0], builder);
        if (const auto* error = std::get_if<Diagnostic>(&operand1)) {
            return *error;
        }

        auto operand2 = translateExpr(expr->children[1], builder);
        if (const auto* error = std::get_if<Diagnostic>(&operand2)) {
            return *error;
        }

        auto temp = builder.newTemp();
        builder.emit(expr->text, std::get<std::string>(operand1), std::get<std::string>(operand2), temp);
        return temp;
    }
    if ((expr->kind == AstKind::Number || expr->kind == AstKind::Identifier) &&
        expr->children.empty() && !expr->text.empty()) {
        return expr->text;
    }
    return Diagnostic{"Unsupported expression", expr->line, expr->column};
}

// 语句按执行顺序向同一个 builder 追加指令，出错时逐层返回诊断。
std::optional<Diagnostic> translateStatement(const Ast& statement, IrBuilder& builder);

std::optional<Diagnostic> translateSequence(const Ast& sequence, IrBuilder& builder) {
    for (const auto& child : sequence->children) {
        if (!child) return Diagnostic{"Missing statement", sequence->line, sequence->column};
        if (auto error = translateStatement(child, builder)) return error;
    }
    return std::nullopt;
}

std::optional<Diagnostic> translateIf(const Ast& statement, IrBuilder& builder) {
    const auto& children = statement->children;
    const bool hasElse = children.size() == 3;
    if (children.size() != 2 && !hasElse) {
        return Diagnostic{"Expected if condition and branches", statement->line, statement->column};
    }
    auto condition = translateExpr(children[0], builder);
    if (const auto* error = std::get_if<Diagnostic>(&condition)) return *error;

    // 无 else 时，假出口就是结束位置。有 else 时，then 结束后还要跳过 else。
    const auto falseLabel = builder.newLabel();
    const auto endLabel = hasElse ? builder.newLabel() : falseLabel;
    builder.emit("jz", std::get<std::string>(condition), "", falseLabel);
    if (auto error = translateStatement(children[1], builder)) return error;
    if (hasElse) {
        builder.emit("jmp", "", "", endLabel);
        builder.emit("label", "", "", falseLabel);
        if (auto error = translateStatement(children[2], builder)) return error;
    }
    builder.emit("label", "", "", endLabel);
    return std::nullopt;
}

std::optional<Diagnostic> translateWhile(const Ast& statement, IrBuilder& builder) {
    const auto& children = statement->children;
    if (children.size() != 2) {
        return Diagnostic{"Expected while condition and body", statement->line, statement->column};
    }
    const auto startLabel = builder.newLabel();
    const auto endLabel = builder.newLabel();
    // 回跳到条件求值之前，使每轮都能读到循环体更新后的变量。
    builder.emit("label", "", "", startLabel);
    auto condition = translateExpr(children[0], builder);
    if (const auto* error = std::get_if<Diagnostic>(&condition)) return *error;
    builder.emit("jz", std::get<std::string>(condition), "", endLabel);
    if (auto error = translateStatement(children[1], builder)) return error;
    builder.emit("jmp", "", "", startLabel);
    builder.emit("label", "", "", endLabel);
    return std::nullopt;
}

std::optional<Diagnostic> translateStatement(const Ast& statement, IrBuilder& builder) {
    const auto& children = statement->children;
    const auto& name = statement->text;
    if (statement->kind == AstKind::Block) return translateSequence(statement, builder);
    for (const auto& child : children) {
        if (!child) return Diagnostic{"Missing child node", statement->line, statement->column};
    }
    switch (statement->kind) {
    case AstKind::If:
        return translateIf(statement, builder);
    case AstKind::While:
        return translateWhile(statement, builder);
    case AstKind::Read:
        if (name.empty() || !children.empty()) {
            return Diagnostic{"Expected a read target", statement->line, statement->column};
        }
        builder.emit("read", "", "", name);
        return std::nullopt;
    case AstKind::VarDecl:
        if (name.empty() || children.size() > 1) {
            return Diagnostic{"Invalid declaration", statement->line, statement->column};
        }
        builder.emit("decl", "", "", name);
        if (children.empty()) return std::nullopt;
        // 声明中的初始化和普通赋值共用下面的表达式翻译。
        [[fallthrough]];
    case AstKind::Assign:
    case AstKind::Write: {
        const bool isWrite = statement->kind == AstKind::Write;
        if (children.size() != 1 || (!isWrite && name.empty())) {
            return Diagnostic{"Invalid assignment or write", statement->line, statement->column};
        }
        auto operand = translateExpr(children[0], builder);
        if (const auto* error = std::get_if<Diagnostic>(&operand)) return *error;
        const auto& value = std::get<std::string>(operand);
        if (isWrite) builder.emit("write", value, "", "");
        else builder.emit("=", value, "", name);
        return std::nullopt;
    }
    default:
        return Diagnostic{"Unsupported statement", statement->line, statement->column};
    }
}

}

void writeIr(const std::vector<Quadruple>& code, std::ostream& output) {
    for (const auto& q : code) {
        output << '(' << field(q.op) << ", " << field(q.arg1) << ", "
               << field(q.arg2) << ", " << field(q.result) << ")\n";
    }
}

Result<std::vector<Quadruple>> generateIr(const Ast& root) {
    if (!root) return Diagnostic{"Missing AST root"};
    if (root->kind != AstKind::Program)
        return Diagnostic{"Expected Program", root->line, root->column};

    IrBuilder builder;
    if (auto error = translateSequence(root, builder)) return *error;
    return std::move(builder.code);
}
