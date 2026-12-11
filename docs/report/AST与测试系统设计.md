# AST 与测试系统设计

负责人：于恩熙

本文为第二轮系统设计初稿。节点和接口需对接确认；以下示例表示设计预期，尚未实现或执行验证。

## 1\. AST 节点设计

AST 用树形结构表示程序，作为语法分析与三地址代码生成之间的数据接口。采用统一节点结构，保存节点类别、内容、子节点及源程序位置。

拟在 `src/ast/ast.h` 中定义：

```cpp
#pragma once
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

enum class AstKind {
    Program, Block, VarDecl, Assign,
    If, While, Read, Write,
    Binary, Identifier, Number
};

struct AstNode {
    AstKind kind;
    std::string text;
    std::vector<std::shared\_ptr<AstNode>> children;
    int line = 1;
    int column = 1;
};

using Ast = std::shared\_ptr<AstNode>;
```

|节点类型|`text` 内容|`children` 的顺序|
|-|-|-|
|Program|空字符串|按源程序顺序排列的语句，允许为空|
|Block|空字符串|按源程序顺序排列的块内语句，允许为空|
|VarDecl|变量名|无初始化时为空；有初始化时为 `\[初始表达式]`|
|Assign|变量名|`\[右侧表达式]`|
|If|空字符串|`\[条件, then语句]` 或 `\[条件, then语句, else语句]`|
|While|空字符串|`\[条件, 循环体]`|
|Read|变量名|无|
|Write|空字符串|`\[输出表达式]`|
|Binary|算术或关系运算符|`\[左表达式, 右表达式]`|
|Identifier|变量名|无|
|Number|整数字面量原文|无|

结构约定：

* 根节点为 `Program`，花括号代码块使用 `Block`。括号、分号和文法中的辅助非终结符不单独建立节点。
* 运算优先级和结合性通过树结构体现，例如 `8 - 3 - 1` 表示为 `(8 - 3) - 1`。
* `line`、`column` 从 1 开始，记录结构的起始位置；二元表达式取左表达式的起始位置。空程序的根节点位置为 `(1, 1)`。
* 使用 `std::shared\_ptr` 管理节点，不保存父节点指针，不构造环；必需子节点不为空，可选 else 通过子节点数量区分。
* 合法空程序返回包含零条语句的 `Program`，不以空指针表示成功。可视化和后端读取时不修改 AST。

## 2\. 调用接口与模块对接

拟在同一公共头文件中声明：

```cpp
Ast makeNode(
    AstKind kind,
    const std::string\& text = "",
    int line = 1,
    int column = 1
);

void printAst(const Ast\& root, std::ostream\& output);

void exportAstDot(
    const Ast\& root,
    const std::string\& outputPath
);
```

|接口|作用|
|-|-|
|`makeNode`|创建指定类型的节点，调用方按约定顺序填充 `children`|
|`printAst`|输出带层级缩进的文本树，用于调试和检查|
|`exportAstDot`|将 AST 导出为 DOT 文件，供转换为树图|

`outputPath` 是输出文件路径，由调用方传入；入口负责创建输出目录。遇到空根节点或导出失败时报告错误，拟使用 `std::runtime\_error`，具体错误传递方式与统一入口确认。

模块职责：

|成员|对接内容|
|-|-|
|StellarX12|提供公共节点定义、创建接口、使用示例和可视化功能|
|UniFM|在语法分析归约时构造节点，成功后返回 `Program` 根节点|
|giawang33|根据节点类型、内容和子节点生成三地址代码，并在运行入口接入 AST 导出|

语法分析成功后，同一棵 AST 分别交给可视化模块和三地址代码模块；语法分析失败时，由入口停止后续处理。产生式与节点构造动作的对应关系由 UniFM 维护，并与 StellarX12 确认。

## 3\. 可视化与测试方案

### 3.1 可视化

提供两种展示形式：

* **文本树**：通过层级缩进展示节点，用于开发时快速检查，可输出到终端或保存为文本。
* **节点与连线树图**：导出 DOT，再转换为 PNG 或 SVG，用于报告和答辩。图片转换工具和集成方法在实现时确定并补充说明。

两种展示读取同一棵 AST。DOT 导出时，每个节点分配独立编号，即使内容相同也不能合并；标签展示节点类别和必要内容，例如 `Assign: a`、`Binary: +`。无需制作图形界面。

默认输出目录为 `output/`，拟使用 `ast.txt`、`ast.dot`，以及 `ast.png` 或 `ast.svg`。最终路径与入口统一。

### 3.2 测试

正常程序放入 `tests/valid/`，错误程序放入 `tests/invalid/`，预期结果说明放入 `tests/expected/`。当前阶段编写测试设计，后续开发时补充实际结果。

|测试内容|检查重点|
|-|-|
|声明、初始化、赋值和读写|节点类别、内容及子节点正确|
|`2 + 3 \* 4`|乘法位于加法的子树中|
|`8 - 3 - 1`|树结构体现左结合|
|条件、循环和嵌套代码块|条件和语句体的位置正确|
|嵌套 if-else|else 与最近的未匹配 if 对应|
|空程序、空代码块|允许空的 Program 或 Block|
|非法字符、缺少分号、括号不匹配|对应模块报错，不继续生成 AST 图和三地址代码|
|不允许的连续比较|如 `a < b < c`，由语法模块报错|

前期手工构造 AST，检查文本输出、树图和后端接口。语法模块完成后，再从源程序生成 AST，对比节点类别、内容和父子关系。树图以结构正确为准，不要求节点编号或图片布局完全固定。

## 4\. 简单示例

源程序：

```c
int a;
a = 2 + 3 \* 4;
write(a);
```

预期 AST 的文本示意：

```text
Program
├── VarDecl: a
├── Assign: a
│   └── Binary: +
│       ├── Number: 2
│       └── Binary: \*
│           ├── Number: 3
│           └── Number: 4
└── Write
    └── Identifier: a
```

该示例中，赋值节点的 `text` 为 `a`，唯一子节点是加法表达式；加法的右子节点是乘法表达式。语法模块按上述顺序构造节点，三地址代码模块按节点结构读取，可视化模块据此导出文本和图片。

接口调用方式示意：

```cpp
// root 为语法模块成功返回或测试中手工构造的 Program 根节点。
printAst(root, outputStream);
exportAstDot(root, dotFilePath);
```

其中 `outputStream`、`dotFilePath` 由调用方提供。DOT 导出后还需完成图片转换，生成最终树图。

验收检查：三条语句顺序正确，赋值表达式先乘后加，输出语句引用变量 a；文本和图片与同一 AST 的结构一致，并能保存、查看。

对接确认后的公共接口汇总到 [开发约定](../开发约定.md)，详细测试结果在实现完成后补充。

