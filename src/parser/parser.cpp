//  slr-final-phase-2：【诊断与分析记录】，运行双栈分析并保留可定位到输入的动作记录。
#include "semantic.h"
#include <iomanip>
#include <sstream>

namespace {
//  slr-final-phase-2：【诊断与分析记录】，验证 Token 协议并保留缺失 EOF 时已知的最后位置。
Diagnostic checkInput(const Grammar& g, const std::vector<Token>& tokens) {
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        auto id = g.ids.find(t.kind);
        if (id == g.ids.end() || !g.terminals.count(id->second))
            return {"Unknown token: " + t.kind, t.line, t.column};
        if (id->second == g.eof && (i + 1 != tokens.size() || !t.lexeme.empty()))
            return {"Invalid EOF", t.line, t.column};
    }
    if (tokens.empty()) return {"Missing EOF"};
    if (tokens.back().kind != "EOF")
        return {"Missing EOF after " + tokens.back().kind, tokens.back().line, tokens.back().column};
    return {};
}

//  slr-parser-phase-6：【构造 AST 与语法报错】，列出当前状态能够接受的终结符。
Diagnostic unexpected(const ParserConfig& c, std::size_t state, const Token& t) {
    std::string msg = "Unexpected " + t.kind;
    if (!t.lexeme.empty() && t.lexeme != t.kind) msg += " (" + t.lexeme + ")";
    msg += ", expected:";
    for (auto id : c.grammar.terminals)
        if (c.action.count({state, id})) msg += " " + c.grammar.names[id];
    return {msg, t.line, t.column};
}
}

//  slr-final-phase-2：【诊断与分析记录】，保留动作前状态与 Token 索引，归约只改变栈。
Result<ParseOutput> parse(const ParserConfig& c, const std::vector<Token>& tokens) {
    const auto& g = c.grammar;
    auto error = checkInput(g, tokens);
    if (!error.message.empty()) return error;
    std::vector<std::size_t> states{0};
    std::vector<SemanticValue> values;
    ParseOutput out;
    std::size_t pos = 0;
    while (pos < tokens.size()) {
        const auto& t = tokens[pos];
        auto cell = c.action.find({states.back(), g.ids.at(t.kind)});
        if (cell == c.action.end()) return unexpected(c, states.back(), t);
        auto a = cell->second;
        std::ostringstream step;
        step << '[';
        for (auto s : states) step << ' ' << s;
        step << " ] " << t.kind << ' ' << actionText(a)
             << " | token " << pos << ' ' << std::quoted(t.lexeme)
             << " @ " << t.line << ':' << t.column;
        out.trace.push_back(step.str());

        if (a.kind == Action::Kind::Shift) {
            states.push_back(a.target);
            values.emplace_back(t);
            ++pos;
        } else if (a.kind == Action::Kind::Reduce) {
            if (a.target == 0 || a.target >= g.productions.size())
                return Diagnostic{"Invalid reduction number", t.line, t.column};
            const auto& p = g.productions[a.target];
            if (p.rhs.size() > values.size())
                return Diagnostic{"Invalid reduction length", t.line, t.column};
            auto base = values.size() - p.rhs.size();
            auto next = c.goTo.find({states[base], p.lhs});
            if (next == c.goTo.end())
                return Diagnostic{"Missing GOTO for " + g.names[p.lhs], t.line, t.column};
            std::vector<SemanticValue> rhs;
            for (auto i = base; i < values.size(); ++i) rhs.push_back(std::move(values[i]));
            auto result = reduceValue(g, p, rhs);
            if (auto failure = std::get_if<Diagnostic>(&result)) return *failure;
            values.resize(base);
            states.resize(base + 1);
            values.push_back(std::move(std::get<SemanticValue>(result)));
            states.push_back(next->second);
        } else {
            if (t.kind != "EOF" || values.size() != 1 || !std::holds_alternative<Ast>(values[0]))
                return Diagnostic{"Invalid accept state"};
            out.root = std::get<Ast>(values[0]);
            if (!out.root || out.root->kind != AstKind::Program)
                return Diagnostic{"Expected Program root"};
            return out;
        }
    }
    return Diagnostic{"Unexpected shift of EOF"};
}
