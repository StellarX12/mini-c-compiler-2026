#include "ast/ast.h"
#include "ir/ir.h"
#include "lexer/lexer.h"
#include "parser/parser.h"

#include <array>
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

constexpr std::array<const char*, 7> outputNames = {
    "tokens.txt", "slr-table.txt", "parse-trace.txt", "ast.txt", "ast.dot", "ast.svg", "ir.txt"
};

Options parseOptions(int argc, fs::path::value_type** argv) {
    Options options;
    for (int i = 1; i < argc; i += 2) {
        const auto argument = fs::path(argv[i]).u8string();
        fs::path* destination = nullptr;
        if (argument == "--lexer") destination = &options.lexerRules;
        else if (argument == "--grammar") destination = &options.grammar;
        else if (argument == "--source") destination = &options.source;
        else if (argument == "--out") destination = &options.output;
        else throw std::runtime_error("Unknown option: " + argument);
        if (i + 1 == argc || fs::path(argv[i + 1]).u8string().rfind("--", 0) == 0) {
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

// 七个文件先写到同一临时目录。全部写完后再替换旧结果，保留目录里的其他文件。
template<class Writer>
void saveOutputs(const Options& options, Writer write) {
    const auto& dir = options.output;
    const auto staging = dir / ".mini-c-pending";
    const auto backup = staging / "previous";
    fs::create_directories(dir);
    if (!fs::create_directory(staging)) {
        throw std::runtime_error("Output directory is busy: " + staging.u8string());
    }

    std::size_t installed = 0;
    try {
        fs::create_directory(backup);
        write(staging);
        for (const auto* name : outputNames) {
            const auto target = dir / name;
            const auto status = fs::symlink_status(target);
            if (fs::exists(status)) {
                if (!fs::is_regular_file(status) ||
                    fs::equivalent(target, options.source) || fs::equivalent(target, options.lexerRules) ||
                    fs::equivalent(target, options.grammar)) {
                    throw std::runtime_error("Cannot replace " + target.u8string());
                }
                fs::rename(target, backup / name);
            }
            fs::rename(staging / name, target);
            ++installed;
        }
    } catch (...) {
        // 如果替换途中失败，恢复原文件；恢复本身失败时保留备份供检查。
        for (std::size_t i = 0; i < installed; ++i) fs::remove(dir / outputNames[i]);
        for (const auto* name : outputNames) {
            if (fs::exists(backup / name)) fs::rename(backup / name, dir / name);
        }
        fs::remove_all(staging);
        throw;
    }
    fs::remove_all(staging);
}

void compile(const Options& options) {
    const auto lexer = take(buildLexer(options.lexerRules), "Lexer rules", options.lexerRules);
    const auto tokens = take(scan(lexer, options.source), "Lexical analysis", options.source);
    const auto parser = take(buildParser(options.grammar), "Grammar", options.grammar);
    const auto parsed = take(parse(parser, tokens), "Syntax analysis", options.source);
    const auto code = take(generateIr(parsed.root), "IR generation", options.source);

    try {
        saveOutputs(options, [&](const fs::path& dir) {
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
        });
    } catch (const std::exception& error) {
        throw std::runtime_error("Export: " + options.output.u8string() + ": " + error.what());
    }

    for (const auto* name : outputNames) {
        std::cout << (options.output / name).u8string() << '\n';
    }
}
}

#ifdef _WIN32
// 直接使用 Windows 的宽字符参数，避免中文路径经本地代码页转换后失真。
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    if (argc == 2 && fs::path(argv[1]) == "--help") {
        std::cout << usage << "\n"
                  << "  --lexer    Lexical rules file\n"
                  << "  --grammar  SLR grammar file\n"
                  << "  --source   mini-C source file\n"
                  << "  --out      Output directory (default: output)\n";
        return 0;
    }
    Options options;
    try {
        options = parseOptions(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n' << usage << '\n';
        return 1;
    }
    try {
        compile(options);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
