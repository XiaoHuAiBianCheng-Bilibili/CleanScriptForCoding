#pragma once

#include "Token.h"
#include <string>
#include <vector>
#include <cctype>
#include <cstddef>
#include <iostream>
// ============================================================
// CSFC Lexer
// 对齐：手册第 1 节词法约定
// ============================================================
class Lexer
{
private:
	std::string src;
	size_t pos = 0;
	size_t line = 1;
	size_t column = 1;
	
	std::vector<std::string> errors;
	std::vector<std::string> warnings;
	std::vector<std::string> notes;
	
	// ---------- 基础读取 ----------
	bool atEnd() const { return pos >= src.size(); }
	
	char peek(size_t offset = 0) const
	{
		size_t p = pos + offset;
		return p < src.size() ? src[p] : '\0';
	}
	
	char advance()
	{
		if (atEnd()) return '\0';
		char c = src[pos++];
		if (c == '\n') { line++; column = 1; }
		else { column++; }
		return c;
	}
	
	Token make_token(TokenType type, std::string lexeme = "")
	{
		return { type, std::move(lexeme), line, column };
	}
	
	// 带起始位置的 token（用于多字符 token，行列取起始处）
	Token make_token_at(TokenType type, std::string lexeme, size_t l, size_t c)
	{
		return { type, std::move(lexeme), l, c };
	}
	
	// ---------- 错误收集 ----------
	void error(const std::string& msg, size_t l, size_t c)
	{
		errors.push_back("(Line " + std::to_string(l) + ", Col " + std::to_string(c) + ") " + msg);
	}
	
	// ---------- 空白 ----------
	void skipSpace()
	{
		while (!atEnd())
		{
			char c = peek();
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
				advance();
			else
				break;
		}
	}
	
	// ---------- 注释 $...$ ----------
	void skipComment()
	{
		size_t startLine = line, startCol = column;
		advance(); // 跳过开头的 '$'
		while (!atEnd() && peek() != '$')
			advance();
		if (atEnd()) {
			error("unterminated comment: missing closing $", startLine, startCol);
			return;
		}
		advance(); // 跳过结尾的 '$'
	}
	
