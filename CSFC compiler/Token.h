#pragma once

#include <string>
#include <cstddef>

// ============================================================
// CSFC TokenType
// 对齐：手册 1.6 关键字表、附录 D 关键字总表、第 5 节类型、第 7 节运算符
// ============================================================
enum class TokenType {
	// ---------- 特殊 ----------
	EOF_TOKEN,
	NEWLINE,
	WHITESPACE,
	AT,             // '@' 语句结束符
	COMMENT,        // '$...$'
	IDENTIFIER,
	UNKNOWN,
	
	// ---------- 关键字：声明与函数 ----------
	KEYWORD_VAL,                 // VAL
	KEYWORD_CONST,               // CONST
	KEYWORD_FUNCTION,            // FUNCTION
	KEYWORD_FUNCTION_ALIAS,      // FUNCTION_
	KEYWORD_BEGIN_FUNCTION,      // BEGIN_FUNCTION
	KEYWORD_END_FUNCTION,        // END_FUNCTION
	KEYWORD_RETURN,              // RETURN
	KEYWORD_CALL,                // CALL
	KEYWORD_ARG,                 // ARG
	KEYWORD_NO_ARGS,             // NO_ARGS
	KEYWORD_NO_RETURN_TYPE,      // NO_RETURN_TYPE
	KEYWORD_AUTO,                // Auto
	KEYWORD_MAIN,                // MAIN
	KEYWORD_OPERATOR,            // OPERATOR
	
	// ---------- 关键字：类型与数组 ----------
	KEYWORD_ARRAY,               // ARRAY
	KEYWORD_STRUCT,              // STRUCT
	KEYWORD_BEGIN_STRUCT,        // BEGIN_STRUCT
	KEYWORD_END_STRUCT,          // END_STRUCT
	
	// ---------- 关键字：字面量 ----------
	KEYWORD_TRUE,                // TRUE
	KEYWORD_FALSE,               // FALSE
	KEYWORD_NULL,                // NULL
	
	// ---------- 关键字：条件 ----------
	KEYWORD_IF,                  // IF
	KEYWORD_ELSE,                // ELSE
	KEYWORD_ELIF,                // ELIF
	KEYWORD_BEGIN_IF,            // BEGIN_IF
	KEYWORD_BEGIN_ELSE,          // BEGIN_ELSE
	KEYWORD_BEGIN_ELIF,          // BEGIN_ELIF
	KEYWORD_END_ELSE,            // END_ELSE
	KEYWORD_END_IF,              // END_IF
	
	// ---------- 关键字：循环 ----------
	KEYWORD_WHILE,               // WHILE
	KEYWORD_BEGIN_WHILE,         // BEGIN_WHILE
	KEYWORD_END_WHILE,           // END_WHILE
	KEYWORD_FOR,                 // FOR
	KEYWORD_BEGIN_FOR,           // BEGIN_FOR
	KEYWORD_END_FOR,             // END_FOR
	KEYWORD_BREAK,               // BREAK
	KEYWORD_CONTINUE,            // CONTINUE
	
	// ---------- 关键字：模块 ----------
	KEYWORD_IMPORT,              // IMPORT
	
	// ---------- 关键字：异常 ----------
	KEYWORD_TRY,                 // TRY
	KEYWORD_BEGIN_TRY,           // BEGIN_TRY
	KEYWORD_CATCH,               // CATCH
	KEYWORD_BEGIN_CATCH,         // BEGIN_CATCH
	KEYWORD_END_CATCH,           // END_CATCH
	KEYWORD_FINALLY,             // FINALLY
	KEYWORD_BEGIN_FINALLY,       // BEGIN_FINALLY
	KEYWORD_END_FINALLY,         // END_FINALLY
	KEYWORD_END_TRY,             // END_TRY
	KEYWORD_THROW,               // THROW
	KEYWORD__TRY_,               // _TRY_
	KEYWORD__CATCH_,             // _CATCH_
	KEYWORD_BEGIN__TRY_,         // BEGIN__TRY_
	KEYWORD_END__TRY_,           // END__TRY_
	KEYWORD_BEGIN__CATCH_,       // BEGIN__CATCH_
	KEYWORD_END__CATCH_,         // END__CATCH_
	
