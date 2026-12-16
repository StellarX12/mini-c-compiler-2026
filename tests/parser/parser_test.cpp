// 模拟词法输出、比较树形、临时保存示例，覆盖任务的交界处
//  slr-parser-phase-7：【独立验收】，使用手工 Token 验证生成器与运行器，并导出 #14 的验收示例。
#include "parser/parser.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
//  slr-parser-phase-7：【独立验收】，检查条件，Release 构建也保留断言。
void check(bool ok, const std::string& reason) {
    if (!ok) throw std::runtime_error(reason);
}

//  slr-parser-phase-7：【独立验收】，遇到意外诊断时保留错误消息。
template<class T>
T success(Result<T> result) {
    if (auto error = std::get_if<Diagnostic>(&result)) throw std::runtime_error(error->message);
    return std::move(std::get<T>(result));
}

//  slr-parser-phase-7：【独立验收】，将空格隔开的手工词素转成 Token，不进行源码切词。
std::vector<Token> tokens(const std::string& words) {
    std::istringstream input(words);
    std::vector<Token> result;
    int column = 1;
    for (std::string word; input >> word;) {
        auto kind = word;
        if (word == "a" || word == "b" || word == "x") kind = "IDENT";
        if (word[0] >= '0' && word[0] <= '9') kind = "NUMBER";
        result.push_back({kind, word, 1, column});
        column += static_cast<int>(word.size()) + 1;
    }
    result.push_back({"EOF", "", 1, column});
    return result;
}

//  slr-parser-phase-7：【独立验收】，递归输出树形结构，供精确比较节点文本和顺序。
std::string tree(const Ast& root) {
    static const std::map<AstKind, std::string> names{
        {AstKind::Program,"Program"}, {AstKind::Block,"Block"}, {AstKind::VarDecl,"VarDecl"},
        {AstKind::Assign,"Assign"}, {AstKind::If,"If"}, {AstKind::While,"While"},
        {AstKind::Read,"Read"}, {AstKind::Write,"Write"}, {AstKind::Binary,"Binary"},
        {AstKind::Identifier,"Identifier"}, {AstKind::Number,"Number"}};
    std::string text = names.at(root->kind);
    if (!root->text.empty()) text += "(" + root->text + ")";
    if (!root->children.empty()) {
        text += "[";
        for (const auto& child : root->children) {
            if (text.back() != '[') text += ", ";
            text += tree(child);
        }
        text += "]";
    }
    return text;
}

//  slr-parser-phase-7：【独立验收】，检查可空后缀传播和无法解决的两类冲突。
void testGenerator(const std::filesystem::path& dir) {
    auto path = dir / "fixture.txt";
    std::ofstream(path) << "%start S\n%token x y\nS -> A B\nA -> EPS\nA -> x\nB -> EPS\nB -> y\n";
    auto g = success(readGrammar(path));
    auto sets = computeSets(g);
    auto x = g.ids.at("x"), y = g.ids.at("y");
    check(sets.nullable.size() == 4 && sets.first[g.start] == std::set<SymbolId>{x,y}, "nullable prefix");
    check(sets.follow[g.ids.at("A")] == std::set<SymbolId>{y,g.eof}, "nullable suffix");
    check(success(buildParser(path)).conflictLog.empty(), "unexpected conflict");
    std::ofstream(path) << "%start E\n%token x else\nE -> E else E\nE -> x\n";
    auto sr = std::get<Diagnostic>(buildParser(path)).message;
    check(sr.find("shift") != std::string::npos && sr.find("reduce") != std::string::npos &&
          sr.find("E ->") != std::string::npos, "unrelated else conflict");
    std::ofstream(path) << "%start S\nS -> A\nS -> B\nA -> EPS\nB -> EPS\n";
    auto rr = std::get<Diagnostic>(buildParser(path)).message;
    check(rr.find("reduce 3 / reduce 4") != std::string::npos, "reduce/reduce");
}

//  slr-parser-phase-7：【独立验收】，检查表达式、读写、条件、循环和空输入。
void testTrees(const ParserConfig& c) {
    const std::vector<std::pair<std::string, std::string>> cases{
        {"", "Program"},
        {"{ }", "Program[Block]"},
        {"int a = 007 ; read ( a ) ;", "Program[VarDecl(a)[Number(007)], Read(a)]"},
        {"a = 8 - 3 - 1 ;", "Program[Assign(a)[Binary(-)[Binary(-)[Number(8), Number(3)], Number(1)]]]"},
        {"a = ( 2 + 3 ) / 4 ;", "Program[Assign(a)[Binary(/)[Binary(+)[Number(2), Number(3)], Number(4)]]]"},
        {"if ( a ) if ( b ) { } else { }", "Program[If[Identifier(a), If[Identifier(b), Block, Block]]]"},
        {"while ( a <= 3 ) { read ( a ) ; write ( a ) ; }",
         "Program[While[Binary(<=)[Identifier(a), Number(3)], Block[Read(a), Write[Identifier(a)]]]]"}
    };
    for (const auto& [words, expected] : cases) {
        auto root = success(parse(c, tokens(words))).root;
        check(tree(root) == expected && root->line == 1 && root->column == 1, "AST: " + tree(root));
    }
    for (std::string op : {"<", ">", "==", "!=", "<=", ">="}) {
        auto root = success(parse(c, tokens("write ( a " + op + " b ) ;"))).root;
        check(root->children.at(0)->children.at(0)->text == op, "comparison " + op);
    }
}

