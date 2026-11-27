#pragma once

#include "Token.h"
#include "Lexer.h"
#include "ast.h"
#include <vector>
#include <string>
#include <memory>

// ============================================================
// CSFC Parser 完整版
// 对齐：手册第 2、3、10、11、13、14、16、17、18 节
// 包含：OPERATOR 后缀 ARG(参数列表) = 函数名 @
// ============================================================
class Parser
{
private:
	std::vector<Token> tokens;
	size_t pos = 0;
	std::vector<std::string> errors;
	
	// ---------- token 访问 ----------
	const Token& peek(size_t offset = 0) const
	{
		size_t p = pos + offset;
		return p < tokens.size() ? tokens[p] : tokens.back();
	}
	
	bool atEnd() const { return peek().type == TokenType::EOF_TOKEN; }
	
	Token advance()
	{
		Token t = peek();
		if (!atEnd()) pos++;
		return t;
	}
	
	bool check(TokenType t) const { return peek().type == t; }
	
	bool match(TokenType t)
	{
		if (check(t)) { advance(); return true; }
		return false;
	}
	
	Token expect(TokenType t, const std::string& what)
	{
		if (check(t)) return advance();
		error("expected " + what + ", got '" + peek().lexeme + "'");
		return peek();
	}
	
	void error(const std::string& msg)
	{
		const Token& t = peek();
		errors.push_back("(Line " + std::to_string(t.line) + ", Col " +
						 std::to_string(t.column) + ") " + msg);
	}
	
	void synchronize()
	{
		while (!atEnd()) {
			if (peek().type == TokenType::AT) { advance(); return; }
			switch (peek().type) {
			case TokenType::KEYWORD_FUNCTION:
			case TokenType::KEYWORD_STRUCT:
			case TokenType::KEYWORD_END_FUNCTION:
			case TokenType::KEYWORD_END_STRUCT:
			case TokenType::KEYWORD_END_IF:
			case TokenType::KEYWORD_END_WHILE:
			case TokenType::KEYWORD_END_FOR:
			case TokenType::KEYWORD_END_TRY:
			case TokenType::KEYWORD_END__TRY_:
				return;
				default: break;
			}
			advance();
		}
	}
	
	// ---------- 类型解析 ----------
	std::shared_ptr<TypeExpr> parseType()
	{
		auto ty = std::make_shared<TypeExpr>();
		
		if (check(TokenType::KEYWORD_AUTO)) {
			advance(); ty->name = "Auto";
		} else if (check(TokenType::KEYWORD_NO_RETURN_TYPE)) {
			advance(); ty->name = "NO_RETURN_TYPE";
		} else if (check(TokenType::IDENTIFIER)) {
			ty->name = advance().lexeme;
		} else {
			error("expected type name, got '" + peek().lexeme + "'");
			return ty;
		}
		
		// Int<Max = ..., Min = ...> / Str<Max = ...> / Text<Encoding = ..., Max = ...>
		if (check(TokenType::OP_LT)) {
			advance();
			while (!atEnd() && !check(TokenType::OP_GT)) {
				std::string arg;
				while (!atEnd() && !check(TokenType::OP_COMMA) && !check(TokenType::OP_GT))
					arg += advance().lexeme + " ";
				if (!arg.empty() && arg.back() == ' ') arg.pop_back();
				ty->args.push_back(arg);
				if (check(TokenType::OP_COMMA)) advance();
			}
			expect(TokenType::OP_GT, "'>'");
		}
		
		// 后缀修饰：Integer(ARRAY)、Point(PTR)
		if (check(TokenType::LPAREN)) {
			advance();
			if (check(TokenType::KEYWORD_ARRAY)) {
				advance(); ty->modifier = "ARRAY";
			} else if (check(TokenType::IDENTIFIER) && peek().lexeme == "PTR") {
				advance(); ty->modifier = "PTR";
			} else {
				error("expected ARRAY or PTR, got '" + peek().lexeme + "'");
			}
			expect(TokenType::RPAREN, "')'");
		}
		
		return ty;
	}
	
	// ---------- 表达式 ----------
	ExprPtr makeExpr(Expr::Kind k, std::string v = "")
	{
		auto e = std::make_shared<Expr>();
		e->kind = k; e->value = std::move(v);
		e->line = peek().line; e->column = peek().column;
		return e;
	}
	
