# mini-C 编译器（2026）

编译原理课程期末项目，实现 mini-C 语言的编译器及相关分析器生成器。

项目采用**三地址代码路线**，最终输出 Token、可视化 AST 和三地址代码

开发语言为 **C++**，语法分析采用 **SLR(1)**。

## 项目目标

* 根据词法规则生成词法分析器，输出 Token。
* 根据语法规则生成语法分析器，构造 AST 并进行可视化。
* 从 AST 生成三地址代码，并保存输出结果。
* 对错误源程序提供报错信息。

支持变量声明、赋值、条件分支、循环和输入输出语句。

```text
词法规则 / 语法规则 → 分析器生成器 → 对应的分析器
源程序 → Token → AST → 三地址代码
```

## 项目结构

```text
mini-c-compiler-2026/
├── rules/              # 词法规则与语法规则文件
├── src/                # 项目源代码
│   ├── lexer/          # 词法分析器生成器及词法分析运行逻辑
│   ├── parser/         # 语法分析器生成器及语法分析运行逻辑
│   ├── ast/            # AST 节点定义、构造与可视化
│   ├── ir/             # 从 AST 生成三地址代码
│   └── common/         # 公共数据结构、位置记录与错误信息
├── tests/              # 测试用例及预期结果
│   ├── lexer/          # 词法测试程序和只检查分词的输入
│   ├── parser/         # 语法测试
│   ├── ast/            # AST 测试
│   ├── ir/             # 三地址代码测试
│   ├── valid/          # 合法源程序与规则测试输入
│   ├── invalid/        # 错误源程序与规则测试输入
│   └── expected/       # 预期 Token、AST、三地址代码及错误信息
├── examples/           # 使用示例与答辩演示程序
├── docs/               # 项目文档与展示材料
│   ├── notes/          # 各模块的运行说明和测试记录
│   ├── report/         # 程序设计文档
│   ├── slides/         # 答辩 PPT
│   └── evidence/       # 提交记录、任务管理与代码评审佐证
├── output/             # 本地运行产物：分析表、Token、AST 图和三地址代码
├── .gitignore          # Git 忽略规则
└── README.md           # 项目介绍与目录说明
```

`output/` 中的运行产物默认不提交。测试预期放在 `tests/expected/`，答辩展示材料放在 `docs/`。

## 任务分配方式

按以下分工开展任务。每人同步维护所负责模块的测试、文档和答辩材料。

|负责人|方向|工作内容|验收重点|
|-|-|-|-|
|李欣鸿(Comeat0205)|词法生成器|词法规则读取、NFA/DFA 构造与最小化、Token 输出、词法报错|能从规则生成分析器；正确识别关键字、标识符和运算符；错误能定位|
|叶芷含(UniFM)|语法生成器|文法读取、SLR(1) 分析表生成、语法分析、语法报错，与 AST 模块对接|能从文法生成分析器；支持要求的语句；正确处理优先级、结合性和最近 if 的 else 匹配|
|于恩熙(StellarX12)|AST 与测试|AST 结构及构造、可视化、测试用例与系统回归|AST 结构符合源程序含义，图可查看；正常和错误用例有预期结果|
|王佳仪(giawang33)|三地址代码与集成|表达式及语句翻译、临时变量与标签、运行入口和输出保存|正确翻译赋值、分支、循环和读写；完整流程可运行，输出可保存|

* 使用 GitHub Issues 记录任务内容、负责人和截止时间，并更新进度。
* 开发前统一 Token、AST 和三地址代码格式；接口变更同步给相关成员。
* 在功能分支开发，通过 Pull Request 提交修改，并关联对应 Issue。

## 验收方式

查看分词结果、保存 Token 或检查非法字符的位置，见[词法模块](docs/notes/词法模块.md)。

AST 与可视化初版的构建、示例和测试说明见 [AST 模块](docs/notes/AST模块.md)。

* 各模块完成后，用示例程序检查输出，发现问题及时修复。
* 由另一名成员确认功能正常，再合并代码、关闭任务。
* 最后联调完整流程，确认声明、赋值、条件、循环和读写均可处理，Token、AST 图和三地址代码可保存，错误程序能报错。

## 构建与运行

需要 CMake 3.16 或以上版本和支持 C++17 的编译器。以下命令在仓库根目录的 PowerShell 中运行。使用 MinGW 时，可在第一次配置时加上 `-G "MinGW Makefiles"`。

```powershell
cmake -S . -B tmp/build -DCMAKE_BUILD_TYPE=Release
cmake --build tmp/build --config Release
cmake -E chdir tmp/build ctest -C Release --output-on-failure
```

用统一入口编译[综合程序](tests/valid/ast-comprehensive.mc)。它包含读入、循环、嵌套分支、赋值和输出。编译器将 `read(n)` 翻译成四元式，编译时无需输入数值。

```powershell
.\tmp\build\bin\mini-c.exe --lexer rules/lexer.rules --grammar rules/grammar.txt --source tests/valid/ast-comprehensive.mc --out output/ir-comprehensive
if ($LASTEXITCODE -eq 0) { Get-Content output/ir-comprehensive/ir.txt }
```

`--lexer`、`--grammar`、`--source` 分别指定词法规则、文法和源程序。`--out` 默认为 `output/`。带空格的路径用双引号括起来。运行 `mini-c --help` 可查看参数说明。

| 输出文件 | 内容 |
| --- | --- |
| `tokens.txt` | Token 类别、词素、行、列，最后一项为 EOF |
| `slr-table.txt`、`parse-trace.txt` | 产生式、SLR 分析表与语法分析过程 |
| `ast.txt`、`ast.dot`、`ast.svg` | 文本树、DOT 和可直接用浏览器打开的树图 |
| `ir.txt` | 每行一条四元式，综合示例可对照[预期结果](tests/expected/ir-comprehensive.txt) |

成功时打印七个文件的路径，退出码为 0。失败时退出码为 1，标准错误显示失败阶段、原因和可用的位置信息。重复使用同一目录时，分析失败会保留上次成功的文件，请以本次退出码判断编译结果。

在综合示例中，`@L1` 是循环条件入口，`@L2` 是循环出口，`@L3` 是 `else` 入口，`@L4` 是分支汇合点。指令格式及生成规则见[三地址代码与集成系统设计](docs/report/三地址代码与集成系统设计.md)。

## 关键日期

* 2026 年 12 月 23 日前：提交最终文档。
* 2026 年 12 月 25 日：项目答辩。

