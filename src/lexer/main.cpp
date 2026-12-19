#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <variant>
#include <vector>

#include "lexer/lexer.h"

namespace {

void writeTokens(std::ostream& out, const std::vector<Token>& tokens) {
    for (const Token& token : tokens) {
        out << token.kind << '\t' << token.lexeme << '\t' << token.line << '\t'
            << token.column << '\n';
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::cerr << "用法: lexer-demo <规则文件> <源程序> [输出文件]\n";
        return 2;
    }

    Result<Lexer> built = buildLexer(argv[1]);
    if (std::holds_alternative<Diagnostic>(built)) {
        const Diagnostic& diag = std::get<Diagnostic>(built);
        std::cerr << diag.line << ':' << diag.column << ": " << diag.message << '\n';
        return 1;
    }

    Result<std::vector<Token>> scanned = scan(std::get<Lexer>(built), argv[2]);
    if (std::holds_alternative<Diagnostic>(scanned)) {
        const Diagnostic& diag = std::get<Diagnostic>(scanned);
        std::cerr << diag.line << ':' << diag.column << ": " << diag.message << '\n';
        return 1;
    }

    const std::vector<Token>& tokens = std::get<std::vector<Token>>(scanned);
    if (argc == 4) {
        std::ofstream out{std::filesystem::path(argv[3]), std::ios::binary};
        if (!out) {
            std::cerr << "0:0: 无法写入输出文件\n";
            return 1;
        }
        writeTokens(out, tokens);
    } else {
        writeTokens(std::cout, tokens);
    }
    return 0;
}