	int precedence(TokenType t) const
	{
		switch (t) {
			case TokenType::OP_OR_OR:   return 1;
			case TokenType::OP_AND_AND: return 2;
			case TokenType::OP_PIPE:    return 3;
			case TokenType::OP_AMP:     return 4;
		case TokenType::OP_EQ:
			case TokenType::OP_NE:      return 5;
		case TokenType::OP_LT:
		case TokenType::OP_LE:
		case TokenType::OP_GT:
			case TokenType::OP_GE:      return 6;
		case TokenType::OP_SHL:
		case TokenType::OP_SHR:
			case TokenType::OP_USHR:    return 7;
		case TokenType::OP_PLUS:
			case TokenType::OP_MINUS:   return 8;
		case TokenType::OP_STAR:
		case TokenType::OP_SLASH:
			case TokenType::OP_PERCENT: return 9;
			case TokenType::OP_CARET:   return 10;
			default: return -1;
		}
	}
	
	ExprPtr parsePrimary()
	{
		// 字面量
		if (check(TokenType::LITERAL_INTEGER)) return makeExpr(Expr::Kind::IntegerLiteral, advance().lexeme);
		if (check(TokenType::LITERAL_HEX))     return makeExpr(Expr::Kind::HexLiteral, advance().lexeme);
		if (check(TokenType::LITERAL_BINARY))  return makeExpr(Expr::Kind::BinaryLiteral, advance().lexeme);
		if (check(TokenType::LITERAL_DECIMAL)) return makeExpr(Expr::Kind::DecimalLiteral, advance().lexeme);
		if (check(TokenType::LITERAL_STRING))  return makeExpr(Expr::Kind::StringLiteral, advance().lexeme);
		if (check(TokenType::KEYWORD_TRUE))    return makeExpr(Expr::Kind::BoolLiteral, advance().lexeme);
		if (check(TokenType::KEYWORD_FALSE))   return makeExpr(Expr::Kind::BoolLiteral, advance().lexeme);
		if (check(TokenType::KEYWORD_NULL))    return makeExpr(Expr::Kind::NullLiteral, advance().lexeme);
		
		// ADDR 变量名 / 字段
		if (check(TokenType::KEYWORD_ADDR)) {
			advance();
			auto e = makeExpr(Expr::Kind::Unary, "ADDR");
			e->children.push_back(parsePrimary());
			return e;
		}
		
		// PTR_TO(指针)
		if (check(TokenType::KEYWORD_PTR_TO)) {
			advance();
			expect(TokenType::LPAREN, "'('");
			auto e = makeExpr(Expr::Kind::Unary, "PTR_TO");
			e->children.push_back(parseExpr());
			expect(TokenType::RPAREN, "')'");
			// 处理后缀 .x / [i]
			while (true) {
				if (check(TokenType::OP_DOT)) {
					advance();
					auto m = makeExpr(Expr::Kind::Member, advance().lexeme);
					m->children.push_back(e);
					e = m;
				} else if (check(TokenType::LBRACKET)) {
					advance();
					auto idx = makeExpr(Expr::Kind::Index);
					idx->children.push_back(e);
					idx->children.push_back(parseExpr());
					expect(TokenType::RBRACKET, "']'");
					e = idx;
				} else break;
			}
			return e;
		}
		
		// ALLOC 类型名 / ALLOC 字节数
		if (check(TokenType::KEYWORD_ALLOC)) {
			advance();
			auto e = makeExpr(Expr::Kind::Call, "ALLOC");
			if (check(TokenType::IDENTIFIER)) {
				e->children.push_back(makeExpr(Expr::Kind::Identifier, advance().lexeme));
			} else {
				e->children.push_back(parseExpr());
			}
			return e;
		}
		
		// 括号 / (CALL ...)
		if (check(TokenType::LPAREN)) {
			advance();
			if (check(TokenType::KEYWORD_CALL)) {
				advance();
				auto e = makeExpr(Expr::Kind::Call);
				
				// 函数名，支持 a.b.c
				std::string name;
				if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN)) {
					name = advance().lexeme;
					while (check(TokenType::OP_DOT)) {
						advance();
						if (check(TokenType::IDENTIFIER)) name += "." + advance().lexeme;
						else { error("expected name after '.'"); break; }
					}
				} else {
					error("expected function name after CALL");
				}
				e->value = name;
				
				if (check(TokenType::LPAREN)) {
					advance();
					while (!atEnd() && !check(TokenType::RPAREN)) {
						e->children.push_back(parseExpr());
						if (!check(TokenType::OP_COMMA)) break;
						advance();
					}
					expect(TokenType::RPAREN, "')'");
				}
				expect(TokenType::RPAREN, "')'");
				return e;
			}
			auto e = parseExpr();
			expect(TokenType::RPAREN, "')'");
			return e;
		}
		
		// 标识符 / MAIN + 成员访问 + 函数调用 + 数组下标
		if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN)) {
			auto e = makeExpr(Expr::Kind::Identifier, advance().lexeme);
			while (true) {
				if (check(TokenType::OP_DOT)) {
					advance();
					if (check(TokenType::IDENTIFIER)) {
						auto m = makeExpr(Expr::Kind::Member, advance().lexeme);
						m->children.push_back(e);
						e = m;
					} else {
						error("expected member name after '.', got '" + peek().lexeme + "'");
						break;
					}
				} else if (check(TokenType::LPAREN)) {
					advance();
					auto call = makeExpr(Expr::Kind::Call, e->value);
					call->children.push_back(e);
					while (!atEnd() && !check(TokenType::RPAREN)) {
						call->children.push_back(parseExpr());
						if (!check(TokenType::OP_COMMA)) break;
						advance();
					}
					expect(TokenType::RPAREN, "')'");
					e = call;
				} else if (check(TokenType::LBRACKET)) {
					advance();
					auto idx = makeExpr(Expr::Kind::Index);
					idx->children.push_back(e);
					idx->children.push_back(parseExpr());
					expect(TokenType::RBRACKET, "']'");
					e = idx;
				} else {
					break;
				}
			}
			return e;
		}
		
		// 一元运算
		if (check(TokenType::OP_BANG) || check(TokenType::OP_MINUS) ||
			check(TokenType::OP_PLUS) || check(TokenType::OP_TILDE)) {
			std::string op = advance().lexeme;
			auto e = makeExpr(Expr::Kind::Unary, op);
			e->children.push_back(parseUnary());
			return e;
		}
		
		error("expected expression, got '" + peek().lexeme + "'");
		auto e = makeExpr(Expr::Kind::Identifier, "<error>");
		if (!atEnd()) advance();
		return e;
	}
	
	ExprPtr parseUnary() { return parsePrimary(); }
	
	ExprPtr parseBinary(int minPrec)
	{
		ExprPtr left = parseUnary();
		while (true) {
			int prec = precedence(peek().type);
			if (prec < minPrec) break;
			std::string op = advance().lexeme;
			ExprPtr right = parseBinary(prec + 1);
			auto e = makeExpr(Expr::Kind::Binary, op);
			e->children.push_back(left);
			e->children.push_back(right);
			left = e;
		}
		return left;
	}
	
	ExprPtr parseExpr() { return parseBinary(0); }
	
	// ---------- 语句 ----------
	StmtPtr makeStmt(Stmt::Kind k)
	{
		auto s = std::make_shared<Stmt>();
		s->kind = k; s->line = peek().line; s->column = peek().column;
		return s;
	}
	
	// VAL 名 类型 [= 初值] @
	StmtPtr parseVarDecl()
	{
		auto s = makeStmt(Stmt::Kind::VarDecl);
		advance(); // VAL
		if (check(TokenType::IDENTIFIER)) s->name = advance().lexeme;
		else error("expected variable name, got '" + peek().lexeme + "'");
		s->type = parseType();
		if (match(TokenType::OP_ASSIGN)) s->init = parseExpr();
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// CONST 名 类型 = 值 @
	StmtPtr parseConstDecl()
	{
		auto s = makeStmt(Stmt::Kind::ConstDecl);
		advance(); // CONST
		if (check(TokenType::IDENTIFIER)) s->name = advance().lexeme;
		else error("expected constant name, got '" + peek().lexeme + "'");
		s->type = parseType();
		expect(TokenType::OP_ASSIGN, "'='");
		s->init = parseExpr();
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// 赋值：左值 = 值 @
	StmtPtr parseAssign()
	{
		auto s = makeStmt(Stmt::Kind::Assign);
		ExprPtr left = parseExpr();
		expect(TokenType::OP_ASSIGN, "'='");
		ExprPtr right = parseExpr();
		auto bin = std::make_shared<Expr>();
		bin->kind = Expr::Kind::Binary;
		bin->value = "=";
		bin->children.push_back(left);
		bin->children.push_back(right);
		s->init = bin;
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// CALL 函数名(参数) @
	StmtPtr parseCallStmt()
	{
		auto s = makeStmt(Stmt::Kind::CallStmt);
		advance(); // CALL
		std::string name;
		if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN)) {
			name = advance().lexeme;
			while (check(TokenType::OP_DOT)) {
				advance();
				if (check(TokenType::IDENTIFIER)) name += "." + advance().lexeme;
				else { error("expected function name after '.'"); break; }
			}
		} else {
			error("expected function name after CALL, got '" + peek().lexeme + "'");
		}
		auto call = makeExpr(Expr::Kind::Call, name);
		if (check(TokenType::LPAREN)) {
			advance();
			while (!atEnd() && !check(TokenType::RPAREN)) {
				call->children.push_back(parseExpr());
				if (!check(TokenType::OP_COMMA)) break;
				advance();
			}
			expect(TokenType::RPAREN, "')'");
		}
		s->init = call;
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// RETURN [值] @
	StmtPtr parseReturn()
	{
		auto s = makeStmt(Stmt::Kind::Return);
		advance(); // RETURN
		if (!check(TokenType::AT)) s->init = parseExpr();
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// BREAK @ / CONTINUE @
	StmtPtr parseBreakContinue(bool isBreak)
	{
		auto s = makeStmt(isBreak ? Stmt::Kind::Break : Stmt::Kind::Continue);
		advance();
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// FREE 指针 @ / REALLOC 指针, 字节数 @
	StmtPtr parseFreeRealloc()
	{
		auto s = makeStmt(Stmt::Kind::ExprStmt);
		if (check(TokenType::KEYWORD_FREE)) {
			advance();
			auto e = makeExpr(Expr::Kind::Call, "FREE");
			e->children.push_back(parseExpr());
			s->init = e;
			expect(TokenType::AT, "'@'");
		} else {
			advance(); // REALLOC
			auto e = makeExpr(Expr::Kind::Call, "REALLOC");
			e->children.push_back(parseExpr());
			expect(TokenType::OP_COMMA, "','");
			e->children.push_back(parseExpr());
			s->init = e;
			expect(TokenType::AT, "'@'");
		}
		return s;
	}
	
	// IMPORT 路径 @
	StmtPtr parseImport()
	{
		auto s = makeStmt(Stmt::Kind::Import);
		advance(); // IMPORT
		if (check(TokenType::LITERAL_STRING)) s->path = advance().lexeme;
		else if (check(TokenType::IDENTIFIER)) s->path = advance().lexeme;
		else error("expected import path, got '" + peek().lexeme + "'");
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// IF (条件) BEGIN_IF ... [ELIF ...] [ELSE ...] END_IF
	StmtPtr parseIf()
	{
#ifdef DEBUG_CSFC_IN_LEXER
		for (auto& t : tokens) {
			std::cout << TokenTypeName(t.type) << " '" << t.lexeme << "'\n";
		}
#endif
		auto s = makeStmt(Stmt::Kind::If);
		advance(); // IF
		expect(TokenType::LPAREN, "'('");
		s->init = parseExpr();
		expect(TokenType::RPAREN, "')'");
		expect(TokenType::KEYWORD_BEGIN_IF, "BEGIN_IF");
		s->body = parseBlockUntil({ TokenType::KEYWORD_ELIF,
			TokenType::KEYWORD_ELSE,
			TokenType::KEYWORD_END_IF });
		
		while (check(TokenType::KEYWORD_ELIF)) {
			advance();
			auto elif = makeStmt(Stmt::Kind::If);
			expect(TokenType::LPAREN, "'('");
			elif->init = parseExpr();
			expect(TokenType::RPAREN, "')'");
			expect(TokenType::KEYWORD_BEGIN_ELIF, "BEGIN_ELIF");
			elif->body = parseBlockUntil({ TokenType::KEYWORD_ELIF,
				TokenType::KEYWORD_ELSE,
				TokenType::KEYWORD_END_IF });
			s->elifBody.push_back(elif);
		}
		
		if (check(TokenType::KEYWORD_ELSE)) {
			advance();
			expect(TokenType::KEYWORD_BEGIN_ELSE, "BEGIN_ELSE");
			s->elseBody = parseBlockUntil({ TokenType::KEYWORD_END_ELSE });
			expect(TokenType::KEYWORD_END_ELSE, "END_ELSE");
		}
		
		expect(TokenType::KEYWORD_END_IF, "END_IF");
		return s;
	}
	
	// WHILE (条件) BEGIN_WHILE ... END_WHILE
	StmtPtr parseWhile()
	{
		auto s = makeStmt(Stmt::Kind::While);
		advance(); // WHILE
		expect(TokenType::LPAREN, "'('");
		s->init = parseExpr();
		expect(TokenType::RPAREN, "')'");
		expect(TokenType::KEYWORD_BEGIN_WHILE, "BEGIN_WHILE");
		s->body = parseBlockUntil({ TokenType::KEYWORD_END_WHILE });
		expect(TokenType::KEYWORD_END_WHILE, "END_WHILE");
		return s;
	}
	
	// FOR (...) BEGIN_FOR ... END_FOR
	StmtPtr parseFor()
	{
		auto s = makeStmt(Stmt::Kind::For);
		advance(); // FOR
		expect(TokenType::LPAREN, "'('");
		
		// 判定：数 '?' 个数（考虑括号嵌套）
		size_t save = pos;
		int qCount = 0, depth = 1;
		while (!atEnd() && depth > 0) {
			if (check(TokenType::LPAREN)) depth++;
			else if (check(TokenType::RPAREN)) depth--;
			else if (check(TokenType::OP_QUESTION)) qCount++;
			advance();
		}
		pos = save;
		
		if (qCount == 2) {
			// 三段式：初始化 ? 条件 ? 更新
			if (check(TokenType::KEYWORD_VAL)) {
				auto init = makeStmt(Stmt::Kind::VarDecl);
				advance(); // VAL
				if (check(TokenType::IDENTIFIER)) init->name = advance().lexeme;
				else error("expected variable name in FOR init");
				init->type = parseType();
				if (match(TokenType::OP_ASSIGN)) init->init = parseExpr();
				s->forInit = init;
			} else if (check(TokenType::IDENTIFIER) && peek(1).type == TokenType::OP_ASSIGN) {
				auto init = makeStmt(Stmt::Kind::Assign);
				ExprPtr left = parseExpr();
				expect(TokenType::OP_ASSIGN, "'='");
				ExprPtr right = parseExpr();
				auto bin = std::make_shared<Expr>();
				bin->kind = Expr::Kind::Binary;
				bin->value = "=";
				bin->children.push_back(left);
				bin->children.push_back(right);
				init->init = bin;
				s->forInit = init;
			} else {
				s->init = parseExpr();
			}
			expect(TokenType::OP_QUESTION, "'?'");
			s->forCond = parseExpr();
			expect(TokenType::OP_QUESTION, "'?'");
			auto upd = makeStmt(Stmt::Kind::Assign);
			ExprPtr left = parseExpr();
			expect(TokenType::OP_ASSIGN, "'='");
			ExprPtr right = parseExpr();
			auto bin = std::make_shared<Expr>();
			bin->kind = Expr::Kind::Binary;
			bin->value = "=";
			bin->children.push_back(left);
			bin->children.push_back(right);
			upd->init = bin;
			s->forUpdate = upd;
		}else {
			// 单表达式：字面量整数当次数，其他当条件
			s->forCount = parseExpr();
			s->forIsCount = (s->forCount->kind == Expr::Kind::IntegerLiteral ||
							 s->forCount->kind == Expr::Kind::HexLiteral ||
							 s->forCount->kind == Expr::Kind::BinaryLiteral);
		}
		
		expect(TokenType::RPAREN, "')'");
		expect(TokenType::KEYWORD_BEGIN_FOR, "BEGIN_FOR");
		s->body = parseBlockUntil({ TokenType::KEYWORD_END_FOR });
		expect(TokenType::KEYWORD_END_FOR, "END_FOR");
		return s;
	}
	
	// TRY ... CATCH ... [FINALLY ...] END_TRY
	StmtPtr parseTry()
	{
		auto s = makeStmt(Stmt::Kind::Try);
		advance(); // TRY
		expect(TokenType::KEYWORD_BEGIN_TRY, "BEGIN_TRY");
		s->body = parseBlockUntil({ TokenType::KEYWORD_CATCH,
			TokenType::KEYWORD_FINALLY,
			TokenType::KEYWORD_END_TRY });
		
		while (check(TokenType::KEYWORD_CATCH)) {
			advance();
			expect(TokenType::LPAREN, "'('");
			auto catchStmt = makeStmt(Stmt::Kind::Catch);
			catchStmt->type = parseType();
			if (check(TokenType::IDENTIFIER)) catchStmt->name = advance().lexeme;
			else error("expected exception variable name, got '" + peek().lexeme + "'");
			expect(TokenType::RPAREN, "')'");
			expect(TokenType::KEYWORD_BEGIN_CATCH, "BEGIN_CATCH");
			catchStmt->body = parseBlockUntil({ TokenType::KEYWORD_END_CATCH });
			expect(TokenType::KEYWORD_END_CATCH, "END_CATCH");
			s->catchBody.push_back(catchStmt);
		}
		
		if (check(TokenType::KEYWORD_FINALLY)) {
			advance();
			expect(TokenType::KEYWORD_BEGIN_FINALLY, "BEGIN_FINALLY");
			s->finallyBody = parseBlockUntil({ TokenType::KEYWORD_END_FINALLY });
			expect(TokenType::KEYWORD_END_FINALLY, "END_FINALLY");
		}
		
		expect(TokenType::KEYWORD_END_TRY, "END_TRY");
		return s;
	}
	
	// _TRY_ ... _CATCH_ (...) ... END__TRY_
	StmtPtr parseTryCompile()
	{
		auto s = makeStmt(Stmt::Kind::Try);
		advance(); // _TRY_
		expect(TokenType::KEYWORD_BEGIN__TRY_, "BEGIN__TRY_");
		s->body = parseBlockUntil({ TokenType::KEYWORD__CATCH_,
			TokenType::KEYWORD_END__TRY_ });
		
		if (check(TokenType::KEYWORD__CATCH_)) {
			advance();
			expect(TokenType::LPAREN, "'('");
			auto catchStmt = makeStmt(Stmt::Kind::Catch);
			catchStmt->type = parseType();
			if (check(TokenType::IDENTIFIER)) catchStmt->name = advance().lexeme;
			else error("expected error type name, got '" + peek().lexeme + "'");
			expect(TokenType::RPAREN, "')'");
			expect(TokenType::KEYWORD_BEGIN__CATCH_, "BEGIN__CATCH_");
			catchStmt->body = parseBlockUntil({ TokenType::KEYWORD_END__CATCH_ });
			expect(TokenType::KEYWORD_END__CATCH_, "END__CATCH_");
			s->catchBody.push_back(catchStmt);
		}
		
		expect(TokenType::KEYWORD_END__TRY_, "END__TRY_");
		return s;
	}
	
	// THROW 异常对象 @
	StmtPtr parseThrow()
	{
		auto s = makeStmt(Stmt::Kind::Throw);
		advance(); // THROW
		s->init = parseExpr();
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// STRUCT 名 BEGIN_STRUCT ... END_STRUCT
	StmtPtr parseStruct()
	{
		auto s = makeStmt(Stmt::Kind::StructDecl);
		advance(); // STRUCT
		if (check(TokenType::IDENTIFIER)) s->name = advance().lexeme;
		else error("expected struct name, got '" + peek().lexeme + "'");
		
		expect(TokenType::KEYWORD_BEGIN_STRUCT, "BEGIN_STRUCT");
		while (!atEnd() && !check(TokenType::KEYWORD_END_STRUCT)) {
			if (check(TokenType::KEYWORD_VAL)) {
				s->fields.push_back(parseVarDecl());
			} else if (check(TokenType::KEYWORD_FUNCTION)) {
				s->fields.push_back(parseFunction());
			} else {
				error("expected field or member function, got '" + peek().lexeme + "'");
				synchronize();
			}
		}
		expect(TokenType::KEYWORD_END_STRUCT, "END_STRUCT");
		return s;
	}
	
	// FUNCTION 返回类型 函数名 ARG(参数) BEGIN_FUNCTION ... END_FUNCTION
	StmtPtr parseFunction()
	{
		auto s = makeStmt(Stmt::Kind::FunctionDecl);
		advance(); // FUNCTION
		
		s->type = parseType();
		
		if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN)) s->name = advance().lexeme;
		else error("expected function name, got '" + peek().lexeme + "'");
		
		if (check(TokenType::KEYWORD_ARG)) advance();
		expect(TokenType::LPAREN, "'('");
		
		if (check(TokenType::KEYWORD_NO_ARGS)) {
			advance(); s->noArgs = true;
		} else {
			while (!atEnd() && !check(TokenType::RPAREN)) {
				auto ptype = parseType();
				std::string pname;
				if (check(TokenType::IDENTIFIER)) pname = advance().lexeme;
				else error("expected parameter name, got '" + peek().lexeme + "'");
				
				if (check(TokenType::OP_ASSIGN)) {
					advance();
					parseExpr(); // 默认值，语义阶段处理
				}
				if (check(TokenType::OP_DOT) && peek(1).type == TokenType::OP_DOT) {
					advance(); advance(); s->variadic = true;
				}
				s->params.push_back({ ptype, pname });
				if (!check(TokenType::OP_COMMA)) break;
				advance();
			}
		}
		expect(TokenType::RPAREN, "')'");
		
		expect(TokenType::KEYWORD_BEGIN_FUNCTION, "BEGIN_FUNCTION");
		s->body = parseBlockUntil({ TokenType::KEYWORD_END_FUNCTION });
		expect(TokenType::KEYWORD_END_FUNCTION, "END_FUNCTION");
		return s;
	}
	
	// FUNCTION_ 别名 = 原函数名 @
	StmtPtr parseFunctionAlias()
	{
		auto s = makeStmt(Stmt::Kind::VarDecl); // 简化：复用 VarDecl 表示别名
		advance(); // FUNCTION_
		if (check(TokenType::IDENTIFIER)) s->name = advance().lexeme;
		else error("expected alias name, got '" + peek().lexeme + "'");
		expect(TokenType::OP_ASSIGN, "'='");
		if (check(TokenType::IDENTIFIER)) s->init = makeExpr(Expr::Kind::Identifier, advance().lexeme);
		else error("expected original function name, got '" + peek().lexeme + "'");
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// OPERATOR 后缀 ARG(参数列表) = 函数名 @
	StmtPtr parseOperator()
	{
		auto s = makeStmt(Stmt::Kind::OperatorDecl);
		advance(); // OPERATOR
		
		// 后缀：标识符或运算符 token 都接受，原样存名字
		if (check(TokenType::IDENTIFIER) ||
			check(TokenType::OP_PLUS) || check(TokenType::OP_MINUS) ||
			check(TokenType::OP_STAR) || check(TokenType::OP_SLASH) ||
			check(TokenType::OP_PERCENT) || check(TokenType::OP_CARET) ||
			check(TokenType::OP_BANG) || check(TokenType::OP_AMP) ||
			check(TokenType::OP_PIPE) || check(TokenType::OP_TILDE) ||
			check(TokenType::OP_SHL) || check(TokenType::OP_SHR) ||
			check(TokenType::OP_USHR) || check(TokenType::OP_EQ) ||
			check(TokenType::OP_NE) || check(TokenType::OP_LT) ||
			check(TokenType::OP_LE) || check(TokenType::OP_GT) ||
			check(TokenType::OP_GE) || check(TokenType::OP_ASSIGN))
		{
			s->name = advance().lexeme;
		} else {
			error("expected operator suffix, got '" + peek().lexeme + "'");
			synchronize();
			return s;
		}
		
		// ARG(参数列表)
		if (check(TokenType::KEYWORD_ARG)) advance();
		expect(TokenType::LPAREN, "'('");
		
		if (check(TokenType::KEYWORD_NO_ARGS)) {
			advance();
			s->noArgs = true;
		} else {
			while (!atEnd() && !check(TokenType::RPAREN)) {
				auto ptype = parseType();
				std::string pname;
				if (check(TokenType::IDENTIFIER)) pname = advance().lexeme;
				else error("expected parameter name, got '" + peek().lexeme + "'");
				s->params.push_back({ ptype, pname });
				if (!check(TokenType::OP_COMMA)) break;
				advance();
			}
		}
		expect(TokenType::RPAREN, "')'");
		
		// = 函数名
		expect(TokenType::OP_ASSIGN, "'='");
		if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN))
			s->init = makeExpr(Expr::Kind::Identifier, advance().lexeme);
		else
			error("expected function name after '=', got '" + peek().lexeme + "'");
		
		expect(TokenType::AT, "'@'");
		return s;
	}
	
	// ---------- 块 ----------
	std::vector<StmtPtr> parseBlockUntil(const std::vector<TokenType>& stops)
	{
		std::vector<StmtPtr> out;
		while (!atEnd()) {
			bool stop = false;
			for (auto t : stops) if (check(t)) { stop = true; break; }
			if (stop) break;
			
			auto st = parseStatement();
			if (st) out.push_back(st);
			else synchronize();
		}
		return out;
	}
	
	// ---------- 语句分派 ----------
	StmtPtr parseStatement()
	{
		if (check(TokenType::KEYWORD_PTR_TO) || check(TokenType::KEYWORD_ADDR)) {
			ExprPtr left = parseExpr();
			if (match(TokenType::OP_ASSIGN)) {
				auto s = makeStmt(Stmt::Kind::Assign);
				ExprPtr right = parseExpr();
				auto bin = std::make_shared<Expr>();
				bin->kind = Expr::Kind::Binary;
				bin->value = "=";
				bin->children.push_back(left);
				bin->children.push_back(right);
				s->init = bin;
				expect(TokenType::AT, "'@'");
				return s;
			}
			auto s = makeStmt(Stmt::Kind::ExprStmt);
			s->init = left;
			expect(TokenType::AT, "'@'");
			return s;
		}
		if (check(TokenType::KEYWORD_VAL))            return parseVarDecl();
		if (check(TokenType::KEYWORD_CONST))          return parseConstDecl();
		if (check(TokenType::KEYWORD_CALL))           return parseCallStmt();
		if (check(TokenType::KEYWORD_RETURN))         return parseReturn();
		if (check(TokenType::KEYWORD_IF))             return parseIf();
		if (check(TokenType::KEYWORD_WHILE))          return parseWhile();
		if (check(TokenType::KEYWORD_FOR))            return parseFor();
		if (check(TokenType::KEYWORD_BREAK))          return parseBreakContinue(true);
		if (check(TokenType::KEYWORD_CONTINUE))       return parseBreakContinue(false);
		if (check(TokenType::KEYWORD_IMPORT))         return parseImport();
		if (check(TokenType::KEYWORD_STRUCT))         return parseStruct();
		if (check(TokenType::KEYWORD_FUNCTION))       return parseFunction();
		if (check(TokenType::KEYWORD_FUNCTION_ALIAS)) return parseFunctionAlias();
		if (check(TokenType::KEYWORD_TRY))            return parseTry();
		if (check(TokenType::KEYWORD__TRY_))          return parseTryCompile();
		if (check(TokenType::KEYWORD_THROW))          return parseThrow();
		if (check(TokenType::KEYWORD_FREE) ||
			check(TokenType::KEYWORD_REALLOC))        return parseFreeRealloc();
		if (check(TokenType::KEYWORD_OPERATOR))       return parseOperator();
		
		// 赋值或表达式语句
		if (check(TokenType::IDENTIFIER) || check(TokenType::KEYWORD_MAIN)) {
			auto s = makeStmt(Stmt::Kind::Assign);
			ExprPtr left = parseExpr();
			if (match(TokenType::OP_ASSIGN)) {
				ExprPtr right = parseExpr();
				auto bin = std::make_shared<Expr>();
				bin->kind = Expr::Kind::Binary;
				bin->value = "=";
				bin->children.push_back(left);
				bin->children.push_back(right);
				s->init = bin;
				expect(TokenType::AT, "'@'");
				return s;
			}
			auto e = makeStmt(Stmt::Kind::ExprStmt);
			e->init = left;
			expect(TokenType::AT, "'@'");
			return e;
		}
		
		error("unexpected token '" + peek().lexeme + "'");
		advance();
		return nullptr;
	}
	
public:
	explicit Parser(const std::vector<Token>& toks) : tokens(toks)
	{
		if (tokens.empty() || tokens.back().type != TokenType::EOF_TOKEN)
			tokens.push_back({ TokenType::EOF_TOKEN, "", 0, 0 });
	}
	
	Program parse()
	{
		Program prog;
		while (!atEnd()) {
			auto st = parseStatement();
			if (st) prog.decls.push_back(st);
			else synchronize();
		}
		return prog;
	}
	
	const std::vector<std::string>& getErrors() const { return errors; }
};
