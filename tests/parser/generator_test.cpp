//  slr-final-phase-3：【生成器验证】，验证文法校验、集合、项目集、冲突与规则再生成。
#include "test_support.h"
#include "parser/parser.h"
#include <iostream>
#include <sstream>

namespace {
using namespace parser_test;
namespace fs = std::filesystem;

//  slr-final-phase-3：【生成器验证】，从独立文法夹具生成配置，避免修改正式规则文件。
ParserConfig generate(const fs::path& path, const std::string& rules) {
    write(path, rules);
    return take(buildParser(path));
}

//  slr-final-phase-3：【生成器验证】，逐条核对文法失败的位置和原因。
void grammarErrors(const fs::path& path) {
    struct Case { std::string rules, message; int line, column; };
    const Case cases[] = {
        {"S -> EPS\n", "Missing %start", 0, 0},
        {"%start S\n%start S\nS -> EPS\n", "single %start", 2, 1},
        {"%start X\nS -> EPS\n", "Invalid start", 1, 8},
        {"%start S\nS -> X\n", "Undefined symbol", 2, 6},
        {"%start S\nS -> EPS S\n", "Invalid RHS", 2, 6},
        {"%start S\nS ->\n", "Expected LHS", 2, 1},
        {"%start S\nS => EPS\n", "Expected LHS", 2, 1},
        {"%start S\n%token S\nS -> EPS\n", "Terminal on left", 3, 1},
        {"%start S\n%token EOF\nS -> EPS\n", "Reserved", 2, 8},
        {"%start S\nS -> __START__\n", "Invalid RHS", 2, 6},
        {"%start S\n%token x x\nS -> x\n", "duplicate token", 2, 10},
        {"%start S\n%token\nS -> EPS\n", "Empty %token", 2, 1}
    };
    for (const auto& c : cases) {
        write(path, c.rules);
        const auto result = readGrammar(path);
        require(std::holds_alternative<Diagnostic>(result), "Accepted invalid grammar");
        const auto& d = std::get<Diagnostic>(result);
        require(d.line == c.line && d.column == c.column &&
                d.message.find(c.message) != std::string::npos, "Grammar diagnostic: " + d.message);
    }
    require(std::holds_alternative<Diagnostic>(readGrammar(path / "missing")), "Missing file");
    const auto bom = generate(path, "\xEF\xBB\xBF%start S\r\nS -> Program\r\nProgram -> EPS");
    require(bom.grammar.productions.size() == 3 && bom.grammar.productions[2].rhs.empty(),
            "BOM, CRLF or missing final newline");
}

//  slr-final-phase-3：【生成器验证】，覆盖循环依赖和可空前后缀，检查不动点传播。
void sets(const fs::path& path) {
    write(path, "%start S\n%token x y\nS -> A B\nA -> EPS\nA -> x\nB -> EPS\nB -> y\n");
    const auto g = take(readGrammar(path));
    const auto s = computeSets(g);
    const auto x = g.ids.at("x"), y = g.ids.at("y");
    require(s.nullable.size() == 4 && s.first[g.start] == std::set<SymbolId>{x, y},
            "Nullable prefix FIRST");
    require(s.follow[g.ids.at("A")] == std::set<SymbolId>{g.eof, y}, "Nullable suffix FOLLOW");
    write(path, "%start S\n%token x\nS -> A\nA -> B\nB -> A\nB -> EPS\nB -> x\n");
    const auto cycle = take(readGrammar(path));
    const auto result = computeSets(cycle);
    require(result.nullable.size() == 4 &&
            result.first[cycle.start] == std::set<SymbolId>{cycle.ids.at("x")} &&
            result.follow[cycle.ids.at("B")] == std::set<SymbolId>{cycle.eof}, "Cyclic propagation");
}

//  slr-final-phase-3：【生成器验证】，检查所有状态可达、项目合法及转移确实对应移点闭包。
void automaton(const ParserConfig& config) {
    const auto& g = config.grammar;
    const auto a = buildLR0(g);
    const auto s = computeSets(g);
    require(g.productions.size() == 38 && g.productions[0].rhs == std::vector<SymbolId>{g.start},
            "Appendix or augmentation");
    require(a.states.size() == 77 && a.transitions.size() == 243, "mini-C automaton size");
    require(std::set<ItemSet>(a.states.begin(), a.states.end()).size() == a.states.size(),
            "Duplicate LR(0) states");
    require(config.conflictLog.size() == 1, "Only the nearest-if conflict is allowed");
    std::set<std::size_t> reachable{0};
    bool changed;
    do {
        changed = false;
        for (const auto& [cell, target] : a.transitions)
            if (reachable.count(cell.first)) changed |= reachable.insert(target).second;
    } while (changed);
    require(reachable.size() == a.states.size(), "Unreachable state");
    for (const auto& [cell, target] : a.transitions) {
        require(target < a.states.size(), "Transition outside automaton");
        bool moved = false;
        for (const auto item : a.states[cell.first]) {
            const auto& p = g.productions.at(item.production);
            if (item.dot < p.rhs.size() && p.rhs[item.dot] == cell.second) {
                require(a.states[target].count({item.production, item.dot + 1}), "Missing moved item");
                moved = true;
            }
        }
        require(moved, "Transition without a source item");
    }
    for (std::size_t state = 0; state < a.states.size(); ++state) {
        for (const auto item : a.states[state]) {
            const auto& p = g.productions.at(item.production);
            require(item.dot <= p.rhs.size(), "Dot outside production");
            if (item.dot < p.rhs.size())
                require(a.transitions.count({state, p.rhs[item.dot]}), "Missing symbol transition");
            if (item.dot < p.rhs.size() && g.nonterminals.count(p.rhs[item.dot])) {
                for (const auto& q : g.productions)
                    if (q.lhs == p.rhs[item.dot]) require(a.states[state].count({q.id, 0}), "Incomplete closure");
            }
        }
    }
    for (const auto& [cell, target] : config.goTo)
        require(g.nonterminals.count(cell.second) && a.transitions.at(cell) == target,
                "GOTO transition mismatch");
    for (const auto& [cell, action] : config.action) {
        require(g.terminals.count(cell.second), "Nonterminal in ACTION");
        if (action.kind == Action::Kind::Shift)
            require(a.transitions.at(cell) == action.target, "Shift transition mismatch");
        else if (action.kind == Action::Kind::Accept)
            require(cell.second == g.eof && a.states[cell.first].count({0, 1}), "Invalid accept");
        else {
            const auto& p = g.productions.at(action.target);
            require(s.follow[p.lhs].count(cell.second) &&
                    a.states[cell.first].count({p.id, p.rhs.size()}), "Invalid SLR reduction");
        }
    }
}

//  slr-final-phase-3：【生成器验证】，拒绝普通移进归约、归约归约及重复规则造成的冲突。
void conflicts(const fs::path& path) {
    const std::string cases[] = {
        "%start E\n%token x else\nE -> E else E\nE -> x\n",
        "%start S\nS -> A\nS -> B\nA -> EPS\nB -> EPS\n",
        "%start S\n%token x\nS -> x\nS -> x\n"
    };
    for (const auto& rules : cases) {
        write(path, rules);
        const auto result = buildParser(path);
        require(std::holds_alternative<Diagnostic>(result), "Silently resolved an unsupported conflict");
        const auto& message = std::get<Diagnostic>(result).message;
        require(message.find("Conflict in state") != std::string::npos &&
                message.find("reduce") != std::string::npos && message.find(" ->") != std::string::npos,
                "Missing conflict context");
    }
}

//  slr-final-phase-3：【生成器验证】，修改规则并重建，验证表和实际接受的语言同时变化。
void regeneration(const fs::path& path, const ParserConfig& original) {
    const auto text = read("rules/grammar.txt");
    std::istringstream input(text);
    std::string declarations, withoutMultiply;
    std::vector<std::string> rules;
    for (std::string line; std::getline(input, line);) {
        if (line.find(" -> ") != std::string::npos) rules.push_back(line);
        else declarations += line + '\n';
        if (line != "Term -> Term * Factor") withoutMultiply += line + '\n';
    }
    auto reversed = declarations;
    for (auto it = rules.rbegin(); it != rules.rend(); ++it) reversed += *it + '\n';
    const auto reordered = generate(path, reversed);
    const std::vector<Token> tokens{
        {"int","int",1,1},{"IDENT","a",1,5},{"=","=",1,7},{"NUMBER","2",1,9},
        {"+","+",1,11},{"NUMBER","3",1,13},{"*","*",1,15},{"NUMBER","4",1,17},
        {";",";",1,18},{"EOF","",1,19}};
    std::ostringstream first, second;
    printAst(take(parse(original, tokens)).root, first);
    printAst(take(parse(reordered, tokens)).root, second);
    require(first.str() == second.str() && reordered.conflictLog.size() == 1, "Rule order changed AST");
    const auto limited = generate(path, withoutMultiply);
    const auto rejected = parse(limited, tokens);
    require(std::holds_alternative<Diagnostic>(rejected) &&
            std::get<Diagnostic>(rejected).column == 15, "Removed multiplication still accepted");
    const auto empty = generate(path,
        "%start S\nS -> Program\nProgram -> StatementList\nStatementList -> EPS\n");
    require(take(parse(empty, {{"EOF","",1,1}})).root->children.empty(), "Minimal grammar ignored");
    std::ostringstream fullTable, emptyTable;
    writeParseTable(original, fullTable);
    writeParseTable(empty, emptyTable);
    require(fullTable.str() != emptyTable.str(), "Tables were not regenerated");
    std::ostringstream failed;
    failed.setstate(std::ios::badbit);
    bool threw = false;
    try { writeParseTable(original, failed); }
    catch (const std::runtime_error&) { threw = true; }
    require(threw, "Table export ignored a failed stream");
}
}

//  slr-final-phase-3：【生成器验证】，独立运行生成器回归并保留可复现的夹具输出。
int main() {
    try {
        const fs::path dir = "output/parser-generator-tests";
        fs::create_directories(dir);
        const auto path = dir / "grammar.txt";
        grammarErrors(path);
        sets(path);
        const auto config = take(buildParser("rules/grammar.txt"));
        automaton(config);
        conflicts(path);
        regeneration(path, config);
        std::cout << "Generator checks passed: grammar, fixed points, 77 states, conflicts and regeneration\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
