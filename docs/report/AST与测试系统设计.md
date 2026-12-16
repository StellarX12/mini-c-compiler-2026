# AST 与测试系统设计

负责人：于恩熙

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
    std::vector<std::shared_ptr<AstNode>> children;
    int line = 1;
    int column = 1;
};

using Ast = std::shared_ptr<AstNode>;
```

|节点类型|`text` 内容|`children` 的顺序|
|-|-|-|
|Program|空字符串|按源程序顺序排列的语句，允许为空|
|Block|空字符串|按源程序顺序排列的块内语句，允许为空|
|VarDecl|变量名|无初始化时为空；有初始化时为 `[初始表达式]`|
|Assign|变量名|`[右侧表达式]`|
|If|空字符串|`[条件, then语句]` 或 `[条件, then语句, else语句]`|
|While|空字符串|`[条件, 循环体]`|
|Read|变量名|无|
|Write|空字符串|`[输出表达式]`|
|Binary|算术或关系运算符|`[左表达式, 右表达式]`|
|Identifier|变量名|无|
|Number|整数字面量原文|无|

结构约定：

* 根节点为 `Program`，花括号代码块使用 `Block`。括号、分号和文法中的辅助非终结符不单独建立节点。
* 运算优先级和结合性通过树结构体现，例如 `8 - 3 - 1` 表示为 `(8 - 3) - 1`。
* `line`、`column` 从 1 开始，记录结构的起始位置；二元表达式取左表达式的起始位置。空程序的根节点位置为 `(1, 1)`。
* 使用 `std::shared_ptr` 管理节点，不保存父节点指针，不构造环；必需子节点不为空，可选 else 通过子节点数量区分。
* 合法空程序返回包含零条语句的 `Program`，不以空指针表示成功。可视化和后端读取时不修改 AST。

## 2\. 调用接口与模块对接

拟在同一公共头文件中声明：

```cpp
Ast makeNode(
    AstKind kind,
    const std::string& text = "",
    int line = 1,
    int column = 1
);

void printAst(const Ast& root, std::ostream& output);

void exportAstDot(
    const Ast& root,
    const std::string& outputPath
);
```

|接口|作用|
|-|-|
|`makeNode`|创建指定类型的节点，调用方按约定顺序填充 `children`|
|`printAst`|输出带层级缩进的文本树，用于调试和检查|
|`exportAstDot`|将 AST 导出为 DOT 文件，供转换为树图|

`outputPath` 是输出文件路径，由调用方传入；入口负责创建输出目录。遇到空根节点或导出失败时报告错误，拟使用 `std::runtime_error`，具体错误传递方式与统一入口确认。

模块职责：

|成员|对接内容|
|-|-|
|于恩熙|提供公共节点定义、创建接口、使用示例和可视化功能|
|叶芷含|在语法分析归约时构造节点，成功后返回 `Program` 根节点|
|王佳仪|根据节点类型、内容和子节点生成三地址代码，并在运行入口接入 AST 导出|

语法分析成功后，同一棵 AST 分别交给可视化模块和三地址代码模块；语法分析失败时，由入口停止后续处理。

## 3\. 可视化与测试方案

### 3.1 可视化

提供两种展示形式：

* **文本树**：通过层级缩进展示节点，用于开发时快速检查，可输出到终端或保存为文本。
* **节点与连线树图**：导出 DOT，再转换为 PNG 或 SVG，用于报告和答辩。初版已提供 exportAstSvg 直接导出 SVG，也可使用 Graphviz 转换 DOT。

两种展示读取同一棵 AST。DOT 导出时，每个节点分配独立编号，即使内容相同也不能合并；标签展示节点类别和必要内容，例如 `Assign: a`、`Binary: +`。无需制作图形界面。

默认输出目录为 `output/`，拟使用 `ast.txt`、`ast.dot`，以及 `ast.png` 或 `ast.svg`。最终路径与入口统一。

### 3.2 测试

通过正常和错误示例，检查“规则生成分析器 → 源程序 → Token → AST → 三地址代码”的完整流程。每个用例记录输入、预期结果、实际结果和是否通过，实际结果在实现完成后补充。

正常程序放入 `tests/valid/`，错误程序放入 `tests/invalid/`，预期结果说明放入 `tests/expected/`。

| 测试内容 | 检查重点 |
| --- | --- |
| 规则读取与分析器生成 | 能从规则生成分析器，修改规则后重新生成的结果相应变化 |
| 关键字、标识符、整数及运算符 | Token 类别、词素、位置和结束标记正确 |
| 声明、赋值、条件、循环及读写 | 能正确分析程序，AST 和三地址代码符合源程序含义 |
| 表达式与嵌套结构 | 优先级、左结合和最近 if 匹配 else 的处理正确 |
| 空程序与空代码块 | 能正常处理，输出结构合理 |
| 非法字符、缺分号、括号不匹配及连续比较 | 对应模块报错，停止后续处理，不把历史输出当作本次结果 |
| 综合程序及结果展示 | 全流程可运行，Token、文本树、AST 图和三地址代码能够查看、保存，内容相互一致 |

开发过程中逐步验证已完成的功能，各模块具备条件后进行联调。每次修改或修复后，重新运行已有用例，确认其他功能仍然正常。树图以节点内容和父子关系正确为准，不要求编号和布局完全固定。

于恩熙负责整理用例、组织测试和汇总结果；各模块负责人负责本模块的验证和问题修复。

## 4\. 简单示例

源程序：

```c
int a;
a = 2 + 3 * 4;
write(a);
```

预期 AST 的文本示意：

```text
Program
├── VarDecl: a
├── Assign: a
│   └── Binary: +
│       ├── Number: 2
│       └── Binary: *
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


## 初版实现补充

已保留与语法模块兼容的 makeNode，并实现 printAst、exportAstDot 和新增的 exportAstSvg。直接 SVG 导出无需外部绘图工具。构建、调用和验收记录见 [AST 模块说明](../notes/AST模块.md)。
