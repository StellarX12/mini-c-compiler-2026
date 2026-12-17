#include "lexer/lexer.h"

#include <array>
#include <bitset>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

struct Rule {
    std::string kind;
    bool skip = false;
};

struct Re {
    enum class Kind { Set, Concat, Alt, Star, Plus, Opt } kind = Kind::Set;
    std::bitset<256> bits;
    std::vector<Re> kids;
};

struct Nfa {
    struct State {
        std::vector<int> eps;
        std::vector<std::pair<unsigned char, int>> trans;
        int rule = -1;
    };
    std::vector<State> states;

    int add() {
        states.push_back({});
        return static_cast<int>(states.size() - 1);
    }
};

struct Frag {
    int start = 0;
    int accept = 0;
};

struct DfaState {
    std::array<int, 256> next{};
    int rule = -1;

    DfaState() { next.fill(-1); }
};

struct Dfa {
    int start = 0;
    std::vector<DfaState> states;
};

struct Parser {
    const std::string& text;
    std::size_t i = 0;

    explicit Parser(const std::string& source) : text(source) {}

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error(message);
    }

    bool end() const { return i >= text.size(); }

    char peek() const { return end() ? '\0' : text[i]; }

    unsigned char escaped() {
        if (end()) {
            fail("转义不完整");
        }
        const char c = text[i++];
        if (c == 't') {
            return '\t';
        }
        if (c == 'r') {
            return '\r';
        }
        if (c == 'n') {
            return '\n';
        }
        return static_cast<unsigned char>(c);
    }

    unsigned char classChar() {
        if (end()) {
            fail("字符类未闭合");
        }
        if (text[i] == '\\') {
            ++i;
            return escaped();
        }
        return static_cast<unsigned char>(text[i++]);
    }

    Re parseExpr();
    Re parseTerm();
    Re parseFactor();
    Re parseAtom();
};

Re makeSet(const std::bitset<256>& bits) {
    Re node;
    node.kind = Re::Kind::Set;
    node.bits = bits;
    return node;
}

Re wrap(Re::Kind kind, Re child) {
    Re node;
    node.kind = kind;
    node.kids.push_back(std::move(child));
    return node;
}

Re Parser::parseExpr() {
    Re left = parseTerm();
    while (!end() && peek() == '|') {
        ++i;
        Re right = parseTerm();
        Re alt;
        alt.kind = Re::Kind::Alt;
        alt.kids.push_back(std::move(left));
        alt.kids.push_back(std::move(right));
        left = std::move(alt);
    }
    return left;
}

Re Parser::parseTerm() {
    if (end() || peek() == '|' || peek() == ')') {
        fail("正规表达式缺少内容");
    }
    Re left = parseFactor();
    while (!end() && peek() != '|' && peek() != ')') {
        Re right = parseFactor();
        Re cat;
        cat.kind = Re::Kind::Concat;
        cat.kids.push_back(std::move(left));
        cat.kids.push_back(std::move(right));
        left = std::move(cat);
    }
    return left;
}

Re Parser::parseFactor() {
    Re atom = parseAtom();
    while (!end() && (peek() == '*' || peek() == '+' || peek() == '?')) {
        const char quantifier = text[i++];
        if (quantifier == '*') {
            atom = wrap(Re::Kind::Star, std::move(atom));
        } else if (quantifier == '+') {
            atom = wrap(Re::Kind::Plus, std::move(atom));
        } else {
            atom = wrap(Re::Kind::Opt, std::move(atom));
        }
    }
    return atom;
}

Re Parser::parseAtom() {
    if (end()) {
        fail("正规表达式缺少内容");
    }
    if (peek() == '(') {
        ++i;
        Re inner = parseExpr();
        if (peek() != ')') {
            fail("括号未闭合");
        }
        ++i;
        return inner;
    }
    if (peek() == '[') {
        ++i;
        const bool negated = peek() == '^' && (i + 1 < text.size());
        if (negated) {
            ++i;
        }
        std::bitset<256> bits;
        bool any = false;
        while (!end() && !(peek() == ']' && any)) {
            const unsigned char low = classChar();
            any = true;
            if (!end() && peek() == '-' && i + 1 < text.size() && text[i + 1] != ']') {
                ++i;
                const unsigned char high = classChar();
                if (low > high) {
                    fail("字符类范围无效");
                }
                for (int value = low; value <= high; ++value) {
                    bits.set(static_cast<std::size_t>(value));
                }
            } else {
                bits.set(low);
            }
        }
        if (peek() != ']') {
            fail("字符类未闭合");
        }
        ++i;
        if (!any) {
            fail("字符类为空");
        }
        if (negated) {
            bits.flip();
        }
        return makeSet(bits);
    }
    if (peek() == '*' || peek() == '+' || peek() == '?' || peek() == '|' || peek() == ')') {
        fail("正规表达式不合法");
    }
    unsigned char value = 0;
    if (peek() == '\\') {
        ++i;
        value = escaped();
    } else {
        value = static_cast<unsigned char>(text[i++]);
    }
    std::bitset<256> bits;
    bits.set(value);
    return makeSet(bits);
}

