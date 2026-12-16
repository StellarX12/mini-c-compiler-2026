#include "ast/ast.h"
#include "ir/ir.h"
#include "lexer/lexer.h"
#include "parser/parser.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
namespace fs = std::filesystem;

struct Options {
    fs::path lexerRules;
    fs::path grammar;
    fs::path source;
    fs::path output = "output";
};

constexpr const char* usage =
    "Usage: mini-c --lexer <rules> --grammar <grammar> --source <program> [--out <directory>]";

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; i += 2) {
        const std::string argument = argv[i];
        fs::path* destination = nullptr;
        if (argument == "--lexer") destination = &options.lexerRules;
        else if (argument == "--grammar") destination = &options.grammar;
        else if (argument == "--source") destination = &options.source;
        else if (argument == "--out") destination = &options.output;
        else throw std::runtime_error("Unknown option: " + argument);
        if (i + 1 == argc || std::string(argv[i + 1]).rfind("--", 0) == 0) {
            throw std::runtime_error("Missing value for " + argument);
        }
        *destination = fs::path(argv[i + 1]);
        if (destination->empty()) throw std::runtime_error("Empty path for " + argument);
    }
    if (options.lexerRules.empty() || options.grammar.empty() || options.source.empty()) {
        throw std::runtime_error("--lexer, --grammar and --source are required");
    }
    return options;
}

template<class T>
T take(Result<T> result, const char* stage, const fs::path& path) {
    if (const auto* error = std::get_if<Diagnostic>(&result)) {
        std::ostringstream message;
        message << stage << ": " << path.u8string();
        if (error->line > 0) {
            message << ':' << error->line;
            if (error->column > 0) message << ':' << error->column;
        }
        message << ": " << error->message;
        throw std::runtime_error(message.str());
    }
    return std::get<T>(std::move(result));
}

template<class Writer>
void saveText(const fs::path& path, Writer write) {
    std::ofstream output(path, std::ios::binary);
    if (!output) throw std::runtime_error("Cannot open " + path.u8string());
    write(output);
    output.close();
    if (!output) throw std::runtime_error("Cannot write " + path.u8string());
}

void compile(const Options& options) {
    const auto lexer = take(buildLexer(options.lexerRules), "Lexer rules", options.lexerRules);
    const auto tokens = take(scan(lexer, options.source), "Lexical analysis", options.source);
    const auto parser = take(buildParser(options.grammar), "Grammar", options.grammar);
    const auto parsed = take(parse(parser, tokens), "Syntax analysis", options.source);
    const auto code = take(generateIr(parsed.root), "IR generation", options.source);

    const auto& dir = options.output;
    try {
        fs::create_directories(dir);
        saveText(dir / "tokens.txt", [&](std::ostream& out) {
            for (const auto& token : tokens) {
                out << token.kind << '\t' << token.lexeme << '\t'
                    << token.line << '\t' << token.column << '\n';
            }
        });
        saveText(dir / "slr-table.txt", [&](std::ostream& out) { writeParseTable(parser, out); });
        saveText(dir / "parse-trace.txt", [&](std::ostream& out) {
            for (const auto& action : parsed.trace) out << action << '\n';
        });
        saveText(dir / "ast.txt", [&](std::ostream& out) { printAst(parsed.root, out); });
        exportAstDot(parsed.root, (dir / "ast.dot").u8string());
        exportAstSvg(parsed.root, (dir / "ast.svg").u8string());
        saveText(dir / "ir.txt", [&](std::ostream& out) { writeIr(code, out); });
    } catch (const std::runtime_error& error) {
        throw std::runtime_error("Export: " + dir.u8string() + ": " + error.what());
    }

    for (const auto* name : {"tokens.txt", "slr-table.txt", "parse-trace.txt",
                             "ast.txt", "ast.dot", "ast.svg", "ir.txt"}) {
        std::cout << (dir / name).u8string() << '\n';
    }
}
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << usage << '\n';
        return 0;
    }
    Options options;
    try {
        options = parseOptions(argc, argv);
    } catch (const std::runtime_error& error) {
        std::cerr << error.what() << '\n' << usage << '\n';
        return 1;
    }
    try {
        compile(options);
        return 0;
    } catch (const std::runtime_error& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
