#pragma once

#include <string>
#include <vector>
#include <memory>
#include <variant>

// ============================================================
// CSFC AST
// ============================================================

// 类型表达式：Integer、String、Str<Max=...>、Integer(ARRAY)、Point(PTR) 等
struct TypeExpr {
	std::string name;                       // "Integer"、"String"、"Int"、"ARRAY"、"PTR"
	std::vector<std::string> args;          // 尖括号参数原文，如 {"Max = INT32_MAX", "Min = 0"}
	std::shared_ptr<TypeExpr> inner;        // 修饰的目标类型，如 Integer(ARRAY) 的 Integer
	std::string modifier;                   // "ARRAY" / "PTR" / "" 
};

// 表达式
struct Expr;
using ExprPtr = std::shared_ptr<Expr>;

struct Expr {
	enum class Kind {
		IntegerLiteral, HexLiteral, BinaryLiteral, DecimalLiteral,
		StringLiteral, CharacterLiteral, BoolLiteral, NullLiteral,
		Identifier,
		Binary, Unary, Call, Member, Index,
		ArrayNew, Cast
	} kind;
	
	std::string value;              // 字面量原文 / 标识符名 / 运算符
	std::vector<ExprPtr> children;  // 操作数 / 参数
	std::shared_ptr<TypeExpr> type; // Cast 的目标类型
	size_t line = 0, column = 0;
};

// 语句
struct Stmt;
using StmtPtr = std::shared_ptr<Stmt>;

struct Stmt {
	enum class Kind {
		VarDecl, ConstDecl, Assign, CallStmt, Return, Break, Continue,
		If, While, For, Import, ExprStmt,
		Try, Catch, Throw, Finally,
		StructDecl, FunctionDecl, OperatorDecl
	} kind;
	
	std::string name;               // 变量名 / 函数名 / 结构体名
	std::shared_ptr<TypeExpr> type; // 声明类型 / 返回类型
	ExprPtr init;                   // 初始化表达式 / 条件 / 返回值
	std::vector<StmtPtr> body;      // 块内语句
	std::vector<StmtPtr> elseBody;  // else 分支
	std::vector<StmtPtr> elifBody;  // elif 分支（简化：用嵌套 If 表示）
	std::vector<StmtPtr> catchBody;
	std::vector<StmtPtr> finallyBody;
	
	// 函数相关
	std::vector<std::pair<std::shared_ptr<TypeExpr>, std::string>> params;
	bool noArgs = false;
	bool variadic = false;
	bool noReturnType = false;
	bool autoReturn = false;
	
	// For 相关
	StmtPtr forInit;
	ExprPtr forCond;
	StmtPtr forUpdate;
	ExprPtr forCount;       // FOR(次数)
	bool forIsCount = false;
	
	// Import
	std::string path;
	
	// Struct
	std::vector<StmtPtr> fields;
	
	size_t line = 0, column = 0;
};

struct Program{
	std::vector<StmtPtr> decls;
};
