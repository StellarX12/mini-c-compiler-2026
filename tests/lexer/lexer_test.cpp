// Issue #26：用正式规则和源程序检查词法生成、最长匹配、规则优先级、位置和报错。
#include "lexer/lexer.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace {

namespace fs = std::filesystem;

void check(bool ok, const std::string& message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

std::string readText(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "Cannot read " + path.u8string());
    return {std::istreambuf_iterator<char>(input), {}};
}

std::string normalize(const std::string& value) {
    std::string result;
    for (char c : value) {
        if (c != '\r') {
            result += c;
        }
    }
    return result;
}

void writeText(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    check(static_cast<bool>(output), "Cannot write " + path.u8string());
    output << text;
}

std::string formatTokens(const std::vector<Token>& tokens) {
    std::ostringstream out;
    for (const Token& token : tokens) {
        out << token.kind << '\t' << token.lexeme << '\t' << token.line << '\t'
            << token.column << '\n';
    }
    return out.str();
}

template <typename T>
T success(Result<T> result, const std::string& where) {
    if (const auto* error = std::get_if<Diagnostic>(&result)) {
        throw std::runtime_error(where + ": " + error->message);
    }
    return std::get<T>(std::move(result));
}

void expectTokens(const Lexer& lexer, const fs::path& source, const fs::path& expected) {
    const auto tokens = success(scan(lexer, source), source.u8string());
    check(!tokens.empty() && tokens.back().kind == "EOF" && tokens.back().lexeme.empty(),
          source.u8string() + ": missing EOF");
    const std::string actual = formatTokens(tokens);
    const std::string want = normalize(readText(expected));
    if (actual != want) {
        throw std::runtime_error(source.u8string() + " token mismatch\nexpected:\n" + want +
                                 "actual:\n" + actual);
    }
}

void expectScanError(const Lexer& lexer, const fs::path& source, int line, int column,
                     const std::string& fragment) {
    const auto scanned = scan(lexer, source);
    check(std::holds_alternative<Diagnostic>(scanned), source.u8string() + ": expected lexer error");
    const Diagnostic& diagnostic = std::get<Diagnostic>(scanned);
    check(diagnostic.line == line && diagnostic.column == column,
          source.u8string() + ": error position");
    check(diagnostic.message.find(fragment) != std::string::npos,
          source.u8string() + ": error message");
}

}  // namespace

int main() {
    try {
        const Lexer lexer = success(buildLexer("rules/lexer.rules"), "rules/lexer.rules");

        expectTokens(lexer, "examples/demo.mc", "tests/expected/lexer-demo.tokens.txt");
        expectTokens(lexer, "tests/lexer/lexer-boundary.mc",
                     "tests/expected/lexer-boundary.tokens.txt");
        expectTokens(lexer, "tests/valid/lexer-positions.mc",
                     "tests/expected/lexer-positions.tokens.txt");
        expectTokens(lexer, "tests/valid/lexer-empty.mc", "tests/expected/lexer-empty.tokens.txt");

        expectScanError(lexer, "examples/bad_char.mc", 2, 7, "@");
        expectScanError(lexer, "tests/invalid/lexer-illegal-char.mc", 2, 5, "@");

        const fs::path work = "tmp/lexer-test";
        fs::create_directories(work);

        writeText(work / "crlf.mc", "int a;\r\n");
        const auto crlf = success(scan(lexer, work / "crlf.mc"), "crlf");
        check(crlf.size() == 4 && crlf[0].kind == "int" && crlf[1].lexeme == "a" &&
                  crlf[1].column == 5 && crlf.back().kind == "EOF" && crlf.back().line == 2 &&
                  crlf.back().column == 1,
              "CRLF should count as one newline");

        writeText(work / "priority.rules",
                  "[keywords]\n"
                  "\n"
                  "[rules]\n"
                  "AB : ab\n"
                  "FIRST : x\n"
                  "SECOND : x\n"
                  "A : a\n"
                  "B : b\n"
                  "SKIP : [ \\t\\r\\n]+\n");
        writeText(work / "priority.mc", "ab x\n");
        const Lexer priority = success(buildLexer(work / "priority.rules"), "priority rules");
        const auto priorityTokens = success(scan(priority, work / "priority.mc"), "priority source");
        check(priorityTokens.size() == 3 && priorityTokens[0].kind == "AB" &&
                  priorityTokens[0].lexeme == "ab" && priorityTokens[1].kind == "FIRST" &&
                  priorityTokens[1].lexeme == "x",
              "longest match and earlier rule should win");

        writeText(work / "bad.rules", "[rules]\nIDENT [a-z]+\n");
        const auto badRules = buildLexer(work / "bad.rules");
        check(std::holds_alternative<Diagnostic>(badRules), "bad rules should fail");
        check(std::get<Diagnostic>(badRules).line == 2, "bad rules should report the line");

        const auto missing = buildLexer(work / "missing.rules");
        check(std::holds_alternative<Diagnostic>(missing), "missing rules should fail");

        std::cout << "lexer_test passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