//  slr-parser-phase-7：【独立验收】，检查语法错误、Token 边界和缺失的 GOTO。
void testErrors(const ParserConfig& c) {
    auto bad = std::get<Diagnostic>(parse(c, {{"IDENT","a",2,1},{"=","=",2,3},{"NUMBER","2",2,5},
                                             {"+","+",2,7},{";",";",2,9},{"EOF","",2,10}}));
    check(bad.line == 2 && bad.column == 9 && bad.message == "Unexpected ;, expected: IDENT NUMBER (",
          bad.message);
    std::cout << bad.line << ':' << bad.column << ' ' << bad.message << '\n';
    for (const auto& input : std::vector<std::vector<Token>>{
             {}, {{"int","int"}}, {{"EOF",""},{"EOF",""}}, {{"EOF","bad"}},
             {{"EPS",""},{"EOF",""}}, tokens("a = a < b < x ;"), tokens(";"), tokens("int a")})
        check(std::holds_alternative<Diagnostic>(parse(c, input)), "accepted invalid input");
    auto broken = c;
    broken.goTo.clear();
    check(std::get<Diagnostic>(parse(broken, tokens(""))).message.find("Missing GOTO") == 0, "missing GOTO");
}

//  slr-parser-phase-7：【独立验收】，按设计文档的三行样例验证源位置、优先级、输出表和分析记录。
void demo(const ParserConfig& c, const std::filesystem::path& dir) {
    auto result = success(parse(c, {
        {"int","int",1,1},{"IDENT","a",1,5},{";",";",1,6},
        {"IDENT","a",2,1},{"=","=",2,3},{"NUMBER","2",2,5},{"+","+",2,7},
        {"NUMBER","3",2,9},{"*","*",2,11},{"NUMBER","4",2,13},{";",";",2,14},
        {"write","write",3,1},{"(","(",3,6},{"IDENT","a",3,7},{")",")",3,8},{";",";",3,9},
        {"EOF","",4,1}}));
    auto text = tree(result.root);
    check(text == "Program[VarDecl(a), Assign(a)[Binary(+)[Number(2), Binary(*)[Number(3), Number(4)]]], Write[Identifier(a)]]", text);
    auto plus = result.root->children[1]->children[0];
    check(plus->line == 2 && plus->column == 5 && plus->children[1]->column == 9, "binary position");
    check(result.trace.front().find("[ 0 ] int shift ") == 0, "first action");
    check(result.trace.back().find("EOF accept") != std::string::npos, "accept");
    std::ofstream table(dir / "slr-table.txt"), trace(dir / "parse-trace.txt"), ast(dir / "ast.txt");
    writeParseTable(c, table);
    for (const auto& step : result.trace) trace << step << '\n';
    ast << text << '\n';
    check(table.flush() && trace.flush() && ast.flush(), "output failed");
    std::cout << text << '\n' << result.trace.size() << " steps\n";
}
}

//  slr-parser-phase-7：【独立验收】，从仓库根目录运行全部检查，将示例与团队统一输出隔离。
int main() {
    try {
        std::filesystem::create_directories("tmp/build/parser-test");
        std::filesystem::create_directories("output/parser-demo");
        testGenerator("tmp/build/parser-test");
        auto c = success(buildParser("rules/grammar.txt"));
        auto machine = buildLR0(c.grammar);
        auto sets = computeSets(c.grammar);
        check(sets.follow[c.grammar.ids.at("StatementList")] ==
              std::set<SymbolId>{c.grammar.eof, c.grammar.ids.at("}")}, "FOLLOW(StatementList)");
        check(c.conflictLog.size() == 1 && c.conflictLog[0].find("nearest if") != std::string::npos, "else");
        std::cout << machine.states.size() << " states, " << c.action.size() << " ACTION, "
                  << c.goTo.size() << " GOTO\n" << c.conflictLog[0] << '\n';
        testTrees(c);
        testErrors(c);
        demo(c, "output/parser-demo");
        std::cout << "Parser checks passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