Re parseRegex(const std::string& text) {
    Parser parser(text);
    Re node = parser.parseExpr();
    if (!parser.end()) {
        parser.fail("正规表达式有多余字符");
    }
    return node;
}

Frag compileNode(Nfa& nfa, const Re& node) {
    switch (node.kind) {
        case Re::Kind::Set: {
            const int start = nfa.add();
            const int accept = nfa.add();
            for (int value = 0; value < 256; ++value) {
                if (node.bits.test(static_cast<std::size_t>(value))) {
                    nfa.states[start].trans.push_back(
                        {static_cast<unsigned char>(value), accept});
                }
            }
            return {start, accept};
        }
        case Re::Kind::Concat: {
            Frag left = compileNode(nfa, node.kids[0]);
            Frag right = compileNode(nfa, node.kids[1]);
            nfa.states[left.accept].eps.push_back(right.start);
            return {left.start, right.accept};
        }
        case Re::Kind::Alt: {
            Frag left = compileNode(nfa, node.kids[0]);
            Frag right = compileNode(nfa, node.kids[1]);
            const int start = nfa.add();
            const int accept = nfa.add();
            nfa.states[start].eps.push_back(left.start);
            nfa.states[start].eps.push_back(right.start);
            nfa.states[left.accept].eps.push_back(accept);
            nfa.states[right.accept].eps.push_back(accept);
            return {start, accept};
        }
        case Re::Kind::Star: {
            Frag inner = compileNode(nfa, node.kids[0]);
            const int start = nfa.add();
            const int accept = nfa.add();
            nfa.states[start].eps.push_back(inner.start);
            nfa.states[start].eps.push_back(accept);
            nfa.states[inner.accept].eps.push_back(inner.start);
            nfa.states[inner.accept].eps.push_back(accept);
            return {start, accept};
        }
        case Re::Kind::Plus: {
            Frag inner = compileNode(nfa, node.kids[0]);
            const int accept = nfa.add();
            nfa.states[inner.accept].eps.push_back(inner.start);
            nfa.states[inner.accept].eps.push_back(accept);
            return {inner.start, accept};
        }
        case Re::Kind::Opt: {
            Frag inner = compileNode(nfa, node.kids[0]);
            const int start = nfa.add();
            const int accept = nfa.add();
            nfa.states[start].eps.push_back(inner.start);
            nfa.states[start].eps.push_back(accept);
            nfa.states[inner.accept].eps.push_back(accept);
            return {start, accept};
        }
    }
    throw std::runtime_error("正规表达式不合法");
}

std::set<int> epsilonClosure(const Nfa& nfa, std::set<int> seed) {
    std::vector<int> stack(seed.begin(), seed.end());
    for (std::size_t i = 0; i < stack.size(); ++i) {
        for (int next : nfa.states[stack[i]].eps) {
            if (seed.insert(next).second) {
                stack.push_back(next);
            }
        }
    }
    return seed;
}

