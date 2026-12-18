# AST 最终测试用例与预期结果

负责人：于恩熙。对应 Issue #28。

源程序存放在 `tests/valid/ast-*.mc`、`tests/invalid/ast-*.mc`。合法程序的完整预期树是本目录同名 `.txt` 文件，按设计人工列出，不从被测程序生成。`ast-cases.tsv` 记录用例类别和预期失败阶段。

## 正常与综合程序

| 文件名（省略 ast- 前缀） | 预期结果 |
| --- | --- |
| basic.mc | 声明、赋值、输出按顺序构树；先乘后加 |
| left-subtract.mc | `(8 - 3) - 1`，不是 `8 - (3 - 1)` |
| left-divide.mc | `(8 / 2) / 2`，不是 `8 / (2 / 2)` |
| parentheses.mc | `(2 + 3) * 4`，括号改变树结构但不单独建节点 |
| block-read.mc | Block 内包含初始化、Read 和 Write，保留整数原词素 `007` |
| if.mc | If 只有条件和 then 两个子节点 |
| if-else.mc | If 顺序为条件、then、else；两侧代码块各自保留 |
| nearest-else.mc | else 对应内层 if，外层 if 不含 else |
| while.mc | While 包含条件与循环体；循环体保留语句顺序 |
| empty.mc | 合法空 Program |
| empty-block.mc | Program 下有一个空 Block |
| relations.mc | 六种关系运算正确建 Binary 节点；小于号在 SVG 中正确转义 |
| comprehensive.mc | 包含声明、初始化、赋值、条件分支、循环、读写和嵌套块，覆盖全部 11 类节点 |

每个合法用例均应经正式 `buildLexer/scan/buildParser/parse` 接口得到 AST，逐行对比预期树，然后生成文本、DOT 和 SVG。DOT/SVG 节点数量与 AST 一致，连线数为节点数减一，导出与后端读取不改变原树。

当前三地址代码初版的正常语句已接入检查。Read、If、While、Block 等若返回 `Unsupported statement`，应记录为后端待完善，不能据 AST 检查通过就宣称完整编译器通过。后续完整集成时，还须检查对应跳转和输入输出指令。

## 错误程序

| 文件名（省略 ast- 前缀） | 预期结果 |
| --- | --- |
| illegal-char.mc | 词法阶段报错，位置指向 `@` |
| missing-semicolon.mc | 语法阶段报错，不能接受缺分号的声明 |
| missing-brace.mc | 语法阶段报错，不能接受未闭合的代码块 |
| missing-parenthesis.mc | 语法阶段报错，不能接受未闭合的调用括号 |
| incomplete-expression.mc | 语法阶段报错，二元运算符后缺操作数 |
| chained-comparison.mc | 语法阶段报错，拒绝 `a < 2 < 3` |
| unexpected-else.mc | 语法阶段报错，else 没有对应 if |
| missing-body.mc | 语法阶段报错，while 没有循环体 |

错误需有非空诊断及行列位置。失败时测试不调用可视化和后端接口；统一入口还应保证停止后续处理并返回非零退出码。

## 运行方法

在仓库根目录使用 C++17 与 CMake：

```powershell
cmake -S . -B tmp/build
cmake --build tmp/build --config Release
ctest --test-dir tmp/build -C Release --output-on-failure
```

新增的 `ast_source_test` 会读取真实用例，保存各合法用例的 `ast.txt`、`ast.dot` 和 `ast.svg` 到 `output/ast-final-tests/<用例名>/`，并输出 `results.md`。测试结果不能由预期说明替代，实际记录另见 `docs/report/AST最终测试记录.md`。
