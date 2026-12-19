//  slr-final-phase-3：【生成器验证】，共享独立测试的断言、结果解包和 UTF-8 文件读写。
#pragma once
#include "common/diagnostic.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace parser_test {
//  slr-final-phase-3：【生成器验证】，确保 Release 模式下也执行测试条件。
inline void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

//  slr-final-phase-3：【生成器验证】，解包成功结果并保留意外诊断的内容。
template<class T>
T take(Result<T> result) {
    if (const auto* error = std::get_if<Diagnostic>(&result))
        throw std::runtime_error(error->message);
    return std::get<T>(std::move(result));
}

//  slr-final-phase-3：【生成器验证】，读取测试输入或保存的输出并统一 CRLF。
inline std::string read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    require(static_cast<bool>(in), "Cannot open " + path.generic_u8string());
    std::string text, line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        text += line + '\n';
    }
    require(in.eof(), "Cannot read " + path.generic_u8string());
    return text;
}

//  slr-final-phase-3：【生成器验证】，关闭输出流后检查保存是否成功。
inline void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    require(static_cast<bool>(out), "Cannot open " + path.generic_u8string());
    out << text;
    out.close();
    require(static_cast<bool>(out), "Cannot write " + path.generic_u8string());
}
}