Dfa determinize(const Nfa& nfa, int nfaStart) {
    using Set = std::set<int>;
    std::map<Set, int> ids;
    std::vector<Set> sets;
    Dfa dfa;

    auto add = [&](Set states) {
        const auto found = ids.find(states);
        if (found != ids.end()) {
            return found->second;
        }
        const int id = static_cast<int>(sets.size());
        ids.emplace(states, id);
        sets.push_back(states);
        DfaState state;
        int best = -1;
        for (int nfaState : states) {
            const int rule = nfa.states[nfaState].rule;
            if (rule >= 0 && (best < 0 || rule < best)) {
                best = rule;
            }
        }
        state.rule = best;
        dfa.states.push_back(std::move(state));
        return id;
    };

    dfa.start = add(epsilonClosure(nfa, {nfaStart}));
    for (int index = 0; index < static_cast<int>(sets.size()); ++index) {
        std::array<std::vector<int>, 256> moved;
        for (int nfaState : sets[index]) {
            for (const auto& edge : nfa.states[nfaState].trans) {
                moved[edge.first].push_back(edge.second);
            }
        }
        for (int symbol = 0; symbol < 256; ++symbol) {
            if (moved[symbol].empty()) {
                continue;
            }
            const int target = add(epsilonClosure(
                nfa, std::set<int>(moved[symbol].begin(), moved[symbol].end())));
            dfa.states[index].next[static_cast<std::size_t>(symbol)] = target;
        }
    }
    return dfa;
}

Dfa minimize(Dfa dfa) {
    const int count = static_cast<int>(dfa.states.size());
    if (count == 0) {
        return dfa;
    }
    std::map<int, int> ruleGroup;
    std::vector<int> group(count);
    int groupCount = 0;
    for (int state = 0; state < count; ++state) {
        const int key = dfa.states[state].rule;
        const auto found = ruleGroup.find(key);
        if (found == ruleGroup.end()) {
            ruleGroup.emplace(key, groupCount);
            group[state] = groupCount++;
        } else {
            group[state] = found->second;
        }
    }

    for (int round = 0; round < count; ++round) {
        std::map<std::pair<int, std::vector<int>>, int> fresh;
        std::vector<int> nextGroup(count);
        int nextCount = 0;
        for (int state = 0; state < count; ++state) {
            std::vector<int> signature(256);
            for (int symbol = 0; symbol < 256; ++symbol) {
                const int target = dfa.states[state].next[static_cast<std::size_t>(symbol)];
                signature[symbol] = target < 0 ? -1 : group[target];
            }
            const std::pair<int, std::vector<int>> key{group[state], signature};
            const auto found = fresh.find(key);
            if (found == fresh.end()) {
                fresh.emplace(key, nextCount);
                nextGroup[state] = nextCount++;
            } else {
                nextGroup[state] = found->second;
            }
        }
        group.swap(nextGroup);
        if (nextCount == groupCount) {
            break;
        }
        groupCount = nextCount;
    }

    Dfa minimal;
    minimal.states.resize(groupCount);
    std::vector<int> representative(groupCount, -1);
    for (int state = 0; state < count; ++state) {
        if (representative[group[state]] < 0) {
            representative[group[state]] = state;
        }
    }
    for (int id = 0; id < groupCount; ++id) {
        const DfaState& source = dfa.states[representative[id]];
        minimal.states[id].rule = source.rule;
        for (int symbol = 0; symbol < 256; ++symbol) {
            const int target = source.next[static_cast<std::size_t>(symbol)];
            minimal.states[id].next[static_cast<std::size_t>(symbol)] =
                target < 0 ? -1 : group[target];
        }
    }
    minimal.start = group[dfa.start];
    return minimal;
}

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

Diagnostic fail(const std::string& message, int line = 0, int column = 0) {
    return Diagnostic{message, line, column};
}

void advance(const std::string& text, std::size_t& index, int& line, int& column, std::size_t end) {
    while (index < end) {
        if (text[index] == '\r') {
            ++index;
            if (index < end && text[index] == '\n') {
                ++index;
            }
            ++line;
            column = 1;
        } else if (text[index] == '\n') {
            ++index;
            ++line;
            column = 1;
        } else {
            ++index;
            ++column;
        }
    }
}

std::string readFile(const std::filesystem::path& path, bool& opened) {
    std::ifstream input(path, std::ios::binary);
    opened = static_cast<bool>(input);
    if (!opened) {
        return {};
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    std::string text = buffer.str();
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    return text;
}

std::string showChar(unsigned char value) {
    if (value >= 32 && value < 127) {
        return std::string("'") + static_cast<char>(value) + "'";
    }
    std::ostringstream out;
    out << "字节 0x" << std::hex << static_cast<int>(value);
    return out.str();
}

}  // namespace

struct Lexer::Impl {
    Dfa dfa;
    std::vector<Rule> rules;
    std::set<std::string> keywords;
};

