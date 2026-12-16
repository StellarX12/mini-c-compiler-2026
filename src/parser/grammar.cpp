//  slr-parser-phase-1：【编写文法文件】，从文法文件读取符号和产生式，并按编号打印。
#include "parser.h"

#include <fstream>
#include <ostream>

namespace {
struct Word {
    std::string text;
    int column;
};

struct Rule {
    int line;
    std::vector<Word> words;
};

//  slr-parser-phase-1：【编写文法文件】，按空白切分一行，列号按字节从 1 计。
std::vector<Word> split(const std::string& line) {
    constexpr auto space = " \t\r\n\f\v";
    std::vector<Word> words;
    auto pos = line.find_first_not_of(space);
    while (pos != std::string::npos) {
        auto end = line.find_first_of(space, pos);
        words.push_back({line.substr(pos, end - pos), static_cast<int>(pos + 1)});
        if (end == std::string::npos) break;
        pos = line.find_first_not_of(space, end);
    }
    return words;
}

//  slr-parser-phase-1：【编写文法文件】，识别 EPS、EOF、__START__、箭头和 % 指令。
bool reserved(const std::string& name) {
    return name == "EPS" || name == "EOF" || name == "__START__" ||
           name == "->" || name[0] == '%';
}

//  slr-parser-phase-1：【编写文法文件】，同名符号只分配一次编号，并记入终结符或非终结符集合。
SymbolId addSymbol(Grammar& g, const std::string& name, bool terminal) {
    auto [it, inserted] = g.ids.emplace(name, g.names.size());
    if (inserted) {
        g.names.push_back(name);
        (terminal ? g.terminals : g.nonterminals).insert(it->second);
    }
    return it->second;
}
}  // namespace

//  slr-parser-phase-1：【编写文法文件】，两遍读取文法文件，失败时只返回一条诊断。
Result<Grammar> readGrammar(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) return Diagnostic{"Cannot open grammar file"};

    Grammar g;
    std::vector<Rule> rules;
    Word start{};
    int startLine = 0;
    int line = 0;
    //  slr-parser-phase-1：【编写文法文件】，第一遍只登记符号，允许右部引用后文定义的非终结符。
    for (std::string text; std::getline(input, text);) {
        ++line;
        if (line == 1 && text.compare(0, 3, "\xEF\xBB\xBF") == 0)
            text.erase(0, 3);
        auto words = split(text);
        if (words.empty()) continue;
        const auto& first = words.front();
        if (first.text == "%start") {
            if (startLine || words.size() != 2 || reserved(words[1].text))
                return Diagnostic{"Expected a single %start declaration with one symbol", line, first.column};
            start = words[1];
            startLine = line;
        } else if (first.text == "%token") {
            if (words.size() < 2)
                return Diagnostic{"Empty %token declaration", line, first.column};
            for (std::size_t i = 1; i < words.size(); ++i) {
                const auto& w = words[i];
                if (reserved(w.text) || g.ids.count(w.text))
                    return Diagnostic{"Reserved or duplicate token: " + w.text, line, w.column};
                addSymbol(g, w.text, true);
            }
        } else {
            if (reserved(first.text) || words.size() < 3 || words[1].text != "->")
                return Diagnostic{"Expected LHS -> symbols or LHS -> EPS", line, first.column};
            auto id = addSymbol(g, first.text, false);
            if (g.terminals.count(id))
                return Diagnostic{"Terminal on left: " + first.text, line, first.column};
            rules.push_back({line, std::move(words)});
        }
    }
    if (input.bad() || !input.eof()) return Diagnostic{"Cannot read grammar file"};
    if (!startLine) return Diagnostic{"Missing %start"};
    if (!g.ids.count(start.text) || !g.nonterminals.count(g.ids.at(start.text)))
        return Diagnostic{"Invalid start symbol: " + start.text, startLine, start.column};

    g.start = g.ids.at(start.text);
    g.eof = addSymbol(g, "EOF", true);
    auto augmented = addSymbol(g, "__START__", false);
    g.productions.push_back({0, augmented, {g.start}, 0});

    //  slr-parser-phase-1：【编写文法文件】，第二遍解析右部。EPS 只影响右部长度，不进入符号表。
    for (const auto& rule : rules) {
        const auto& words = rule.words;
        Production p{g.productions.size(), g.ids.at(words[0].text), {}, rule.line};
        for (std::size_t i = 2; i < words.size(); ++i) {
            const auto& w = words[i];
            if (w.text == "EPS" && words.size() == 3) break;
            if (reserved(w.text))
                return Diagnostic{"Invalid RHS symbol: " + w.text, rule.line, w.column};
            auto it = g.ids.find(w.text);
            if (it == g.ids.end())
                return Diagnostic{"Undefined symbol: " + w.text, rule.line, w.column};
            p.rhs.push_back(it->second);
        }
        g.productions.push_back(std::move(p));
    }
    return g;
}

//  slr-parser-phase-1：【编写文法文件】，打印全部产生式，空右部重新显示为 EPS。
void printGrammar(const Grammar& g, std::ostream& out) {
    for (const auto& p : g.productions) {
        out << '(' << p.id << ") " << g.names.at(p.lhs) << " ->";
        if (p.rhs.empty()) out << " EPS";
        for (auto id : p.rhs) out << ' ' << g.names.at(id);
        out << '\n';
    }
}