	// ---------- 标识符 / 关键字 ----------
	Token lexIdentifierOrKeyword()
	{
		size_t startLine = line, startCol = column;
		std::string id;
		while (!atEnd() && (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_'))
			id += advance();
		
		auto it = keywords().find(id);
		if (it != keywords().end())
			return make_token_at(it->second, id, startLine, startCol);
		return make_token_at(TokenType::IDENTIFIER, id, startLine, startCol);
	}
	
	// ---------- 数字 ----------
	Token lexNumber()
	{
		size_t startLine = line, startCol = column;
		std::string num;
		
		// 十六进制
		if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
			num += advance(); // 0
			num += advance(); // x
			while (!atEnd() && std::isxdigit(static_cast<unsigned char>(peek())))
				num += advance();
			if (num.size() == 2) {
				error("illegal hex literal: missing digits after 0x", startLine, startCol);
				return make_token_at(TokenType::UNKNOWN, num, startLine, startCol);
			}
			return make_token_at(TokenType::LITERAL_HEX, num, startLine, startCol);
		}
		
		// 二进制
		if (peek() == '0' && (peek(1) == 'b' || peek(1) == 'B')) {
			num += advance(); // 0
			num += advance(); // b
			while (!atEnd() && (peek() == '0' || peek() == '1'))
				num += advance();
			if (num.size() == 2) {
				error("illegal binary literal: missing digits after 0b", startLine, startCol);
				return make_token_at(TokenType::UNKNOWN, num, startLine, startCol);
			}
			return make_token_at(TokenType::LITERAL_BINARY, num, startLine, startCol);
		}
		
		// 十进制整数部分
		while (!atEnd() && std::isdigit(static_cast<unsigned char>(peek())))
			num += advance();
		
		bool isDecimal = false;
		
		// 小数点
		if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
			isDecimal = true;
			num += advance(); // .
			while (!atEnd() && std::isdigit(static_cast<unsigned char>(peek())))
				num += advance();
		}
		
		// 指数
		if (peek() == 'e' || peek() == 'E') {
			char next = peek(1);
			if (std::isdigit(static_cast<unsigned char>(next)) ||
				((next == '+' || next == '-') && std::isdigit(static_cast<unsigned char>(peek(2))))) {
				isDecimal = true;
				num += advance(); // e/E
				if (peek() == '+' || peek() == '-') num += advance();
				while (!atEnd() && std::isdigit(static_cast<unsigned char>(peek())))
					num += advance();
			}
		}
		
		// 非法：1_000、0o77、.5（.5 在 lexSymbol 里会单独处理）
		if (peek() == '_') {
			error("illegal numeric literal: '_' separator is not supported", startLine, startCol);
			while (!atEnd() && (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_'))
				num += advance();
			return make_token_at(TokenType::UNKNOWN, num, startLine, startCol);
		}
		
		return make_token_at(isDecimal ? TokenType::LITERAL_DECIMAL : TokenType::LITERAL_INTEGER,
							 num, startLine, startCol);
	}
	
	// ---------- 字符串 / 字符 ----------
	Token lexString()
	{
		size_t startLine = line, startCol = column;
		std::string value;
		value += advance(); // 开头的 "
		
		while (!atEnd() && peek() != '"') {
			if (peek() == '\\') {
				advance(); // 反斜杠
				if (atEnd()) break;
				char esc = peek();
				// 支持的转义：\" \\ \n \t \r \0 \a \b \f \v \xHH \ooo
				if (esc == '"')  { advance(); value += '"'; }
				else if (esc == '\\') { advance(); value += '\\'; }
				else if (esc == 'n')  { advance(); value += '\n'; }
				else if (esc == 't')  { advance(); value += '\t'; }
				else if (esc == 'r')  { advance(); value += '\r'; }
				else if (esc == '0')  { advance(); value += '\0'; }
				else if (esc == 'a')  { advance(); value += '\a'; }
				else if (esc == 'b')  { advance(); value += '\b'; }
				else if (esc == 'f')  { advance(); value += '\f'; }
				else if (esc == 'v')  { advance(); value += '\v'; }
				else if (esc == 'x') {
					value += advance();
					int cnt = 0;
					while (!atEnd() && std::isxdigit(static_cast<unsigned char>(peek())) && cnt < 2) {
						value += advance();
						cnt++;
					}
					if (cnt == 0)
						error("illegal escape: \\x must be followed by hex digits", startLine, startCol);
				} else if (esc >= '0' && esc <= '7') {
					int cnt = 0;
					while (!atEnd() && peek() >= '0' && peek() <= '7' && cnt < 3) {
						value += advance();
						cnt++;
					}
				} else {
					error(std::string("illegal escape sequence: \\") + esc, startLine, startCol);
					value += advance();
				}
			} else {
				if (peek() == '\n') {
					error("unterminated string: newline before closing \"", startLine, startCol);
					return make_token_at(TokenType::UNKNOWN, value, startLine, startCol);
				}
				value += advance();
			}
		}
		
		if (atEnd()) {
			error("unterminated string: missing closing \"", startLine, startCol);
			return make_token_at(TokenType::UNKNOWN, value, startLine, startCol);
		}
		
		value += advance(); // 结尾的 "
		
		// 长度为 1 的字符串（含引号共 3 字符，如 "a"）按字符处理；
		// 由上下文决定，这里先统一返回 LITERAL_STRING，Parser 按类型上下文转换。
		return make_token_at(TokenType::LITERAL_STRING, value, startLine, startCol);
	}
	
	// ---------- 运算符 / 标点 ----------
	Token lexSymbol()
	{
		size_t startLine = line, startCol = column;
		char c = peek();
		
		switch (c) {
			// 双字符 / 三字符
		case '&':
			if (peek(1) == '&') { advance(); advance(); return make_token_at(TokenType::OP_AND_AND, "&&", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_AMP, "&", startLine, startCol);
		case '|':
			if (peek(1) == '|') { advance(); advance(); return make_token_at(TokenType::OP_OR_OR, "||", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_PIPE, "|", startLine, startCol);
		case '>':
			if (peek(1) == '>' && peek(2) == '>') { advance(); advance(); advance(); return make_token_at(TokenType::OP_USHR, ">>>", startLine, startCol); }
			if (peek(1) == '>') { advance(); advance(); return make_token_at(TokenType::OP_SHR, ">>", startLine, startCol); }
			if (peek(1) == '=') { advance(); advance(); return make_token_at(TokenType::OP_GE, ">=", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_GT, ">", startLine, startCol);
		case '<':
			if (peek(1) == '<') { advance(); advance(); return make_token_at(TokenType::OP_SHL, "<<", startLine, startCol); }
			if (peek(1) == '=') { advance(); advance(); return make_token_at(TokenType::OP_LE, "<=", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_LT, "<", startLine, startCol);
		case '=':
			if (peek(1) == '=') { advance(); advance(); return make_token_at(TokenType::OP_EQ, "==", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_ASSIGN, "=", startLine, startCol);
		case '!':
			if (peek(1) == '=') { advance(); advance(); return make_token_at(TokenType::OP_NE, "!=", startLine, startCol); }
			advance(); return make_token_at(TokenType::OP_BANG, "!", startLine, startCol);
			
			// 单字符
			case '+': advance(); return make_token_at(TokenType::OP_PLUS, "+", startLine, startCol);
			case '-': advance(); return make_token_at(TokenType::OP_MINUS, "-", startLine, startCol);
			case '*': advance(); return make_token_at(TokenType::OP_STAR, "*", startLine, startCol);
			case '/': advance(); return make_token_at(TokenType::OP_SLASH, "/", startLine, startCol);
			case '%': advance(); return make_token_at(TokenType::OP_PERCENT, "%", startLine, startCol);
			case '^': advance(); return make_token_at(TokenType::OP_CARET, "^", startLine, startCol);
			case '~': advance(); return make_token_at(TokenType::OP_TILDE, "~", startLine, startCol);
			case '?': advance(); return make_token_at(TokenType::OP_QUESTION, "?", startLine, startCol);
			case '.': advance(); return make_token_at(TokenType::OP_DOT, ".", startLine, startCol);
			case ',': advance(); return make_token_at(TokenType::OP_COMMA, ",", startLine, startCol);
			case ':': advance(); return make_token_at(TokenType::OP_COLON, ":", startLine, startCol);
			case ';': advance(); return make_token_at(TokenType::OP_SEMICOLON, ";", startLine, startCol);
			case '(': advance(); return make_token_at(TokenType::LPAREN, "(", startLine, startCol);
			case ')': advance(); return make_token_at(TokenType::RPAREN, ")", startLine, startCol);
			case '[': advance(); return make_token_at(TokenType::LBRACKET, "[", startLine, startCol);
			case ']': advance(); return make_token_at(TokenType::RBRACKET, "]", startLine, startCol);
			case '{': advance(); return make_token_at(TokenType::LBRACE, "{", startLine, startCol);
			case '}': advance(); return make_token_at(TokenType::RBRACE, "}", startLine, startCol);
			case '@': advance(); return make_token_at(TokenType::AT, "@", startLine, startCol);
			
		default:
			advance();
			error(std::string("illegal character: '") + c + "'", startLine, startCol);
			return make_token_at(TokenType::UNKNOWN, std::string(1, c), startLine, startCol);
		}
	}
	
public:
	explicit Lexer(const std::string& source) : src(source) {}
	
	// ---------- 取下一个 token ----------
	Token next()
	{
		skipSpace();
		
		if (atEnd())
			return make_token(TokenType::EOF_TOKEN, "");
		
		// 注释
		if (peek() == '$') {
			skipComment();
			return next(); // 注释不产出 token，继续取下一个
		}
		
		// 标识符 / 关键字
		if (std::isalpha(static_cast<unsigned char>(peek())) || peek() == '_')
			return lexIdentifierOrKeyword();
		
		// 数字
		if (std::isdigit(static_cast<unsigned char>(peek())))
			return lexNumber();
		
		// 字符串 / 字符
		if (peek() == '"')
			return lexString();
		
		// 运算符 / 标点
		return lexSymbol();
	}
	
	// ---------- 收集全部 token ----------
	std::vector<Token> tokenize()
	{
#ifdef DEBUG_CSFC_IN_LEXER
		std::cout << "[DEBUG TOKENSIZE IN LEXER]:Into 'tokenize'";
#endif
		std::vector<Token> out;
		while (true) {
			Token t = next();
			out.push_back(t);
			if (t.type == TokenType::EOF_TOKEN) break;
		}
#ifdef DEBUG_CSFC_IN_LEXER
		for (Token& t : out) {
			std::cout << "[DEBUG TOKENSIZE IN LEXER]:";
			std::cout << TokenTypeName(t.type) << " '" << t.lexeme
			<< "' line " << t.line << " col " << t.column << "\n";
		}
#endif
		return out;
	}
	
	// ---------- 诊断访问 ----------
	const std::vector<std::string>& getErrors()   const { return errors; }
	const std::vector<std::string>& getWarnings() const { return warnings; }
	const std::vector<std::string>& getNotes()    const { return notes; }
};