Result<Lexer> buildLexer(const std::filesystem::path& rulesPath) {
    bool opened = false;
    const std::string text = readFile(rulesPath, opened);
    if (!opened) {
        return fail("无法读取规则文件");
    }

    enum class Section { None, Keywords, Rules };
    Section section = Section::None;
    std::set<std::string> keywords;
    std::vector<std::pair<int, std::string>> ruleLines;
    std::vector<Rule> rules;

    std::size_t cursor = 0;
    int lineNo = 1;
    while (cursor < text.size()) {
        std::size_t end = text.find('\n', cursor);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(cursor, end - cursor);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        cursor = end < text.size() ? end + 1 : end;

        const std::string content = trim(line);
        if (!content.empty() && content[0] != '#') {
            if (content == "[keywords]") {
                section = Section::Keywords;
            } else if (content == "[rules]") {
                section = Section::Rules;
            } else if (section == Section::Keywords) {
                keywords.insert(content);
            } else if (section == Section::Rules) {
                const std::size_t colon = content.find(':');
                if (colon == std::string::npos) {
                    return fail("规则格式错误，缺少冒号", lineNo);
                }
                Rule rule;
                rule.kind = trim(content.substr(0, colon));
                const std::string regex = trim(content.substr(colon + 1));
                if (rule.kind.empty() || regex.empty()) {
                    return fail("规则格式错误", lineNo);
                }
                rule.skip = rule.kind == "SKIP";
                ruleLines.emplace_back(lineNo, regex);
                rules.push_back(std::move(rule));
            } else {
                return fail("规则出现在 [keywords] 或 [rules] 之前", lineNo);
            }
        }
        ++lineNo;
    }

    if (rules.empty()) {
        return fail("规则文件没有词法规则");
    }

    Nfa nfa;
    const int globalStart = nfa.add();
    for (std::size_t index = 0; index < rules.size(); ++index) {
        try {
            const Re node = parseRegex(ruleLines[index].second);
            const Frag frag = compileNode(nfa, node);
            nfa.states[globalStart].eps.push_back(frag.start);
            nfa.states[frag.accept].rule = static_cast<int>(index);
        } catch (const std::runtime_error& error) {
            return fail(std::string("正规表达式不合法: ") + error.what(), ruleLines[index].first);
        }
    }

    Lexer lexer;
    lexer.impl = std::make_shared<Lexer::Impl>();
    lexer.impl->dfa = minimize(determinize(nfa, globalStart));
    lexer.impl->rules = std::move(rules);
    lexer.impl->keywords = std::move(keywords);
    return lexer;
}

Result<std::vector<Token>> scan(const Lexer& lexer, const std::filesystem::path& sourcePath) {
    if (!lexer.impl) {
        return fail("词法分析器无效");
    }
    bool opened = false;
    const std::string text = readFile(sourcePath, opened);
    if (!opened) {
        return fail("无法读取源程序");
    }

    const Dfa& dfa = lexer.impl->dfa;
    const std::vector<Rule>& rules = lexer.impl->rules;
    std::vector<Token> tokens;
    std::size_t index = 0;
    int line = 1;
    int column = 1;

    while (index < text.size()) {
        int state = dfa.start;
        std::size_t accepted = index;
        int acceptedRule = -1;
        std::size_t cursor = index;
        bool moved = false;
        while (cursor < text.size()) {
            const unsigned char symbol = static_cast<unsigned char>(text[cursor]);
            const int next = dfa.states[state].next[symbol];
            if (next < 0) {
                break;
            }
            state = next;
            ++cursor;
            moved = true;
            if (dfa.states[state].rule >= 0) {
                accepted = cursor;
                acceptedRule = dfa.states[state].rule;
            }
        }
        if (!moved || acceptedRule < 0 || accepted == index) {
            return fail("非法字符 " + showChar(static_cast<unsigned char>(text[index])), line, column);
        }

        const Rule& rule = rules[acceptedRule];
        if (!rule.skip) {
            Token token;
            token.lexeme = text.substr(index, accepted - index);
            token.kind = rule.kind;
            if (token.kind == "IDENT" && lexer.impl->keywords.count(token.lexeme) != 0) {
                token.kind = token.lexeme;
            }
            token.line = line;
            token.column = column;
            tokens.push_back(std::move(token));
        }
        advance(text, index, line, column, accepted);
    }

    tokens.push_back(Token{"EOF", "", line, column});
    return tokens;
}
