#include "ir.h"
#include "ir_builder.h"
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
    if (expr->kind == AstKind::Number || expr->kind == AstKind::Identifier) {
        return expr->text;
    }
    return Diagnostic{"Unsupported expression", expr->line, expr->column};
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
    for (const auto& statement : root->children) {
        if (!statement)
            return Diagnostic{"Missing statement", root->line, root->column};

        if (statement->kind == AstKind::VarDecl) {
            if (statement->children.size() > 1) {
                return Diagnostic{"Expected at most one initializer", statement->line, statement->column};
            }
            builder.emit("decl", "", "", statement->text);
            if (!statement->children.empty()) {
                auto operand = translateExpr(statement->children[0], builder);
                if (const auto* error = std::get_if<Diagnostic>(&operand)) {
                    return *error;
                }
                builder.emit("=", std::get<std::string>(operand), "", statement->text);
            }
            continue;
        }

        if (statement->kind == AstKind::Assign && statement->children.size() == 1) {
            auto operand = translateExpr(statement->children[0], builder);
            if (const auto* error = std::get_if<Diagnostic>(&operand)) {
                return *error;
            }
            const auto& value = std::get<std::string>(operand);
            builder.emit("=", value, "", statement->text);
            continue;
        }

        if (statement->kind == AstKind::Write && statement->children.size() == 1) {
            auto operand = translateExpr(statement->children[0], builder);
            if (const auto* error = std::get_if<Diagnostic>(&operand)) {
                return *error;
            }
            const auto& value = std::get<std::string>(operand);
            builder.emit("write", value, "", "");
            continue;
        }

        return Diagnostic{"Unsupported statement", statement->line, statement->column};
    }
    return std::move(builder.code);
}
