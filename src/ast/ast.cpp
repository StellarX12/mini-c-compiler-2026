#include "ast.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace {
const char* kindName(AstKind kind) {
    switch (kind) {
    case AstKind::Program: return "Program";
    case AstKind::Block: return "Block";
    case AstKind::VarDecl: return "VarDecl";
    case AstKind::Assign: return "Assign";
    case AstKind::If: return "If";
    case AstKind::While: return "While";
    case AstKind::Read: return "Read";
    case AstKind::Write: return "Write";
    case AstKind::Binary: return "Binary";
    case AstKind::Identifier: return "Identifier";
    case AstKind::Number: return "Number";
    }
    throw std::runtime_error("AST: unknown node kind");
}

// DOT 和文本均转义控制字符，保持一个节点占一行。
std::string label(const Ast& node) {
    std::string result = kindName(node->kind);
    if (!node->text.empty()) result += ": " + node->text;
    return result;
}

std::string escape(const std::string& text, bool dot) {
    std::string result;
    for (unsigned char c : text) {
        switch (c) {
        case '\\': result += "\\\\"; break;
        case '"': result += dot ? "\\\"" : "\""; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if (c < 32 || c == 127) result += '?';
            else result += static_cast<char>(c);
        }
    }
    return result;
}

// 只检测当前路径中的环；同一叶节点被不同父节点引用时按出现位置展示。
class PathGuard {
public:
    PathGuard(std::unordered_set<const AstNode*>& path, const Ast& node)
        : path_(path), node_(node.get()) {
        if (!node_) throw std::runtime_error("AST: null node");
        if (!path_.insert(node_).second) throw std::runtime_error("AST: cycle detected");
    }
    ~PathGuard() { path_.erase(node_); }
private:
    std::unordered_set<const AstNode*>& path_;
    const AstNode* node_;
};

void writeText(const Ast& node, std::ostream& out, std::size_t depth,
               std::unordered_set<const AstNode*>& path) {
    PathGuard guard(path, node);
    out << std::string(depth * 2, ' ') << escape(label(node), false) << '\n';
    for (const auto& child : node->children) writeText(child, out, depth + 1, path);
}

std::size_t writeDot(const Ast& node, std::ostream& out, std::size_t& next,
                     std::unordered_set<const AstNode*>& path) {
    PathGuard guard(path, node);
    const auto id = next++;
    out << "  n" << id << " [label=\"" << escape(label(node), true) << "\"];\n";
    for (const auto& child : node->children) {
        const auto childId = writeDot(child, out, next, path);
        out << "  n" << id << " -> n" << childId << ";\n";
    }
    return id;
}
}

void printAst(const Ast& root, std::ostream& output) {
    std::unordered_set<const AstNode*> path;
    // 先在内存中完成遍历，避免无效树产生部分输出。
    std::ostringstream text;
    writeText(root, text, 0, path);
    output << text.str();
    if (!output) throw std::runtime_error("AST: failed to write text");
}

void exportAstDot(const Ast& root, const std::string& outputPath) {
    std::ostringstream dot;
    dot << "digraph AST {\n  graph [ordering=out];\n"
           "  node [shape=box, fontname=\"Arial\"];\n";
    std::unordered_set<const AstNode*> path;
    std::size_t next = 0;
    writeDot(root, dot, next, path);
    dot << "}\n";
    std::ofstream output(std::filesystem::u8path(outputPath), std::ios::binary);
    if (!output) throw std::runtime_error("AST: cannot open DOT output: " + outputPath);
    output << dot.str();
    output.close();
    if (!output) throw std::runtime_error("AST: failed to write DOT output: " + outputPath);
}

namespace {
std::string xmlEscape(const std::string& text) {
    std::string result;
    for (char c : text) {
        switch (c) {
        case '&': result += "&amp;"; break;
        case '<': result += "&lt;"; break;
        case '>': result += "&gt;"; break;
        case '"': result += "&quot;"; break;
        default: result += c;
        }
    }
    return result;
}

struct Box {
    std::string text;
    double width;
    double span;
    double x = 0;
    double y = 0;
    std::vector<Box> children;
};

Box layout(const Ast& node, std::unordered_set<const AstNode*>& path) {
    PathGuard guard(path, node);
    Box box{escape(label(node), false), 0, 0, 0, 0, {}};
    // 按 UTF-8 字节保守留宽，中文标签不会因字节数高而被截断。
    box.width = std::max(100.0, box.text.size() * 9.0 + 24.0);
    double childrenWidth = 0;
    for (const auto& child : node->children) {
        box.children.push_back(layout(child, path));
        childrenWidth += box.children.back().span;
    }
    if (!box.children.empty()) childrenWidth += 20 * (box.children.size() - 1);
    box.span = std::max(box.width, childrenWidth);
    return box;
}

void place(Box& box, double left, double top, double& height) {
    box.x = left + box.span / 2;
    box.y = top;
    height = std::max(height, top + 56);
    double total = 0;
    for (const auto& child : box.children) total += child.span;
    if (!box.children.empty()) total += 20 * (box.children.size() - 1);
    double childLeft = left + (box.span - total) / 2;
    for (auto& child : box.children) {
        place(child, childLeft, top + 88, height);
        childLeft += child.span + 20;
    }
}

void draw(const Box& box, std::ostream& output) {
    for (const auto& child : box.children) {
        output << "<line x1=\"" << box.x << "\" y1=\"" << box.y + 36
               << "\" x2=\"" << child.x << "\" y2=\"" << child.y
               << "\" stroke=\"#64748b\"/>\n";
        draw(child, output);
    }
    output << "<rect x=\"" << box.x - box.width / 2 << "\" y=\"" << box.y
           << "\" width=\"" << box.width << "\" height=\"36\" rx=\"6\""
              " fill=\"#eff6ff\" stroke=\"#2563eb\"/>\n"
           << "<text x=\"" << box.x << "\" y=\"" << box.y + 23
           << "\" text-anchor=\"middle\" font-family=\"Arial, sans-serif\""
              " font-size=\"14\" fill=\"#172554\">"
           << xmlEscape(box.text) << "</text>\n";
}
}

void exportAstSvg(const Ast& root, const std::string& outputPath) {
    std::unordered_set<const AstNode*> path;
    auto box = layout(root, path);
    double height = 0;
    place(box, 20, 20, height);
    std::ofstream output(std::filesystem::u8path(outputPath), std::ios::binary);
    if (!output) throw std::runtime_error("AST: cannot open SVG output: " + outputPath);
    output << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << box.span + 40
           << "\" height=\"" << height << "\" viewBox=\"0 0 " << box.span + 40
           << ' ' << height << "\">\n<rect width=\"100%\" height=\"100%\" fill=\"white\"/>\n";
    draw(box, output);
    output << "</svg>\n";
    output.close();
    if (!output) throw std::runtime_error("AST: failed to write SVG output: " + outputPath);
}
