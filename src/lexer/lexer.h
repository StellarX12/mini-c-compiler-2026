#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "common/diagnostic.h"
#include "common/token.h"

struct Lexer {
    struct Impl;
    std::shared_ptr<Impl> impl;
};

Result<Lexer> buildLexer(const std::filesystem::path& rulesPath);

Result<std::vector<Token>> scan(const Lexer& lexer,
                                const std::filesystem::path& sourcePath);
