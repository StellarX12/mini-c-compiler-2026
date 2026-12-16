//  slr-parser-phase-3：【构造 LR(0) 项目集族】，通过闭包与符号转移构造 LR(0) 项目集族。
#include "parser.h"

namespace {
//  slr-parser-phase-3：【构造 LR(0) 项目集族】，对圆点后的每个非终结符展开一次所有候选式。
ItemSet closure(const Grammar& g, ItemSet items) {
    std::vector<Item> pending(items.begin(), items.end());
    std::set<SymbolId> expanded;
    while (!pending.empty()) {
        auto item = pending.back();
        pending.pop_back();
        const auto& rhs = g.productions[item.production].rhs;
        if (item.dot == rhs.size()) continue;
        auto x = rhs[item.dot];
        if (!g.nonterminals.count(x) || !expanded.insert(x).second) continue;
        for (const auto& p : g.productions) {
            if (p.lhs == x && items.insert({p.id, 0}).second)
                pending.push_back({p.id, 0});
        }
    }
    return items;
}
}

//  slr-parser-phase-3：【构造 LR(0) 项目集族】，按圆点后的符号分组移动圆点，用完整闭包判重并编号。
Automaton buildLR0(const Grammar& g) {
    Automaton machine;
    machine.states.push_back(closure(g, {{0, 0}}));
    std::map<ItemSet, std::size_t> ids{{machine.states.front(), 0}};
    for (std::size_t i = 0; i < machine.states.size(); ++i) {
        std::map<SymbolId, ItemSet> kernels;
        for (auto item : machine.states[i]) {
            const auto& rhs = g.productions[item.production].rhs;
            if (item.dot < rhs.size())
                kernels[rhs[item.dot]].insert({item.production, item.dot + 1});
        }
        for (auto& [symbol, kernel] : kernels) {
            auto next = closure(g, std::move(kernel));
            auto [it, fresh] = ids.emplace(next, machine.states.size());
            if (fresh) machine.states.push_back(std::move(next));
            machine.transitions[{i, symbol}] = it->second;
        }
    }
    return machine;
}
