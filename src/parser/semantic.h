//  slr-parser-phase-6：【构造 AST 与语法报错】，语义栈在移进时保存 Token，归约时保存节点或逆序语句列表。
#pragma once
#include "parser.h"

using SemanticValue = std::variant<Token, Ast, std::vector<Ast>>;

//  slr-parser-phase-6：【构造 AST 与语法报错】，根据文法规则和原顺序的右部值生成左部语义值。
Result<SemanticValue> reduceValue(const Grammar& g, const Production& rule,
                                  std::vector<SemanticValue>& rhs);
