// Issue #28：读取真实 .mc 文件，经正式词法、语法接口生成并导出 AST。
#include "ast/ast.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "ir/ir.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
std::string read(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "Cannot read " + path.u8string());
    return {std::istreambuf_iterator<char>(input), {}};
}
std::string normalize(const std::string& value) {
    std::string result;
    for (char c : value) if (c != '\r') result += c;
    return result;
}
template<class T> T success(Result<T> result) {
    if (auto error = std::get_if<Diagnostic>(&result)) throw std::runtime_error(error->message);
    return std::move(std::get<T>(result));
}
std::size_t occurrences(const std::string& text, const std::string& target) {
    std::size_t count = 0, pos = 0;
    while ((pos = text.find(target, pos)) != std::string::npos) { ++count; pos += target.size(); }
    return count;
}
std::size_t nodes(const Ast& root, std::set<AstKind>& kinds) {
    kinds.insert(root->kind);
    std::size_t count = 1;
    for (const auto& child : root->children) count += nodes(child, kinds);
    return count;
}
}

int main() {
    try {
        const fs::path output = "output/ast-final-tests";
        fs::create_directories(output);
        const auto lexer = success(buildLexer("rules/lexer.rules"));
        const auto parser = success(buildParser("rules/grammar.txt"));
        std::ifstream manifest("tests/expected/ast-cases.tsv");
        check(static_cast<bool>(manifest), "Missing case manifest");
        std::string row;
        std::getline(manifest, row);
        std::ostringstream report;
        report << "# 实际源程序测试结果\n\n"
                  "由 ast_source_test 自动生成。合法用例逐项比较预期文本树，导出 DOT/SVG；"
                  "错误用例检查预期失败阶段。三地址代码列单独记录当前后端的支持情况。\n\n"
                  "| 用例 | AST/错误处理 | 三地址代码 |\n| --- | --- | --- |\n";
        std::set<AstKind> kinds;
        int valid = 0, invalid = 0, irSupported = 0, irPending = 0;
        while (std::getline(manifest, row)) {
            row = normalize(row);
            if (row.empty()) continue;
            std::istringstream columns(row);
            std::string id, category, stage;
            std::getline(columns, id, '\t');
            std::getline(columns, category, '\t');
            std::getline(columns, stage, '\t');
            const auto source = fs::path("tests") / category / ("ast-" + id + ".mc");
            const auto scanned = scan(lexer, source);
            if (category == "invalid") {
                Diagnostic diagnostic;
                if (stage == "lexer") {
                    check(std::holds_alternative<Diagnostic>(scanned), id + ": expected lexer error");
                    diagnostic = std::get<Diagnostic>(scanned);
                } else {
                    check(stage == "parser", "Unknown expected failure stage");
                    auto parsed = parse(parser, success(scanned));
                    check(std::holds_alternative<Diagnostic>(parsed), id + ": expected parser error");
                    diagnostic = std::get<Diagnostic>(parsed);
                }
                check(diagnostic.line > 0 && diagnostic.column > 0 && !diagnostic.message.empty(),
                      id + ": missing diagnostic location");
                report << "| " << id << " | 通过（" << stage << "，"
                       << diagnostic.line << ':' << diagnostic.column << "） | 未执行 |\n";
                ++invalid;
                continue;
            }
            check(category == "valid" && stage == "success", "Invalid manifest row");
            const auto root = success(parse(parser, success(scanned))).root;
            std::ostringstream actual;
            printAst(root, actual);
            const auto expected = read(fs::path("tests/expected") / ("ast-" + id + ".txt"));
            check(actual.str() == normalize(expected), id + ": AST differs from expected");
            const auto dir = output / id;
            fs::create_directories(dir);
            std::ofstream(dir / "ast.txt", std::ios::binary) << actual.str();
            exportAstDot(root, (dir / "ast.dot").u8string());
            exportAstSvg(root, (dir / "ast.svg").u8string());
            const auto count = nodes(root, kinds);
            const auto dot = read(dir / "ast.dot");
            const auto svg = read(dir / "ast.svg");
            check(occurrences(dot, " [label=\"") == count && occurrences(dot, " -> ") == count - 1,
                  id + ": DOT structure mismatch");
            check(occurrences(svg, "<text ") == count && occurrences(svg, "<line ") == count - 1,
                  id + ": SVG structure mismatch");
            if (id == "relations") check(svg.find("&lt;") != std::string::npos, "SVG comparison escaping");
            const auto ir = generateIr(root);
            const bool mustSupport = id == "basic" || id == "left-subtract" ||
                id == "left-divide" || id == "parentheses" || id == "empty" || id == "relations";
            if (mustSupport) check(std::holds_alternative<std::vector<Quadruple>>(ir), id + ": IR regression");
            if (const auto* code = std::get_if<std::vector<Quadruple>>(&ir)) {
                std::ofstream irFile(dir / "ir.txt");
                writeIr(*code, irFile);
                ++irSupported;
                report << "| " << id << " | 通过 | 已生成 |\n";
            } else {
                ++irPending;
                report << "| " << id << " | 通过 | 待后端完善："
                       << std::get<Diagnostic>(ir).message << " |\n";
            }
            std::ostringstream after;
            printAst(root, after);
            check(after.str() == actual.str(), id + ": downstream modified AST");
            ++valid;
        }
        check(valid == 13 && invalid == 8 && kinds.size() == 11, "Incomplete node/case coverage");
        report << "\n合法用例：" << valid << "；错误用例：" << invalid
               << "；节点类型：" << kinds.size() << "/11。\n\n"
               << "后端已生成：" << irSupported << "；待完善：" << irPending
               << "。AST 检查通过不等于完整编译器全部功能验收通过。\n";
        std::ofstream reportFile(output / "results.md", std::ios::binary);
        reportFile << report.str();
        reportFile.close();
        check(static_cast<bool>(reportFile), "Cannot save test report");
        std::cout << "Real-source AST checks passed: " << valid << " valid, " << invalid
                  << " invalid, 11 node kinds; IR supported=" << irSupported
                  << ", pending=" << irPending << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
