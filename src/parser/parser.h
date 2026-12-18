//  slr-final-phase-2：【诊断与分析记录】，保留公共配置接口并声明输出失败的处理方式。
#pragma once

#include "../common/diagnostic.h"
#include "../common/token.h"
#include "../ast/ast.h"
#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using SymbolId = std::size_t;

struct Production {
    std::size_t id;
    SymbolId lhs;
    std::vector<SymbolId> rhs;
    int line;  // 拓广产生式没有源文件行，记为 0。
};

struct Grammar {
    std::map<std::string, SymbolId> ids;
    std::vector<std::string> names;
    std::set<SymbolId> terminals;
    std::set<SymbolId> nonterminals;
    SymbolId start{};
    SymbolId eof{};
    std::vector<Production> productions;  // 下标即产生式编号
};

struct Item {
    std::size_t production;
    std::size_t dot;
    //  slr-parser-phase-1：【编写文法文件】，为预定义的项目类型提供排序，供后续项目集去重。
    bool operator<(const Item& other) const {
        return std::tie(production, dot) < std::tie(other.production, other.dot);
    }
};
using ItemSet = std::set<Item>;

struct GrammarSets {
    std::set<SymbolId> nullable;
    std::vector<std::set<SymbolId>> first, follow;
};

struct Automaton {
    std::vector<ItemSet> states;
    std::map<std::pair<std::size_t, SymbolId>, std::size_t> transitions;
};

struct Action {
    enum class Kind { Shift, Reduce, Accept };
    Kind kind;
    std::size_t target;  // 移进状态或归约编号，接受时忽略
};

struct ParserConfig {
    Grammar grammar;
    using Cell = std::pair<std::size_t, SymbolId>;
    std::map<Cell, Action> action;
    std::map<Cell, std::size_t> goTo;
    std::vector<std::string> conflictLog;
};

//  slr-parser-phase-4：【生成 SLR 分析表】，将动作格式化为表格和分析记录共用的文本。
std::string actionText(Action action);

//  slr-parser-phase-1：【编写文法文件】，读取并校验文法，追加 EOF 和编号 0 的拓广产生式。
Result<Grammar> readGrammar(const std::filesystem::path& path);
//  slr-parser-phase-1：【编写文法文件】，按编号打印产生式，空右部显示为 EPS。
void printGrammar(const Grammar& grammar, std::ostream& out);

struct ParseOutput {
    Ast root;
    // 每项包含动作前状态、类别、动作，以及从 0 开始的 Token 索引、词素和行列。
    std::vector<std::string> trace;
};

//  slr-parser-phase-2：【计算 NULLABLE、FIRST 和 FOLLOW】，计算可空符号和各符号的 FIRST、FOLLOW 集。
GrammarSets computeSets(const Grammar& grammar);
//  slr-parser-phase-3：【构造 LR(0) 项目集族】，从拓广项目出发构造 LR(0) 自动机。
Automaton buildLR0(const Grammar& grammar);
//  slr-parser-phase-4：【生成 SLR 分析表】，从文法文件生成可复用的 SLR 分析表。
Result<ParserConfig> buildParser(const std::filesystem::path& grammarPath);
//  slr-final-phase-2：【诊断与分析记录】，输出产生式和分析表，写入失败时抛出 std::runtime_error。
void writeParseTable(const ParserConfig& config, std::ostream& out);
//  slr-final-phase-2：【诊断与分析记录】，分析带 EOF 的 Token 序列，返回程序树与带输入位置的轨迹。
Result<ParseOutput> parse(const ParserConfig& config, const std::vector<Token>& tokens);
