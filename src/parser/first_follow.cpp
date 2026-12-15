//  slr-parser-phase-2：【计算 NULLABLE、FIRST 和 FOLLOW】，迭代计算可空符号、FIRST 和 FOLLOW，空串单独表示。
#include "parser.h"

namespace {
//  slr-parser-phase-2：【计算 NULLABLE、FIRST 和 FOLLOW】，合并终结符集合并报告是否新增元素。
bool mergeInto(std::set<SymbolId>& dest, const std::set<SymbolId>& src) {
    if (&dest == &src) return false;
    auto before = dest.size();
    dest.insert(src.begin(), src.end());
    return dest.size() != before;
}
}

//  slr-parser-phase-2：【计算 NULLABLE、FIRST 和 FOLLOW】，先同时求稳定的可空集和 FIRST，再从右向左传播 FOLLOW。
GrammarSets computeSets(const Grammar& g) {
    GrammarSets sets;
    sets.first.resize(g.names.size());
    sets.follow.resize(g.names.size());
    for (auto t : g.terminals) sets.first[t].insert(t);
    bool changed;
    do {
        changed = false;
        for (const auto& p : g.productions) {
            bool empty = true;
            for (auto x : p.rhs) {
                changed |= mergeInto(sets.first[p.lhs], sets.first[x]);
                if (!sets.nullable.count(x)) {
                    empty = false;
                    break;
                }
            }
            if (empty) changed |= sets.nullable.insert(p.lhs).second;
        }
    } while (changed);

    sets.follow[g.start].insert(g.eof);
    do {
        changed = false;
        for (const auto& p : g.productions) {
            auto trailer = sets.follow[p.lhs];
            for (auto it = p.rhs.rbegin(); it != p.rhs.rend(); ++it) {
                auto x = *it;
                if (g.nonterminals.count(x))
                    changed |= mergeInto(sets.follow[x], trailer);
                if (!sets.nullable.count(x)) trailer.clear();
                mergeInto(trailer, sets.first[x]);
            }
        }
    } while (changed);
    return sets;
}
