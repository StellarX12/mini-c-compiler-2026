# AST 最终测试记录

负责人：于恩熙。验证日期：2026 年 12 月 18 日。对应 Issue #28。

## 环境与范围

基于 main 提交 d61c6dc，使用 MSVC 19.44、C++17、CMake 的 Release 构建。测试通过正式词法、语法接口读取真实源程序，覆盖全部 11 类 AST 节点；不是手工 Token 或手工 AST 的替代演示。

没有更改公共 AST 字段、函数签名或语法归约逻辑。当前文本、DOT 和 SVG 导出在这些场景下未发现需修复的问题。

## 运行与结果

```powershell
cmake -S . -B tmp/build
cmake --build tmp/build --config Release
ctest --test-dir tmp/build -C Release --output-on-failure
python tests/ast/check_exports.py
```

- CTest：4/4 通过，包括原有语法、IR、AST 测试和新增真实源程序测试。
- 新增用例：13 个正常/综合程序、8 个错误程序，预期树人工编写，测试逐项比较。
- 补充脚本（Python 3，仅测试使用）：6 个当前后端支持的程序通过统一入口，8 个错误程序返回非零且不生成输出目录。
- 13 份 SVG 均可解析为 XML，节点框处于画布内，没有相互重叠；综合程序树图另经渲染目视检查。

## 接口核对

| 对接项 | 代码与运行核对结果 |
| --- | --- |
| 语法 → AST | 正式 parse 返回 Program 根节点，text、children 及节点类型与公共定义一致 |
| AST → 可视化 | 同一棵树生成文本、DOT、SVG，节点与连线数量一致，层级与预期相符 |
| AST → 三地址代码 | generateIr 接收相同 Ast；当前支持场景成功生成，返回后 AST 不变 |

上述是代码层面的验证，不替代相关成员的人工评审确认。请语法和三地址代码负责人在本次 PR 中检查接口。

## 待后端完善的场景

当前三地址代码只支持初版范围。含 Read、If、While、Block 的 7 个用例返回 Unsupported statement；这些用例的 AST 和可视化验证通过，完整后端执行路径尚待王佳仪的后续版本补齐，再进行最终回归。此处没有把后端未支持记为完整编译器验收通过，也未越过分工修改后端。

## 展示材料与预期

- [综合程序树图](../evidence/ast-final-comprehensive.svg)
- [最近 if 匹配 else 树图](../evidence/ast-final-nearest-else.svg)
- [用例说明与预期结果](../../tests/expected/AST测试用例说明.md)

## 用例明细

由 ast_source_test 自动生成。合法用例逐项比较预期文本树，导出 DOT/SVG；错误用例检查预期失败阶段。三地址代码列单独记录当前后端的支持情况。

| 用例 | AST/错误处理 | 三地址代码 |
| --- | --- | --- |
| basic | 通过 | 已生成 |
| left-subtract | 通过 | 已生成 |
| left-divide | 通过 | 已生成 |
| parentheses | 通过 | 已生成 |
| block-read | 通过 | 待后端完善：Unsupported statement |
| if | 通过 | 待后端完善：Unsupported statement |
| if-else | 通过 | 待后端完善：Unsupported statement |
| nearest-else | 通过 | 待后端完善：Unsupported statement |
| while | 通过 | 待后端完善：Unsupported statement |
| empty | 通过 | 已生成 |
| empty-block | 通过 | 待后端完善：Unsupported statement |
| relations | 通过 | 已生成 |
| comprehensive | 通过 | 待后端完善：Unsupported statement |
| illegal-char | 通过（lexer，2:5） | 未执行 |
| missing-semicolon | 通过（parser，2:1） | 未执行 |
| missing-brace | 通过（parser，3:1） | 未执行 |
| missing-parenthesis | 通过（parser，1:8） | 未执行 |
| incomplete-expression | 通过（parser，2:9） | 未执行 |
| chained-comparison | 通过（parser，2:13） | 未执行 |
| unexpected-else | 通过（parser，1:1） | 未执行 |
| missing-body | 通过（parser，3:1） | 未执行 |

合法用例：13；错误用例：8；节点类型：11/11。

后端已生成：6；待完善：7。AST 检查通过不等于完整编译器全部功能验收通过。

## GenAI 使用记录

使用 Codex 辅助整理用例、编写测试、执行验证和起草记录，后续汇总到程序设计文档的 GenAI 使用说明。
