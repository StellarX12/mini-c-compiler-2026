//  slr-parser-phase-1：【编写文法文件】，文法读取的独立检查程序，不进入统一入口。
#include "parser/parser.h"
#include <iostream>

//  slr-parser-phase-1：【编写文法文件】，成功返回 0，文法错误返回 1，参数个数错误返回 2。
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: grammar_dump <grammar-file>\n";
        return 2;
    }
    auto result = readGrammar(argv[1]);
    if (auto error = std::get_if<Diagnostic>(&result)) {
        std::cerr << argv[1] << ':' << error->line << ':' << error->column
                  << ": " << error->message << '\n';
        return 1;
    }
    const auto& grammar = std::get<Grammar>(result);
    printGrammar(grammar, std::cout);
    std::cout << "Productions: " << grammar.productions.size()
              << ", terminals: " << grammar.terminals.size()
              << ", nonterminals: " << grammar.nonterminals.size() << '\n';
}
