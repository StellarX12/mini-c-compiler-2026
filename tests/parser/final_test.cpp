//  slr-final-phase-4：【完整语法验收】，用正式词法与 AST 验证规则覆盖、轨迹和嵌套边界。
#include "test_support.h"
#include "ast/ast.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>

namespace {
using namespace parser_test;
namespace fs = std::filesystem;

//  slr-final-phase-4：【完整语法验收】，逐步重放导出的轨迹，核对 Token、状态、右部和 GOTO。
void replay(const ParserConfig& c, const std::vector<Token>& tokens, const ParseOutput& parsed,
            std::set<std::size_t>& covered) {
    std::vector<std::size_t> states{0};
    std::vector<SymbolId> symbols;
    std::size_t pos = 0, accepted = 0;
    for (const auto& line : parsed.trace) {
        require(pos < tokens.size() && accepted == 0, "Trace continued past acceptance");
        std::istringstream row(line);
        char mark;
        require(static_cast<bool>(row >> mark) && mark == '[', "Missing trace stack");
        std::vector<std::size_t> printed;
        while (row >> std::ws && row.peek() != ']') {
            std::size_t state;
            require(static_cast<bool>(row >> state), "Malformed trace stack");
            printed.push_back(state);
        }
        require(static_cast<bool>(row >> mark) && mark == ']' && printed == states,
                "Trace state stack differs from replay");
        std::string kind, action;
        require(static_cast<bool>(row >> kind >> action), "Missing trace action");
        const auto& token = tokens[pos];
        const auto id = c.grammar.ids.at(token.kind);
        const auto expected = c.action.at({states.back(), id});
        std::size_t target = 0;
        if (action != "accept") require(static_cast<bool>(row >> target), "Missing action target");
        require(kind == token.kind && actionText(expected) ==
                action + (action == "accept" ? "" : " " + std::to_string(target)), "Trace ACTION differs");
        std::string tag, lexeme;
        std::size_t index;
        int lineNo, column;
        char at, colon;
        require(static_cast<bool>(row >> mark >> tag >> index >> std::quoted(lexeme) >> at >> lineNo >> colon >> column)
                && mark == '|' && tag == "token" && at == '@' && colon == ':' &&
                index == pos && lexeme == token.lexeme && lineNo == token.line && column == token.column,
                "Trace input index or location differs");
        row >> std::ws;
        require(row.eof(), "Unexpected trace suffix");
        if (action == "shift") {
            states.push_back(target);
            symbols.push_back(id);
            ++pos;
        } else if (action == "reduce") {
            const auto& p = c.grammar.productions.at(target);
            require(symbols.size() >= p.rhs.size(), "Trace reduction underflow");
            const auto base = symbols.size() - p.rhs.size();
            require(std::vector<SymbolId>(symbols.begin() + base, symbols.end()) == p.rhs,
                    "Trace RHS does not match grammar");
            symbols.resize(base);
            states.resize(base + 1);
            states.push_back(c.goTo.at({states.back(), p.lhs}));
            symbols.push_back(p.lhs);
            covered.insert(p.id);
        } else {
            require(action == "accept" && pos + 1 == tokens.size() && token.kind == "EOF" &&
                    symbols == std::vector<SymbolId>{c.grammar.start}, "Invalid trace acceptance");
            ++accepted;
        }
    }
    require(accepted == 1 && parsed.root && parsed.root->kind == AstKind::Program, "Missing final Program");
}

//  slr-final-phase-4：【完整语法验收】，使用正式扫描器读取生成的源文件。
std::vector<Token> scanText(const Lexer& lexer, const fs::path& dir, const std::string& name,
                            const std::string& source) {
    const auto path = dir / (name + ".mc");
    write(path, source);
    return take(scan(lexer, path));
}

//  slr-final-phase-4：【完整语法验收】，保存语法产物并读回，后端不参与该验收路径。
void save(const ParserConfig& c, const ParseOutput& parsed, const fs::path& dir) {
    fs::create_directories(dir);
    std::ofstream table(dir / "slr-table.txt", std::ios::binary);
    writeParseTable(c, table);
    table.close();
    require(static_cast<bool>(table), "Cannot close SLR table");
    std::ostringstream trace, ast;
    for (const auto& step : parsed.trace) trace << step << '\n';
    printAst(parsed.root, ast);
    write(dir / "parse-trace.txt", trace.str());
    write(dir / "ast.txt", ast.str());
    exportAstDot(parsed.root, (dir / "ast.dot").u8string());
    exportAstSvg(parsed.root, (dir / "ast.svg").u8string());
    std::ostringstream expected;
    writeParseTable(c, expected);
    require(read(dir / "slr-table.txt") == expected.str() &&
            read(dir / "parse-trace.txt") == trace.str() && read(dir / "ast.txt") == ast.str(),
            "Saved parser output differs");
}

//  slr-final-phase-4：【完整语法验收】，复用 AST 同伴的真实用例与预期，累计所有归约规则。
void sharedCases(const Lexer& lexer, const ParserConfig& c, const fs::path& dir,
                 std::set<std::size_t>& covered) {
    std::istringstream manifest(read("tests/expected/ast-cases.tsv"));
    std::string line;
    std::getline(manifest, line);
    int valid = 0, invalid = 0;
    for (; std::getline(manifest, line);) {
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string name, category, stage;
        std::getline(row, name, '\t');
        std::getline(row, category, '\t');
        std::getline(row, stage);
        const auto path = fs::path("tests") / category / ("ast-" + name + ".mc");
        const auto scanned = scan(lexer, path);
        if (stage == "lexer") {
            require(std::holds_alternative<Diagnostic>(scanned), "Expected lexical failure: " + name);
            ++invalid;
            continue;
        }
        const auto tokens = take(scanned);
        const auto result = parse(c, tokens);
        if (stage == "parser") {
            require(std::holds_alternative<Diagnostic>(result), "Expected syntax failure: " + name);
            ++invalid;
            continue;
        }
        require(category == "valid" && stage == "success", "Invalid shared manifest");
        const auto parsed = take(result);
        std::ostringstream tree;
        printAst(parsed.root, tree);
        require(tree.str() == read(fs::path("tests/expected") / ("ast-" + name + ".txt")),
                "Shared AST mismatch: " + name);
        replay(c, tokens, parsed, covered);
        if (name == "comprehensive") save(c, parsed, dir / name);
        ++valid;
    }
    require(valid == 13 && invalid == 8, "Shared fixture coverage changed");
}

//  slr-final-phase-4：【完整语法验收】，验证跨 while 和代码块边界的最近 if 绑定及源位置。
void nesting(const Lexer& lexer, const ParserConfig& c, const fs::path& dir,
             std::set<std::size_t>& covered) {
    const auto tokens = scanText(lexer, dir, "nested",
        "if(1) while(2) if(3) write(4); else write(5); else write(6);\n"
        "if(7) { if(8) write(9); } else write(10);\n");
    const auto parsed = take(parse(c, tokens));
    replay(c, tokens, parsed, covered);
    const auto& outer = parsed.root->children.at(0);
    require(outer->kind == AstKind::If && outer->children.size() == 3 &&
            outer->children[1]->kind == AstKind::While && outer->children[2]->kind == AstKind::Write,
            "else crossed the wrong while/if boundary");
    const auto& inner = outer->children[1]->children.at(1);
    require(inner->kind == AstKind::If && inner->children.size() == 3 &&
            inner->children[2]->children.at(0)->text == "5", "Nearest inner if lost its else");
    const auto& blockIf = parsed.root->children.at(1);
    require(blockIf->kind == AstKind::If && blockIf->children.size() == 3 &&
            blockIf->children[1]->kind == AstKind::Block &&
            blockIf->children[1]->children.at(0)->children.size() == 2,
            "else incorrectly bound through a closed block");

    const auto located = scanText(lexer, dir, "positions",
        "\r\n\tint count = 007;\r\n\twrite((count + 2) * 3);\r\n");
    const auto positions = take(parse(c, located));
    replay(c, located, positions, covered);
    const auto& decl = positions.root->children.at(0);
    const auto& product = positions.root->children.at(1)->children.at(0);
    require(positions.root->line == 2 && positions.root->column == 2 &&
            decl->line == 2 && decl->column == 2 && decl->text == "count" &&
            decl->children.at(0)->text == "007", "Declaration, CRLF or tab position");
    require(product->text == "*" && product->line == 3 && product->column == 9 &&
            product->children.at(0)->text == "+" && product->children.at(1)->text == "3",
            "Parenthesized precedence or left operand position");
}

//  slr-final-phase-4：【完整语法验收】，精确核对首个错误 Token 与扫描器的位置及期望符号。
void syntaxErrors(const Lexer& lexer, const ParserConfig& c, const fs::path& dir) {
    struct Case { const char* source; const char* kind; int occurrence; const char* expected; };
    const Case cases[] = {
        {"int a", "EOF", 1, ";"},
        {"write(1;", ";", 1, ")"},
        {"a = 2 + ;", ";", 1, "NUMBER"},
        {"write(a < b < x);", "<", 2, ")"},
        {"read(a + 1);", "+", 1, ")"},
        {"else write(1);", "else", 1, "if"},
        {"while(1) { write(1);", "EOF", 1, "}"},
        {"if(1)", "EOF", 1, "write"},
        {";", ";", 1, "int"},
        {"int a, b;", ",", 1, ";"},
        {"int a = -1;", "-", 1, "NUMBER"},
        {"read(1);", "NUMBER", 1, "IDENT"},
        {"write();", ")", 1, "NUMBER"},
        {"if(1) { } else", "EOF", 1, "{"},
        {"a = b = 1;", "=", 2, ";"},
        {"while(1) { } }", "}", 2, "EOF"},
        {"write(1 2);", "NUMBER", 2, ")"},
        {"int a\nwrite(a);", "write", 1, ";"}
    };
    std::ostringstream report;
    for (std::size_t i = 0; i < std::size(cases); ++i) {
        const auto& test = cases[i];
        const auto tokens = scanText(lexer, dir, "invalid-" + std::to_string(i), test.source);
        const Token* expected = nullptr;
        int count = 0;
        for (const auto& token : tokens)
            if (token.kind == test.kind && ++count == test.occurrence) { expected = &token; break; }
        require(expected != nullptr, "Invalid test expectation");
        const auto result = parse(c, tokens);
        require(std::holds_alternative<Diagnostic>(result), "Accepted: " + std::string(test.source));
        const auto& d = std::get<Diagnostic>(result);
        const auto delimiter = d.message.find(", expected:");
        require(d.line == expected->line && d.column == expected->column &&
                d.message.find("Unexpected " + expected->kind) == 0 && delimiter != std::string::npos &&
                d.message.substr(delimiter).find(test.expected) != std::string::npos,
                std::string(test.source) + ": " + d.message);
        report << i << '\t' << d.line << ':' << d.column << '\t' << d.message << '\n';
    }
    write(dir / "diagnostics.txt", report.str());
}

//  slr-final-phase-4：【完整语法验收】，检查 EOF 协议、配置复用和无效归约的诊断。
void protocol(const ParserConfig& c) {
    const std::vector<Token> incomplete{{"int", "int", 4, 2}};
    const auto missing = std::get<Diagnostic>(parse(c, incomplete));
    require(missing.message.find("Missing EOF") == 0 && missing.line == 4 && missing.column == 2,
            "Missing EOF lost its known position");
    for (const auto& tokens : std::vector<std::vector<Token>>{
             {}, {{"EOF","",1,1},{"EOF","",1,2}}, {{"EOF","unexpected",1,1}},
             {{"UNKNOWN","x",3,4},{"EOF","",3,5}}, {{"Program","",1,1},{"EOF","",1,1}}})
        require(std::holds_alternative<Diagnostic>(parse(c, tokens)), "Accepted invalid Token protocol");
    for (auto target : {std::size_t{0}, c.grammar.productions.size()}) {
        auto broken = c;
        broken.action[{0, c.grammar.eof}] = {Action::Kind::Reduce, target};
        require(std::get<Diagnostic>(parse(broken, {{"EOF","",1,1}})).message == "Invalid reduction number",
                "Invalid reduction escaped as an exception");
    }
    require(take(parse(c, {{"EOF","",1,1}})).root->children.empty(), "Configuration not reusable");
}
}

//  slr-final-phase-4：【完整语法验收】，覆盖全部 37 条规则并保存独立的语法验收产物。
int main() {
    try {
        const fs::path dir = "output/parser-final-tests";
        fs::create_directories(dir);
        const auto lexer = take(buildLexer("rules/lexer.rules"));
        const auto parser = take(buildParser("rules/grammar.txt"));
        std::set<std::size_t> covered;
        sharedCases(lexer, parser, dir, covered);
        nesting(lexer, parser, dir, covered);
        syntaxErrors(lexer, parser, dir);
        protocol(parser);
        for (std::size_t id = 1; id <= 37; ++id)
            require(covered.count(id), "Missing reduction coverage: " + std::to_string(id));
        require(covered.size() == 37, "Unexpected production coverage");
        std::cout << "Final parser checks passed: 37/37 productions, 13 shared valid, 8 shared invalid, "
                     "18 precise errors, nested bindings, source positions, trace replay and saved outputs\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
