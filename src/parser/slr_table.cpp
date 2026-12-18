//  slr-final-phase-2：【诊断与分析记录】，从文法生成 SLR 表并检测输出流写入失败。
#include "parser.h"
#include <sstream>
#include <stdexcept>

namespace {
using Kind = Action::Kind;

//  slr-parser-phase-4：【生成 SLR 分析表】，将冲突状态中的项目还原为带圆点的产生式。
std::string describe(const Grammar& g, Item item) {
    const auto& p = g.productions[item.production];
    std::string s = "(" + std::to_string(p.id) + ") " + g.names[p.lhs] + " ->";
    for (std::size_t i = 0; i <= p.rhs.size(); ++i) {
        if (i == item.dot) s += " .";
        if (i < p.rhs.size()) s += " " + g.names[p.rhs[i]];
    }
    return s;
}

//  slr-parser-phase-4：【生成 SLR 分析表】，只允许附录中同一前缀的长短 if 项目解决 else 冲突。
bool nearestIf(const Grammar& g, const ItemSet& state, SymbolId input, std::size_t rule) {
    if (g.names[input] != "else" || !state.count({rule, 5})) return false;
    const auto& p = g.productions[rule];
    if (g.names[p.lhs] != "IfStmt" || p.rhs.size() != 5) return false;
    const char* prefix[] = {"if", "(", "Expr", ")", "Statement"};
    for (std::size_t i = 0; i < 5; ++i)
        if (g.names[p.rhs[i]] != prefix[i]) return false;
    auto rhs = p.rhs;
    rhs.push_back(input);
    rhs.push_back(p.rhs.back());
    for (auto item : state) {
        const auto& other = g.productions[item.production];
        if (item.dot == 5 && other.lhs == p.lhs && other.rhs == rhs) return true;
    }
    return false;
}
}

//  slr-parser-phase-4：【生成 SLR 分析表】，输出可读的移进、归约或接受动作。
std::string actionText(Action action) {
    if (action.kind == Kind::Accept) return "accept";
    return (action.kind == Kind::Shift ? "shift " : "reduce ") + std::to_string(action.target);
}

//  slr-parser-phase-4：【生成 SLR 分析表】，先收集所有候选动作，再统一判定冲突，避免覆盖已有归约。
Result<ParserConfig> buildParser(const std::filesystem::path& path) {
    auto result = readGrammar(path);
    if (auto error = std::get_if<Diagnostic>(&result)) return *error;
    ParserConfig config;
    auto& g = config.grammar;
    g = std::move(std::get<Grammar>(result));
    auto sets = computeSets(g);
    auto machine = buildLR0(g);
    std::map<ParserConfig::Cell, std::vector<Action>> candidates;
    for (const auto& [cell, target] : machine.transitions) {
        if (g.terminals.count(cell.second))
            candidates[cell].push_back({Kind::Shift, target});
        else config.goTo.emplace(cell, target);
    }
    for (std::size_t i = 0; i < machine.states.size(); ++i) {
        for (auto item : machine.states[i]) {
            const auto& p = g.productions[item.production];
            if (item.dot != p.rhs.size()) continue;
            if (p.id == 0) candidates[{i, g.eof}].push_back({Kind::Accept, 0});
            else for (auto t : sets.follow[p.lhs])
                candidates[{i, t}].push_back({Kind::Reduce, p.id});
        }
    }
    for (const auto& [cell, choices] : candidates) {
        if (choices.size() > 1) {
            auto [i, t] = cell;
            const auto& state = machine.states[i];
            std::ostringstream info;
            info << "Conflict in state " << i << " on " << g.names[t];
            for (auto a : choices) info << " / " << actionText(a);
            if (choices.size() == 2 && choices[0].kind == Kind::Shift &&
                choices[1].kind == Kind::Reduce && nearestIf(g, state, t, choices[1].target)) {
                config.conflictLog.push_back(info.str() + " -> shift (nearest if)");
            } else {
                for (auto item : state) info << '\n' << describe(g, item);
                return Diagnostic{info.str()};
            }
        }
        config.action.emplace(cell, choices.front());
    }
    return config;
}

//  slr-final-phase-2：【诊断与分析记录】，稳定输出表项及冲突记录，写入失败时报告导出错误。
void writeParseTable(const ParserConfig& config, std::ostream& out) {
    const auto& g = config.grammar;
    printGrammar(g, out);
    for (const auto& [cell, a] : config.action)
        out << "ACTION[" << cell.first << ", " << g.names[cell.second] << "] = " << actionText(a) << '\n';
    for (const auto& [cell, target] : config.goTo)
        out << "GOTO[" << cell.first << ", " << g.names[cell.second] << "] = " << target << '\n';
    for (const auto& entry : config.conflictLog) out << entry << '\n';
    if (!out) throw std::runtime_error("Cannot write SLR table");
}