	// ---------- 关键字：指针与内存 ----------
	KEYWORD_ADDR,                // ADDR
	KEYWORD_PTR_TO,              // PTR_TO
	KEYWORD_ALLOC,               // ALLOC
	KEYWORD_FREE,                // FREE
	KEYWORD_REALLOC,             // REALLOC
	
	// ---------- 字面量 ----------
	LITERAL_INTEGER,             // 123
	LITERAL_HEX,                 // 0xFF
	LITERAL_BINARY,              // 0b1010
	LITERAL_DECIMAL,             // 3.14
	LITERAL_STRING,              // "hello"
	LITERAL_CHARACTER,           // "a"（与字符串共用双引号，由上下文决定）
	LITERAL_TRUE,                // 兼容保留，Lexer 不再产出
	LITERAL_FALSE,               // 兼容保留，Lexer 不再产出
	LITERAL_NULL,                // 兼容保留，Lexer 不再产出
	
	// ---------- 运算符 ----------
	OP_PLUS,        // +
	OP_MINUS,       // -
	OP_STAR,        // *
	OP_SLASH,       // /
	OP_PERCENT,     // %
	OP_CARET,       // ^
	OP_BANG,        // !
	OP_AND_AND,     // &&
	OP_OR_OR,       // ||
	OP_AMP,         // &
	OP_PIPE,        // |
	OP_TILDE,       // ~
	OP_SHL,         // <<
	OP_SHR,         // >>
	OP_USHR,        // >>>
	OP_EQ,          // ==
	OP_NE,          // !=
	OP_LT,          // <
	OP_LE,          // <=
	OP_GT,          // >
	OP_GE,          // >=
	OP_ASSIGN,      // =
	OP_QUESTION,    // ?
	
	// ---------- 标点 / 分隔符 ----------
	OP_DOT,         // .
	OP_COMMA,       // ,
	OP_COLON,       // :
	OP_SEMICOLON,   // ;
	LPAREN,         // (
	RPAREN,         // )
	LBRACKET,       // [
	RBRACKET,       // ]
	LBRACE,         // {
	RBRACE,         // }
	ANGLE_L,        // <  （类型参数 Int<Max,Min> 用，Lexer 不产出，Parser 语义层转换）
	ANGLE_R         // >  （同上）
};

// ============================================================
// Token
// 字段顺序固定：type, lexeme, line, column
// 与 Lexer 的 make_token / next() 初始化列表保持一致
// ============================================================
struct Token {
	TokenType type;
	std::string lexeme;
	size_t line;
	size_t column;
};
#include <string>
#include <unordered_map>

