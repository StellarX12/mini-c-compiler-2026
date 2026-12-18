# AST 与可视化初版

Issue #28 的真实源程序测试、完整节点覆盖与待集成事项见 [AST 最终测试记录](../report/AST最终测试记录.md)。用例和预期见 [测试说明](../../tests/expected/AST测试用例说明.md)。根目录构建后运行 CTest 即包含新增的 `ast_source_test`；可另外用 Python 3 运行 `python tests/ast/check_exports.py` 验证统一入口和 SVG 布局。

负责人：于恩熙。对应 Issue #15，设计见 [AST 与测试系统设计](../report/AST与测试系统设计.md)。

## 接口与集成

`src/ast/ast.h` 保留现有 `AstKind`、`AstNode`、`Ast` 和内联 `makeNode`，与语法模块兼容。补充的三个导出函数在 `src/ast/ast.cpp` 实现，统一入口构建时需链接这个源文件。

```cpp
void printAst(const Ast& root, std::ostream& output);
void exportAstDot(const Ast& root, const std::string& outputPath);
void exportAstSvg(const Ast& root, const std::string& outputPath);
```

导出不修改节点。文本使用两空格缩进，DOT 使用独立节点编号并转义标签；SVG 直接绘制节点和连线，可用浏览器打开，不需要 Graphviz。调用方创建输出目录并提供路径，UTF-8 路径使用 `path.u8string()` 传入。空根、空子节点、环、未知节点类型或输出失败时抛出 `std::runtime_error`，入口应捕获并停止后续处理。空 `Program` 是合法树。

示例只手工构造 `examples/ast-demo.mc` 对应的树，不解析源文件，不替代词法或语法模块。`examples/ast_demo.cpp`、`tests/ast/ast_test.cpp` 都是独立程序，不应与正式入口一起链接。

## 构建与运行

下面命令从仓库根目录执行，需要支持 C++17 的编译器和 CMake；在 Windows 上可使用安装 C++ 工具的 Visual Studio。

```powershell
cmake -S tests/ast -B tmp/build/ast
cmake --build tmp/build/ast --config Release
ctest --test-dir tmp/build/ast -C Release --output-on-failure
```

Visual Studio 多配置生成器下运行：

```powershell
./tmp/build/ast/Release/ast_demo.exe output/ast-demo
```

Ninja/Makefiles 等单配置生成器下，示例位于 `tmp/build/ast/ast_demo`（Windows 后缀为 `.exe`）。成功时生成 `ast.txt`、`ast.dot`、`ast.svg`。SVG 可直接打开；如另有 Graphviz，可执行 `dot -Tsvg output/ast-demo/ast.dot -o output/ast-demo/graphviz.svg`。

独立 CMake 配置放在 `tests/ast/`，没有替换由集成负责人维护的根构建配置。语法回归使用已有 `tests/parser/parser_test.cpp`；没有改动语法核心代码。

## 验收记录

使用 CMake、MSVC 19.44、C++17 的 Release 构建验证：

| 检查 | 结果 |
| --- | --- |
| 手工 AST 示例，输出文本、DOT 和 SVG | 通过，文本与 `tests/expected/ast-demo.txt` 一致 |
| SLR 分析手工 Token 后导出 AST | 通过，直接使用现有 parser 的返回节点 |
| 先乘后加、减法左结合、嵌套 if-else | 通过 |
| 空程序、节点重复引用、导出不修改 AST | 通过 |
| DOT/SVG 特殊字符转义 | 通过 |
| 空指针、环、不可写路径和失败输出流 | 按预期报错 |
| 现有语法模块回归 | 通过 |

完整词法、AST、三地址代码集成仍由统一入口联调。本轮不声称完成整个编译器。SVG 采用简单的自上而下布局，大树可能需要浏览器缩放。

本轮生成的展示结果：[示例树图 SVG](../evidence/ast-demo.svg)，对应源程序为 `examples/ast-demo.mc`，文本预期为 `tests/expected/ast-demo.txt`。SVG 已渲染检查，节点、连线和先乘后加的层级清晰。