// ============================================================
// CSFC 关键字映射表
// 对齐：手册 1.6 关键字表、附录 D 关键字总表
// 注意：Lexer 必须先收集完整标识符再查此表（最长匹配），
//       否则 FUNCTION_ 会被切成 FUNCTION + '_'，
//       BEGIN__TRY_ 会被 BEGIN_TRY 前缀干扰。
// ============================================================
inline const std::unordered_map<std::string, TokenType>& keywords()
{
	static const std::unordered_map<std::string, TokenType> kw = {
	// ---------- 声明与函数 ----------
{"VAL",            TokenType::KEYWORD_VAL},
	{"CONST",          TokenType::KEYWORD_CONST},
	{"FUNCTION",       TokenType::KEYWORD_FUNCTION},
	{"FUNCTION_",      TokenType::KEYWORD_FUNCTION_ALIAS},
	{"BEGIN_FUNCTION", TokenType::KEYWORD_BEGIN_FUNCTION},
	{"END_FUNCTION",   TokenType::KEYWORD_END_FUNCTION},
	{"RETURN",         TokenType::KEYWORD_RETURN},
	{"CALL",           TokenType::KEYWORD_CALL},
	{"ARG",            TokenType::KEYWORD_ARG},
	{"NO_ARGS",        TokenType::KEYWORD_NO_ARGS},
	{"NO_RETURN_TYPE", TokenType::KEYWORD_NO_RETURN_TYPE},
	{"Auto",           TokenType::KEYWORD_AUTO},
	{"MAIN",           TokenType::KEYWORD_MAIN},
	{"OPERATOR",       TokenType::KEYWORD_OPERATOR},
	
	// ---------- 类型与数组 ----------
	{"ARRAY",          TokenType::KEYWORD_ARRAY},
	{"STRUCT",         TokenType::KEYWORD_STRUCT},
	{"BEGIN_STRUCT",   TokenType::KEYWORD_BEGIN_STRUCT},
	{"END_STRUCT",     TokenType::KEYWORD_END_STRUCT},
	
	// ---------- 字面量关键字 ----------
	{"TRUE",           TokenType::KEYWORD_TRUE},
	{"FALSE",          TokenType::KEYWORD_FALSE},
	{"NULL",           TokenType::KEYWORD_NULL},
	
	// ---------- 条件 ----------
	{"IF",             TokenType::KEYWORD_IF},
	{"ELSE",           TokenType::KEYWORD_ELSE},
	{"ELIF",           TokenType::KEYWORD_ELIF},
	{"BEGIN_IF",       TokenType::KEYWORD_BEGIN_IF},
	{"BEGIN_ELSE",     TokenType::KEYWORD_BEGIN_ELSE},
	{"BEGIN_ELIF",     TokenType::KEYWORD_BEGIN_ELIF},
	{"END_ELSE",       TokenType::KEYWORD_END_ELSE},
	{"END_IF",         TokenType::KEYWORD_END_IF},
	
	// ---------- 循环 ----------
	{"WHILE",          TokenType::KEYWORD_WHILE},
	{"BEGIN_WHILE",    TokenType::KEYWORD_BEGIN_WHILE},
	{"END_WHILE",      TokenType::KEYWORD_END_WHILE},
	{"FOR",            TokenType::KEYWORD_FOR},
	{"BEGIN_FOR",      TokenType::KEYWORD_BEGIN_FOR},
	{"END_FOR",        TokenType::KEYWORD_END_FOR},
	{"BREAK",          TokenType::KEYWORD_BREAK},
	{"CONTINUE",       TokenType::KEYWORD_CONTINUE},
	
	// ---------- 模块 ----------
	{"IMPORT",         TokenType::KEYWORD_IMPORT},
	
	// ---------- 异常 ----------
	{"TRY",            TokenType::KEYWORD_TRY},
	{"BEGIN_TRY",      TokenType::KEYWORD_BEGIN_TRY},
	{"CATCH",          TokenType::KEYWORD_CATCH},
	{"BEGIN_CATCH",    TokenType::KEYWORD_BEGIN_CATCH},
	{"END_CATCH",      TokenType::KEYWORD_END_CATCH},
	{"FINALLY",        TokenType::KEYWORD_FINALLY},
	{"BEGIN_FINALLY",  TokenType::KEYWORD_BEGIN_FINALLY},
	{"END_FINALLY",    TokenType::KEYWORD_END_FINALLY},
	{"END_TRY",        TokenType::KEYWORD_END_TRY},
	{"THROW",          TokenType::KEYWORD_THROW},
	{"_TRY_",          TokenType::KEYWORD__TRY_},
	{"_CATCH_",        TokenType::KEYWORD__CATCH_},
	{"BEGIN__TRY_",    TokenType::KEYWORD_BEGIN__TRY_},
	{"END__TRY_",      TokenType::KEYWORD_END__TRY_},
	{"BEGIN__CATCH_",  TokenType::KEYWORD_BEGIN__CATCH_},
	{"END__CATCH_",    TokenType::KEYWORD_END__CATCH_},
	
	// ---------- 指针与内存 ----------
	{"ADDR",           TokenType::KEYWORD_ADDR},
	{"PTR_TO",         TokenType::KEYWORD_PTR_TO},
	{"ALLOC",          TokenType::KEYWORD_ALLOC},
	{"FREE",           TokenType::KEYWORD_FREE},
	{"REALLOC",        TokenType::KEYWORD_REALLOC},
};
	return kw;
}
inline const char* TokenTypeName(TokenType t)
{
#define T(name) case TokenType::name: return #name;
	switch (t) {
		// 特殊
		T(EOF_TOKEN) T(NEWLINE) T(WHITESPACE) T(AT) T(COMMENT) T(IDENTIFIER) T(UNKNOWN)
		
		// 声明与函数
		T(KEYWORD_VAL) T(KEYWORD_CONST) T(KEYWORD_FUNCTION) T(KEYWORD_FUNCTION_ALIAS)
		T(KEYWORD_BEGIN_FUNCTION) T(KEYWORD_END_FUNCTION)
		T(KEYWORD_RETURN) T(KEYWORD_CALL) T(KEYWORD_ARG) T(KEYWORD_NO_ARGS)
		T(KEYWORD_NO_RETURN_TYPE) T(KEYWORD_AUTO) T(KEYWORD_MAIN) T(KEYWORD_OPERATOR)
		
		// 类型与数组
		T(KEYWORD_ARRAY) T(KEYWORD_STRUCT) T(KEYWORD_BEGIN_STRUCT) T(KEYWORD_END_STRUCT)
		
		// 字面量关键字
		T(KEYWORD_TRUE) T(KEYWORD_FALSE) T(KEYWORD_NULL)
		
		// 条件
		T(KEYWORD_IF) T(KEYWORD_ELSE) T(KEYWORD_ELIF)
		T(KEYWORD_BEGIN_IF) T(KEYWORD_BEGIN_ELSE) T(KEYWORD_BEGIN_ELIF)
		T(KEYWORD_END_ELSE) T(KEYWORD_END_IF)
		
		// 循环
		T(KEYWORD_WHILE) T(KEYWORD_BEGIN_WHILE) T(KEYWORD_END_WHILE)
		T(KEYWORD_FOR) T(KEYWORD_BEGIN_FOR) T(KEYWORD_END_FOR)
		T(KEYWORD_BREAK) T(KEYWORD_CONTINUE)
		
		// 模块
		T(KEYWORD_IMPORT)
		
		// 异常
		T(KEYWORD_TRY) T(KEYWORD_BEGIN_TRY) T(KEYWORD_CATCH) T(KEYWORD_BEGIN_CATCH)
		T(KEYWORD_END_CATCH) T(KEYWORD_FINALLY) T(KEYWORD_BEGIN_FINALLY)
		T(KEYWORD_END_FINALLY) T(KEYWORD_END_TRY) T(KEYWORD_THROW)
		T(KEYWORD__TRY_) T(KEYWORD__CATCH_) T(KEYWORD_BEGIN__TRY_) T(KEYWORD_END__TRY_)
		T(KEYWORD_BEGIN__CATCH_) T(KEYWORD_END__CATCH_)
		
		// 指针与内存
		T(KEYWORD_ADDR) T(KEYWORD_PTR_TO) T(KEYWORD_ALLOC) T(KEYWORD_FREE) T(KEYWORD_REALLOC)
		
		// 字面量
		T(LITERAL_INTEGER) T(LITERAL_HEX) T(LITERAL_BINARY) T(LITERAL_DECIMAL)
		T(LITERAL_STRING) T(LITERAL_CHARACTER)
		T(LITERAL_TRUE) T(LITERAL_FALSE) T(LITERAL_NULL)
		
		// 运算符
		T(OP_PLUS) T(OP_MINUS) T(OP_STAR) T(OP_SLASH) T(OP_PERCENT) T(OP_CARET)
		T(OP_BANG) T(OP_AND_AND) T(OP_OR_OR) T(OP_AMP) T(OP_PIPE) T(OP_TILDE)
		T(OP_SHL) T(OP_SHR) T(OP_USHR) T(OP_EQ) T(OP_NE) T(OP_LT) T(OP_LE)
		T(OP_GT) T(OP_GE) T(OP_ASSIGN) T(OP_QUESTION)
		
		// 标点 / 分隔符
		T(OP_DOT) T(OP_COMMA) T(OP_COLON) T(OP_SEMICOLON)
		T(LPAREN) T(RPAREN) T(LBRACKET) T(RBRACKET) T(LBRACE) T(RBRACE)
		T(ANGLE_L) T(ANGLE_R)
		
		default: return "?";
	}
#undef T
}
