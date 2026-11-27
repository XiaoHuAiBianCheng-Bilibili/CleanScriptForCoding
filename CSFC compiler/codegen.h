#pragma once

#include "ast.h"
#include "semantic.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <cctype>

// ============================================================
// CSFC Codegen：AST → C++
// ============================================================
class Codegen {
private:
	std::string outputPath;
	std::ostringstream out;
	int indentLevel = 0;
	
	std::unordered_map<std::string, SemType> varTypes;
	std::unordered_map<std::string, SemType> funcReturnTypes;
	std::unordered_map<std::string, std::vector<SemType>> funcParamTypes;
	std::unordered_map<std::string, std::string> funcAliases;
	std::unordered_map<std::string, std::string> operatorBindings;
	std::unordered_set<std::string> declaredStructs;
	
	std::string currentFunction;
	bool inFunction = false;
	
	void indent();
	void line(const std::string& s);
	std::string typeToCpp(const SemType& t);
	std::string typeExprToCpp(const std::shared_ptr<TypeExpr>& t);
	std::string escapeString(const std::string& s);
	std::string mangleName(const std::string& name);
	
	std::string genExpr(const ExprPtr& e);
	std::string genBinary(const ExprPtr& e);
	std::string genUnary(const ExprPtr& e);
	std::string genCall(const ExprPtr& e);
	std::string genMember(const ExprPtr& e);
	std::string genIndex(const ExprPtr& e);
	std::string genCast(const ExprPtr& e);
	
	void genStmt(const StmtPtr& s);
	void genVarDecl(const StmtPtr& s);
	void genConstDecl(const StmtPtr& s);
	void genAssign(const StmtPtr& s);
	void genCallStmt(const StmtPtr& s);
	void genReturn(const StmtPtr& s);
	void genIf(const StmtPtr& s);
	void genWhile(const StmtPtr& s);
	void genFor(const StmtPtr& s);
	void genBreakContinue(const StmtPtr& s);
	void genFunction(const StmtPtr& fn);
	void genStruct(const StmtPtr& st);
	void genTry(const StmtPtr& s);
	void genThrow(const StmtPtr& s);
	void genImport(const StmtPtr& s);
	void genOperator(const StmtPtr& op);
	void genBlock(const std::vector<StmtPtr>& body);
	
	std::string stdFuncName(const std::string& name);
	
	void collectFromSemantic(const SemanticAnalyzer& sem);
	
public:
	explicit Codegen(std::string path) : outputPath(std::move(path)) {}
	
	bool generate(const Program& prog, const SemanticAnalyzer& sem);
	
	const std::string& getOutputPath() const { return outputPath; }
};

// ============================================================
// 实现（inline，防止多 .cpp 包含时重复定义）
// ============================================================

inline void Codegen::indent()
{
	for (int i = 0; i < indentLevel; ++i) out << "    ";
}

inline void Codegen::line(const std::string& s)
{
	indent();
	out << s << "\n";
}

inline std::string Codegen::escapeString(const std::string& s)
{
	std::string r;
	r.reserve(s.size());
	for (char c : s) {
		switch (c) {
			case '\\': r += "\\\\"; break;
			case '"':  r += "\\\""; break;
			case '\n': r += "\\n"; break;
			case '\t': r += "\\t"; break;
			case '\r': r += "\\r"; break;
			case '\0': r += "\\0"; break;
			case '\a': r += "\\a"; break;
			case '\b': r += "\\b"; break;
			case '\f': r += "\\f"; break;
			case '\v': r += "\\v"; break;
			default:   r += c; break;
		}
	}
	return r;
}

inline std::string Codegen::mangleName(const std::string& name)
{
	return name;
}

inline std::string Codegen::typeToCpp(const SemType& t)
{
	switch (t.kind) {
		case SemType::Kind::Bool:      return "bool";
		case SemType::Kind::Integer:   return "int64_t";
		case SemType::Kind::Decimal:   return "double";
		case SemType::Kind::Character: return "char";
		case SemType::Kind::String:    return "std::string";
		case SemType::Kind::Str:       return "std::string";
		case SemType::Kind::Text:      return "std::string";
		case SemType::Kind::UTF8:      return "std::string";
		case SemType::Kind::UTF16:     return "std::u16string";
		case SemType::Kind::UTF32:     return "std::u32string";
		case SemType::Kind::ASCII_Str: return "std::string";
		case SemType::Kind::Regex:     return "std::regex";
		case SemType::Kind::FormatString: return "std::string";
	case SemType::Kind::Array:
		return "CSFCArray";
	case SemType::Kind::Ptr:
		return (t.elem ? typeToCpp(*t.elem) : std::string("void")) + "*";
	case SemType::Kind::Struct:
		return t.name;
		case SemType::Kind::Void:      return "void";
		case SemType::Kind::Auto:      return "auto";
		default:                       return "int64_t";
	}
}

inline std::string Codegen::typeExprToCpp(const std::shared_ptr<TypeExpr>& t)
{
	if (!t) return "int64_t";
	
	// 先处理 ARRAY / PTR 修饰
	if (t->modifier == "ARRAY")return "CSFCArray";
	if (t->modifier == "PTR") {
		auto inner = std::make_shared<TypeExpr>(*t);
		inner->modifier.clear();
		return typeExprToCpp(inner) + "*";
	}
	
	// 再处理基础类型
	if (t->name == "Integer")   return "int64_t";
	if (t->name == "Decimal")   return "double";
	if (t->name == "Bool")      return "bool";
	if (t->name == "Character" || t->name == "Char") return "char";
	if (t->name == "String" || t->name == "Str" ||
		t->name == "Text" || t->name == "UTF8" ||
		t->name == "ASCII_Str") return "std::string";
	if (t->name == "UTF16")     return "std::u16string";
	if (t->name == "UTF32")     return "std::u32string";
	if (t->name == "Regex")     return "std::regex";
	if (t->name == "FormatString") return "std::string";
	if (t->name == "FILE") return "CSFCFile";
	return t->name;
}

inline std::string Codegen::genExpr(const ExprPtr& e)
{
	if (!e) return "0";
	switch (e->kind) {
		case Expr::Kind::IntegerLiteral:  return e->value;
		case Expr::Kind::HexLiteral:      return e->value;
		case Expr::Kind::BinaryLiteral:   return "0b" + e->value.substr(2);
		case Expr::Kind::DecimalLiteral:  return e->value;
#ifndef DEBUG_CSFC_IN_CODEGEN
		case Expr::Kind::StringLiteral:   return "\"" + escapeString(e->value.substr(1, e->value.size() - 2)) + "\"";
#else
		case Expr::Kind::StringLiteral: {
			std::string raw = e->value.substr(1, e->value.size() - 2);
			std::cerr << "DEBUG raw bytes: ";
			for (char c : raw) std::cerr << (int)(unsigned char)c << " ";
			std::cerr << "\n";
			std::string esc = escapeString(raw);
			std::cerr << "DEBUG esc bytes: ";
			for (char c : esc) std::cerr << (int)(unsigned char)c << " ";
			std::cerr << "\n";
			return "\"" + esc + "\"";
		}
#endif
	case Expr::Kind::CharacterLiteral:
		return "'" + escapeString(e->value.substr(1, e->value.size() - 2)) + "'";
		case Expr::Kind::BoolLiteral:     return e->value == "TRUE" ? "true" : "false";
		case Expr::Kind::NullLiteral:     return "nullptr";
		case Expr::Kind::Identifier:      return mangleName(e->value);
		case Expr::Kind::Binary:          return genBinary(e);
		case Expr::Kind::Unary:           return genUnary(e);
		case Expr::Kind::Call:            return genCall(e);
		case Expr::Kind::Member:          return genMember(e);
		case Expr::Kind::Index:           return genIndex(e);
		case Expr::Kind::Cast:            return genCast(e);
		default:                          return "0";
	}
}

inline std::string Codegen::genBinary(const ExprPtr& e)
{
	std::string l = genExpr(e->children[0]);
	std::string r = genExpr(e->children[1]);
	const std::string& op = e->value;
	
	auto oit = operatorBindings.find(op);
	if (oit != operatorBindings.end() && oit->second != currentFunction)
		return oit->second + "(" + l + ", " + r + ")";
	
	if (op == "^")  return "std::pow(" + l + ", " + r + ")";
	if (op == "&&" || op == "||" || op == "==" || op == "!=" ||
		op == "<" || op == "<=" || op == ">" || op == ">=" ||
		op == "+" || op == "-" || op == "*" || op == "/" ||
		op == "%" || op == "&" || op == "|" || op == "<<" ||
		op == ">>" || op == ">>>")
		return "(" + l + " " + op + " " + r + ")";
	
	return "(" + l + " " + op + " " + r + ")";
}

inline std::string Codegen::genUnary(const ExprPtr& e)
{
	std::string operand = genExpr(e->children[0]);
	const std::string& op = e->value;
	
	if (op == "!")      return "(!" + operand + ")";
	if (op == "~")      return "(~" + operand + ")";
	if (op == "-")      return "(-" + operand + ")";
	if (op == "+")      return "(+" + operand + ")";
	if (op == "ADDR")   return "(&" + operand + ")";
	if (op == "PTR_TO") return "(*" + operand + ")";
	return operand;
}

inline std::string Codegen::genCall(const ExprPtr& e)
{
	const std::string& name = e->value;
	
	if (name == "ALLOC") {
		if (e->children.size() == 1) {
			auto& c = e->children[0];
			if (c->kind == Expr::Kind::Identifier)
				return "new " + c->value + "()";
			return "(new char[" + genExpr(c) + "])";
		}
		return "(new char[0])";
	}
	if (name == "FREE")
		return "(delete " + genExpr(e->children[0]) + ", nullptr)";
	if (name == "REALLOC")
		return "reinterpret_cast<void*>(realloc(" + genExpr(e->children[0]) +
		", " + genExpr(e->children[1]) + "))";
	if (name == "FILE.open") {
		std::string args;
		for (size_t i = 0; i < e->children.size(); ++i) {
			if (i > 0) args += ", ";
			args += genExpr(e->children[i]);
		}
		return "csfc_file_open(" + args + ")";
	}
	if (name.size() > 6 && name.substr(name.size() - 6) == ".write") {
		std::string obj = name.substr(0, name.size() - 6);
		return obj + ".write(" + genExpr(e->children[0]) + ")";
	}
	if (name.size() > 6 && name.substr(name.size() - 6) == ".close") {
		std::string obj = name.substr(0, name.size() - 6);
		return obj + ".close()";
	}
	std::string cppName = stdFuncName(name);
	std::string args;
	size_t start = 0;
	if (!e->children.empty() && e->children[0]->kind == Expr::Kind::Identifier &&
		e->children[0]->value == name)
		start = 1;
	for (size_t i = start; i < e->children.size(); ++i) {
		if (i > start) args += ", ";
		args += genExpr(e->children[i]);
	}
	return cppName + "(" + args + ")";
}

inline std::string Codegen::genMember(const ExprPtr& e)
{
	std::string base = genExpr(e->children[0]);
	return base + "." + mangleName(e->value);
}

inline std::string Codegen::genIndex(const ExprPtr& e)
{
	std::string base = genExpr(e->children[0]);
	std::string idx = genExpr(e->children[1]);
	return base + "[" + idx + "]";
}

inline std::string Codegen::genCast(const ExprPtr& e)
{
	std::string target = typeExprToCpp(e->type);
	std::string val = genExpr(e->children[0]);
	return "static_cast<" + target + ">(" + val + ")";
}

inline std::string Codegen::stdFuncName(const std::string& name)
{
	if (name == "PRINT")  return "csfc_print";
	if (name == "PRINTLN") return "csfc_println";
	if (name == "EPRINT") return "csfc_eprint";
	if (name == "INPUT")  return "csfc_input";
	
	if (name == "CONCAT") return "csfc_concat";
	if (name == "LENGTH") return "csfc_length";
	if (name == "SUBSTR") return "csfc_substr";
	if (name == "INDEXOF") return "csfc_indexof";
	if (name == "CONTAINS") return "csfc_contains";
	if (name == "STARTSWITH") return "csfc_startswith";
	if (name == "ENDSWITH") return "csfc_endswith";
	if (name == "REPLACE") return "csfc_replace";
	if (name == "SPLIT") return "csfc_split";
	if (name == "TRIM") return "csfc_trim";
	if (name == "UPPER") return "csfc_upper";
	if (name == "LOWER") return "csfc_lower";
	
	if (name == "ABS") return "std::abs";
	if (name == "SQRT") return "std::sqrt";
	if (name == "POW") return "std::pow";
	if (name == "ROUND") return "csfc_round";
	if (name == "FLOOR") return "static_cast<int64_t>(std::floor";
	if (name == "CEIL") return "static_cast<int64_t>(std::ceil";
	if (name == "TRUNC") return "static_cast<int64_t>(std::trunc";
	if (name == "MIN") return "std::min";
	if (name == "MAX") return "std::max";
	if (name == "CLAMP") return "csfc_clamp";
	if (name == "GCD") return "csfc_gcd";
	if (name == "LCM") return "csfc_lcm";
	if (name == "PERM") return "csfc_perm";
	if (name == "COMB") return "csfc_comb";
	if (name == "FACTORIAL") return "csfc_factorial";
	if (name == "DMOD") return "std::fmod";
	if (name == "XOR") return "csfc_xor";
	
	if (name == "MATCH") return "csfc_match";
	if (name == "FIND") return "csfc_find";
	if (name == "FINDALL") return "csfc_findall";
	if (name == "REPLACE_REGEX") return "csfc_replace_regex";
	if (name == "SPLIT_REGEX") return "csfc_split_regex";
	if (name == "COMPILE_REGEX") return "csfc_compile_regex";
	
	if (name == "FORMAT") return "csfc_format";
	if (name == "FORMAT_STRING") return "csfc_format_string";
	
	if (name == "TO_INTEGER") return "csfc_to_integer";
	if (name == "TO_DECIMAL") return "csfc_to_decimal";
	if (name == "TO_STRING") return "csfc_to_string";
	if (name == "TO_BOOL") return "csfc_to_bool";
	if (name == "CAST") return "csfc_cast";
	
	if (name == "NOW") return "csfc_now";
	if (name == "TIME") return "csfc_time";
	if (name == "SLEEP") return "csfc_sleep";
	if (name == "EXIT") return "csfc_exit";
	if (name == "GETENV") return "csfc_getenv";
	if (name == "SETENV") return "csfc_setenv";
	
	if (name == "RANDOM") return "csfc_random";
	if (name == "RANDINT") return "csfc_randint";
	if (name == "SEED") return "csfc_seed";
	
	if (name == "ARRAY_NEW") return "csfc_array_new";
	if (name == "ARRAY_LENGTH") return "csfc_array_length";
	if (name == "ARRAY_GET") return "csfc_array_get";
	if (name == "ARRAY_SET") return "csfc_array_set";
	if (name == "ARRAY_PUSH") return "csfc_array_push";
	if (name == "ARRAY_POP") return "csfc_array_pop";
	if (name == "ARRAY_INSERT") return "csfc_array_insert";
	if (name == "ARRAY_REMOVE") return "csfc_array_remove";
	if (name == "ARRAY_SLICE") return "csfc_array_slice";
	
	auto ait = funcAliases.find(name);
	if (ait != funcAliases.end()) return ait->second;
	
	return mangleName(name);
}

inline void Codegen::genVarDecl(const StmtPtr& s)
{
	std::string cppType = typeExprToCpp(s->type);
	std::string name = mangleName(s->name);
	if (s->init)
		line(cppType + " " + name + " = " + genExpr(s->init) + ";");
	else
		line(cppType + " " + name + ";");
}

inline void Codegen::genConstDecl(const StmtPtr& s)
{
	std::string cppType = typeExprToCpp(s->type);
	std::string name = mangleName(s->name);
	line("const " + cppType + " " + name + " = " + genExpr(s->init) + ";");
}

inline void Codegen::genAssign(const StmtPtr& s)
{
	if (s->init && s->init->kind == Expr::Kind::Binary && s->init->value == "=") {
		line(genExpr(s->init->children[0]) + " = " + genExpr(s->init->children[1]) + ";");
	} else if (s->init) {
		line(genExpr(s->init) + ";");
	}
}

inline void Codegen::genCallStmt(const StmtPtr& s)
{
	if (s->init) line(genExpr(s->init) + ";");
}

inline void Codegen::genReturn(const StmtPtr& s)
{
	if (s->init) line("return " + genExpr(s->init) + ";");
	else         line("return;");
}

inline void Codegen::genIf(const StmtPtr& s)
{
	line("if (" + genExpr(s->init) + ") {");
	indentLevel++;
	genBlock(s->body);
	indentLevel--;
	line("}");
	
	for (auto& e : s->elifBody) {
		line("else if (" + genExpr(e->init) + ") {");
		indentLevel++;
		genBlock(e->body);
		indentLevel--;
		line("}");
	}
	
	if (!s->elseBody.empty()) {
		line("else {");
		indentLevel++;
		genBlock(s->elseBody);
		indentLevel--;
		line("}");
	}
}

inline void Codegen::genWhile(const StmtPtr& s)
{
	line("while (" + genExpr(s->init) + ") {");
	indentLevel++;
	genBlock(s->body);
	indentLevel--;
	line("}");
}

inline void Codegen::genFor(const StmtPtr& s)
{
	if (s->forIsCount) {
		line("for (int64_t _i = 0; _i < " + genExpr(s->forCount) + "; _i = _i + 1) {");
		indentLevel++;
		genBlock(s->body);
		indentLevel--;
		line("}");
		return;
	}
	
	// FOR (条件)：forCount 存的是条件
	if (!s->forCond && s->forCount) {
		line("while (" + genExpr(s->forCount) + ") {");
		indentLevel++;
		genBlock(s->body);
		indentLevel--;
		line("}");
		return;
	}
	
	// 三段式
	std::string init;
	if (s->forInit) {
		if (s->forInit->kind == Stmt::Kind::VarDecl) {
			init = typeExprToCpp(s->forInit->type) + " " +
			mangleName(s->forInit->name);
			if (s->forInit->init) init += " = " + genExpr(s->forInit->init);
		}
	}
	std::string cond = s->forCond ? genExpr(s->forCond) : "true";
	std::string update;
	if (s->forUpdate && s->forUpdate->init) update = genExpr(s->forUpdate->init);
	line("for (" + init + "; " + cond + "; " + update + ") {");
	indentLevel++;
	genBlock(s->body);
	indentLevel--;
	line("}");
}

inline void Codegen::genBreakContinue(const StmtPtr& s)
{
	if (s->kind == Stmt::Kind::Break) line("break;");
	else line("continue;");
}

inline void Codegen::genFunction(const StmtPtr& fn)
{
	SemType ret = funcReturnTypes.count(fn->name)
	? funcReturnTypes[fn->name]
	: SemType{};
	std::string cppRet = (fn->noReturnType ||
						  (fn->type && fn->type->name == "NO_RETURN_TYPE"))
	? "void" : typeToCpp(ret);
	if (fn->type && fn->type->name == "Auto") cppRet = "auto";
	
	// CSFC 的 MAIN 特殊处理
	if (fn->name == "MAIN") {
		std::string sig = "int main(";
		if (fn->noArgs) {
			sig += ")";
		} else {
			sig += "int argc, char** argv)";
		}
		line(sig + " {");
		indentLevel++;
		currentFunction = fn->name;
		inFunction = true;
		genBlock(fn->body);
		inFunction = false;
		indentLevel--;
		line("}");
		return;
	}
	
	std::string sig = cppRet + " " + mangleName(fn->name) + "(";
	if (fn->noArgs) {
		sig += "void";
	} else {
		for (size_t i = 0; i < fn->params.size(); ++i) {
			if (i > 0) sig += ", ";
			sig += typeExprToCpp(fn->params[i].first) + " " +
			mangleName(fn->params[i].second);
		}
	}
	sig += ")";
	
	line(sig + " {");
	indentLevel++;
	
	currentFunction = fn->name;
	inFunction = true;
	genBlock(fn->body);
	inFunction = false;
	
	indentLevel--;
	line("}");
}

inline void Codegen::genStruct(const StmtPtr& st)
{
	line("struct " + mangleName(st->name) + " {");
	indentLevel++;
	
	std::vector<StmtPtr> memberFuncs;
	for (auto& f : st->fields) {
		if (f->kind == Stmt::Kind::VarDecl) {
			line(typeExprToCpp(f->type) + " " + mangleName(f->name) +
				 (f->init ? " = " + genExpr(f->init) : "") + ";");
		} else if (f->kind == Stmt::Kind::FunctionDecl) {
			memberFuncs.push_back(f);
		}
	}
	
	line(mangleName(st->name) + "() = default;");
	
	for (auto& f : memberFuncs) {
		SemType ret = funcReturnTypes.count(st->name + "::" + f->name)
		? funcReturnTypes[st->name + "::" + f->name]
		: SemType{};
		std::string cppRet = (f->noReturnType ||
							  (f->type && f->type->name == "NO_RETURN_TYPE"))
		? "void" : typeToCpp(ret);
		if (f->type && f->type->name == "Auto") cppRet = "auto";
		std::string sig = cppRet + " " + mangleName(f->name) + "(";
		if (f->noArgs) sig += "void";
		else {
			for (size_t i = 0; i < f->params.size(); ++i) {
				if (i > 0) sig += ", ";
				sig += typeExprToCpp(f->params[i].first) + " " +
				mangleName(f->params[i].second);
			}
		}
		sig += ");";
		line(sig);
	}
	
	indentLevel--;
	line("};");
	
	for (auto& f : memberFuncs) {
		SemType ret = funcReturnTypes.count(st->name + "::" + f->name)
		? funcReturnTypes[st->name + "::" + f->name]
		: SemType{};
		std::string cppRet = (f->noReturnType ||
							  (f->type && f->type->name == "NO_RETURN_TYPE"))
		? "void" : typeToCpp(ret);
		if (f->type && f->type->name == "Auto") cppRet = "auto";
		std::string sig = cppRet + " " + mangleName(st->name) + "::" +
		mangleName(f->name) + "(";
		if (f->noArgs) sig += "void";
		else {
			for (size_t i = 0; i < f->params.size(); ++i) {
				if (i > 0) sig += ", ";
				sig += typeExprToCpp(f->params[i].first) + " " +
				mangleName(f->params[i].second);
			}
		}
		sig += ")";
		line(sig + " {");
		indentLevel++;
		currentFunction = st->name + "::" + f->name;
		inFunction = true;
		genBlock(f->body);
		inFunction = false;
		indentLevel--;
		line("}");
	}
}

inline void Codegen::genTry(const StmtPtr& s)
{
	line("try {");
	indentLevel++;
	genBlock(s->body);
	indentLevel--;
	line("}");
	
	for (auto& c : s->catchBody) {
		std::string exType = c->type ? typeExprToCpp(c->type) : "std::exception";
		line("catch (const " + exType + "& " + mangleName(c->name) + ") {");
		indentLevel++;
		genBlock(c->body);
		indentLevel--;
		line("}");
	}
	
	if (!s->finallyBody.empty()) {
		line("// FINALLY:");
		genBlock(s->finallyBody);
	}
}

inline void Codegen::genThrow(const StmtPtr& s)
{
	if (s->init && s->init->kind == Expr::Kind::StringLiteral)line("throw std::string(" + genExpr(s->init) + ");");
	else line("throw " + genExpr(s->init) + ";");
}

inline void Codegen::genImport(const StmtPtr& s)
{
	line("// IMPORT " + s->path);
}

inline void Codegen::genOperator(const StmtPtr& op)
{
	operatorBindings[op->name] = op->init->value;
	line("// OPERATOR " + op->name + " -> " + op->init->value);
}

inline void Codegen::genBlock(const std::vector<StmtPtr>& body)
{
	for (auto& st : body) genStmt(st);
}

inline void Codegen::genStmt(const StmtPtr& s)
{
	if (!s) return;
	switch (s->kind) {
		case Stmt::Kind::VarDecl:     genVarDecl(s); break;
		case Stmt::Kind::ConstDecl:   genConstDecl(s); break;
		case Stmt::Kind::Assign:      genAssign(s); break;
		case Stmt::Kind::CallStmt:    genCallStmt(s); break;
		case Stmt::Kind::ExprStmt:    if (s->init) line(genExpr(s->init) + ";"); break;
		case Stmt::Kind::Return:      genReturn(s); break;
		case Stmt::Kind::If:          genIf(s); break;
		case Stmt::Kind::While:       genWhile(s); break;
		case Stmt::Kind::For:         genFor(s); break;
	case Stmt::Kind::Break:
		case Stmt::Kind::Continue:    genBreakContinue(s); break;
		case Stmt::Kind::FunctionDecl: genFunction(s); break;
		case Stmt::Kind::StructDecl:  genStruct(s); break;
		case Stmt::Kind::Try:         genTry(s); break;
		case Stmt::Kind::Throw:       genThrow(s); break;
		case Stmt::Kind::Import:      genImport(s); break;
		case Stmt::Kind::OperatorDecl: genOperator(s); break;
		default: break;
	}
}

inline void Codegen::collectFromSemantic(const SemanticAnalyzer& sem)
{
	(void)sem;
}

inline bool Codegen::generate(const Program& prog, const SemanticAnalyzer& sem)
{
	collectFromSemantic(sem);
	for (auto& d : prog.decls) {
		if (d->kind == Stmt::Kind::OperatorDecl && d->init) {
			operatorBindings[d->name] = d->init->value;
		}
	}
	out << "// CSFC Compiler Gen, Do Not Touch\n";
	out << "#include <iostream>\n";
	out << "#include <string>\n";
	out << "#include <vector>\n";
	out << "#include <fstream>\n";
	out << "#include <cstdint>\n";
	out << "#include <cmath>\n";
	out << "#include <cstdlib>\n";
	out << "#include <cstring>\n";
	out << "#include <algorithm>\n";
	out << "#include <regex>\n";
	out << "#include <chrono>\n";
	out << "#include <thread>\n";
	out << "#include <random>\n";
	out << "#include <stdexcept>\n";
	out << "#include <sstream>\n";
	out << "\n";
	out << "// ===== CSFC Runtime =====\n";
	
	// ===== CSFCArray =====
	out << "struct CSFCArray {\n";
	out << "    std::vector<int64_t> data;\n";
	out << "    CSFCArray() = default;\n";
	out << "    explicit CSFCArray(int64_t n) : data((size_t)n) {}\n";
	out << "    int64_t& operator[](int64_t i) { return data[(size_t)(i - 1)]; }\n";
	out << "    const int64_t& operator[](int64_t i) const { return data[(size_t)(i - 1)]; }\n";
	out << "    int64_t size() const { return (int64_t)data.size(); }\n";
	out << "    void push_back(int64_t v) { data.push_back(v); }\n";
	out << "    int64_t pop_back() { int64_t v = data.back(); data.pop_back(); return v; }\n";
	out << "    void insert(int64_t i, int64_t v) { data.insert(data.begin() + (i - 1), v); }\n";
	out << "    int64_t remove(int64_t i) { int64_t v = data[(size_t)(i - 1)]; data.erase(data.begin() + (i - 1)); return v; }\n";
	out << "};\n";
	
	// ===== 输入输出 =====
	out << "inline void csfc_print(const std::string& s, const std::string& end = \"\\n\","
	" const std::string& begin = \"\", int64_t step = 1) {\n";
	out << "    if (begin.size()) std::cout << begin;\n";
	out << "    if (step <= 0) { std::cout << s << end; return; }\n";
	out << "    for (size_t i = 0; i < s.size(); i += (size_t)step) std::cout << s[i];\n";
	out << "    std::cout << end;\n";
	out << "}\n";
	out << "inline void csfc_println(const std::string& s) { std::cout << s << \"\\n\"; }\n";
	out << "inline void csfc_eprint(const std::string& s) { std::cerr << s; }\n";
	out << "inline std::string csfc_input(const std::string& prompt = \"\") {\n";
	out << "    if (!prompt.empty()) std::cout << prompt;\n";
	out << "    std::string s; std::getline(std::cin, s); return s;\n";
	out << "}\n";
	
	// ===== 字符串 =====
	out << "inline std::string csfc_concat(const std::string& a, const std::string& b) { return a + b; }\n";
	out << "inline int64_t csfc_length(const std::string& s) { return (int64_t)s.size(); }\n";
	out << "inline std::string csfc_substr(const std::string& s, int64_t start, int64_t len) {\n";
	out << "    if (start < 1) start = 1;\n";
	out << "    if ((size_t)(start - 1) >= s.size()) return \"\";\n";
	out << "    return s.substr(start - 1, (size_t)len);\n";
	out << "}\n";
	out << "inline int64_t csfc_indexof(const std::string& s, const std::string& sub) {\n";
	out << "    auto p = s.find(sub); return p == std::string::npos ? -1 : (int64_t)p + 1;\n";
	out << "}\n";
	out << "inline bool csfc_contains(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }\n";
	out << "inline bool csfc_startswith(const std::string& s, const std::string& p) { return s.rfind(p, 0) == 0; }\n";
	out << "inline bool csfc_endswith(const std::string& s, const std::string& p) {\n";
	out << "    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;\n";
	out << "}\n";
	out << "inline std::string csfc_replace(const std::string& s, const std::string& o, const std::string& n) {\n";
	out << "    if (o.empty()) return s;\n";
	out << "    std::string r = s; size_t pos = 0;\n";
	out << "    while ((pos = r.find(o, pos)) != std::string::npos) { r.replace(pos, o.size(), n); pos += n.size(); }\n";
	out << "    return r;\n";
	out << "}\n";
	out << "inline CSFCArray csfc_split(const std::string& s, const std::string& sep) {\n";
	out << "    CSFCArray r; if (sep.empty()) { r.push_back(0); return r; }\n";
	out << "    size_t pos = 0, prev = 0;\n";
	out << "    while ((pos = s.find(sep, prev)) != std::string::npos) { r.push_back((int64_t)s.substr(prev, pos - prev).size()); prev = pos + sep.size(); }\n";
	out << "    r.push_back((int64_t)s.substr(prev).size()); return r;\n";
	out << "}\n";
	out << "inline std::string csfc_trim(const std::string& s) {\n";
	out << "    size_t a = s.find_first_not_of(\" \\t\\r\\n\"); if (a == std::string::npos) return \"\";\n";
	out << "    size_t b = s.find_last_not_of(\" \\t\\r\\n\"); return s.substr(a, b - a + 1);\n";
	out << "}\n";
	out << "inline std::string csfc_upper(const std::string& s) { std::string r = s; for (auto& c : r) c = (char)std::toupper((unsigned char)c); return r; }\n";
	out << "inline std::string csfc_lower(const std::string& s) { std::string r = s; for (auto& c : r) c = (char)std::tolower((unsigned char)c); return r; }\n";
	
	// ===== 数学 =====
	out << "inline double csfc_round(double x, int64_t n) { double p = std::pow(10.0, (double)n); return std::round(x * p) / p; }\n";
	out << "inline int64_t csfc_gcd(int64_t a, int64_t b) { while (b) { int64_t t = a % b; a = b; b = t; } return a < 0 ? -a : a; }\n";
	out << "inline int64_t csfc_lcm(int64_t a, int64_t b) { if (!a || !b) return 0; return a / csfc_gcd(a, b) * b; }\n";
	out << "inline int64_t csfc_perm(int64_t n, int64_t k) { if (k < 0 || k > n) return 0; int64_t r = 1; for (int64_t i = 0; i < k; ++i) r *= n - i; return r; }\n";
	out << "inline int64_t csfc_comb(int64_t n, int64_t k) { if (k < 0 || k > n) return 0; if (k > n - k) k = n - k; int64_t r = 1; for (int64_t i = 1; i <= k; ++i) { r *= n - k + i; r /= i; } return r; }\n";
	out << "inline double csfc_factorial(double x) { if (x < 0) return 0; double r = 1; for (int64_t i = 2; i <= (int64_t)x; ++i) r *= i; return r; }\n";
	out << "inline int64_t csfc_xor(int64_t a, int64_t b) { return a ^ b; }\n";
	
	// ===== 正则 =====
	out << "inline bool csfc_match(const std::regex& re, const std::string& s) { return std::regex_search(s, re); }\n";
	out << "inline std::string csfc_find(const std::regex& re, const std::string& s) {\n";
	out << "    std::smatch m; if (std::regex_search(s, m, re)) return m.str(); return \"\";\n";
	out << "}\n";
	out << "inline CSFCArray csfc_findall(const std::regex& re, const std::string& s) {\n";
	out << "    CSFCArray r; std::sregex_iterator it(s.begin(), s.end(), re), end;\n";
	out << "    for (; it != end; ++it) r.push_back((int64_t)it->str().size()); return r;\n";
	out << "}\n";
	out << "inline std::string csfc_replace_regex(const std::regex& re, const std::string& s, const std::string& rep) {\n";
	out << "    return std::regex_replace(s, re, rep);\n";
	out << "}\n";
	out << "inline CSFCArray csfc_split_regex(const std::regex& re, const std::string& s) {\n";
	out << "    CSFCArray r; std::sregex_token_iterator it(s.begin(), s.end(), re, -1), end;\n";
	out << "    for (; it != end; ++it) r.push_back((int64_t)it->str().size()); return r;\n";
	out << "}\n";
	out << "inline std::regex csfc_compile_regex(const std::string& pat, const std::string& flags = \"\") {\n";
	out << "    auto f = std::regex::ECMAScript;\n";
	out << "    if (flags.find('i') != std::string::npos) f |= std::regex::icase;\n";
	out << "    return std::regex(pat, f);\n";
	out << "}\n";
	
	// ===== 格式化 =====
	out << "inline std::string csfc_format(const std::string& fmt) { return fmt; }\n";
	out << "template<typename... Args> std::string csfc_format(const std::string& fmt, Args... args) {\n";
	out << "    std::vector<std::string> vals = { [&]{ std::ostringstream o; o << args; return o.str(); }()... };\n";
	out << "    std::string r; size_t idx = 0, pos = 0, ai = 0;\n";
	out << "    while ((idx = fmt.find('{', pos)) != std::string::npos) {\n";
	out << "        r += fmt.substr(pos, idx - pos);\n";
	out << "        size_t close = fmt.find('}', idx);\n";
	out << "        if (close == std::string::npos) { r += fmt.substr(idx); return r; }\n";
	out << "        std::string key = fmt.substr(idx + 1, close - idx - 1);\n";
	out << "        size_t vi = key.empty() ? ai++ : (size_t)std::stoul(key);\n";
	out << "        if (vi < vals.size()) r += vals[vi];\n";
	out << "        pos = close + 1;\n";
	out << "    }\n";
	out << "    r += fmt.substr(pos); return r;\n";
	out << "}\n";
	
	// ===== 类型转换 =====
	out << "inline int64_t csfc_to_integer(const std::string& s) { try { return std::stoll(s); } catch (...) { return 0; } }\n";
	out << "inline double csfc_to_decimal(const std::string& s) { try { return std::stod(s); } catch (...) { return 0.0; } }\n";
	out << "inline std::string csfc_to_string(int64_t v) { return std::to_string(v); }\n";
	out << "inline std::string csfc_to_string(double v) { std::ostringstream o; o << v; return o.str(); }\n";
	out << "inline std::string csfc_to_string(bool v) { return v ? \"TRUE\" : \"FALSE\"; }\n";
	out << "inline std::string csfc_to_string(const std::string& v) { return v; }\n";
	out << "inline bool csfc_to_bool(const std::string& s) { return s == \"TRUE\" || s == \"true\" || s == \"1\"; }\n";
	
	// ===== 系统与时间 =====
	out << "inline int64_t csfc_now() { using namespace std::chrono; return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count(); }\n";
	out << "inline int64_t csfc_time() { using namespace std::chrono; return duration_cast<seconds>(system_clock::now().time_since_epoch()).count(); }\n";
	out << "inline void csfc_sleep(int64_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }\n";
	out << "inline void csfc_exit(int64_t code) { std::exit((int)code); }\n";
	out << "inline std::string csfc_getenv(const std::string& n) { const char* v = std::getenv(n.c_str()); return v ? v : \"\"; }\n";
	out << "inline bool csfc_setenv(const std::string& n, const std::string& v) {\n";
	out << "#ifdef _WIN32\n    return _putenv_s(n.c_str(), v.c_str()) == 0;\n#else\n    return setenv(n.c_str(), v.c_str(), 1) == 0;\n#endif\n}\n";
	
	// ===== 随机数 =====
	out << "inline std::mt19937_64& csfc_rng() { static std::mt19937_64 g(std::random_device{}()); return g; }\n";
	out << "inline void csfc_seed(int64_t s) { csfc_rng().seed((uint64_t)s); }\n";
	out << "inline double csfc_random() { return std::uniform_real_distribution<double>(0.0, 1.0)(csfc_rng()); }\n";
	out << "inline int64_t csfc_randint(int64_t a, int64_t b) { return std::uniform_int_distribution<int64_t>(a, b)(csfc_rng()); }\n";
	
	// ===== 数组（非模板） =====
	out << "inline CSFCArray csfc_array_new(int64_t n) { return CSFCArray(n); }\n";
	out << "inline int64_t csfc_array_length(const CSFCArray& a) { return a.size(); }\n";
	out << "inline int64_t csfc_array_get(const CSFCArray& a, int64_t i) { return a[i]; }\n";
	out << "inline void csfc_array_set(CSFCArray& a, int64_t i, int64_t v) { a[i] = v; }\n";
	out << "inline void csfc_array_push(CSFCArray& a, int64_t v) { a.push_back(v); }\n";
	out << "inline int64_t csfc_array_pop(CSFCArray& a) { return a.pop_back(); }\n";
	out << "inline void csfc_array_insert(CSFCArray& a, int64_t i, int64_t v) { a.insert(i, v); }\n";
	out << "inline int64_t csfc_array_remove(CSFCArray& a, int64_t i) { return a.remove(i); }\n";
	out << "inline CSFCArray csfc_array_slice(const CSFCArray& a, int64_t s, int64_t l) {\n";
	out << "    CSFCArray r;\n";
	out << "    if (s < 1) s = 1;\n";
	out << "    for (int64_t i = s; i < s + l && i <= a.size(); ++i) r.push_back(a[i]);\n";
	out << "    return r;\n";
	out << "}\n";
	out << "\n";
	//阿巴阿巴
	out << R"eos(struct CSFCFile {
std::fstream fs;
bool open(const std::string& path, const std::string& mode) {
std::ios::openmode m = std::ios::in;
if (mode == "w") m = std::ios::out | std::ios::trunc;
else if (mode == "a") m = std::ios::out | std::ios::app;
else if (mode == "r+") m = std::ios::in | std::ios::out;
else if (mode == "w+") m = std::ios::in | std::ios::out | std::ios::trunc;
else if (mode == "a+") m = std::ios::in | std::ios::out | std::ios::app;
fs.open(path, m);
return fs.is_open();
}
std::string readAll() {
return std::string((std::istreambuf_iterator<char>(fs)), std::istreambuf_iterator<char>());
}
std::string readLine() {
std::string s; std::getline(fs, s); return s;
}
bool eof() { return fs.eof(); }
void write(const std::string& s) { fs << s; }
void close() { fs.close(); }
};
inline CSFCFile csfc_file_open(const std::string& path, const std::string& mode) {
CSFCFile f; f.open(path, mode); return f;
}

)eos";
	// 生成声明
	for (auto& d : prog.decls)
		if (d->kind == Stmt::Kind::StructDecl) genStruct(d);
	for (auto& d : prog.decls)
		if (d->kind == Stmt::Kind::FunctionDecl) genFunction(d);
	for (auto& d : prog.decls)
		if (d->kind != Stmt::Kind::FunctionDecl &&
			d->kind != Stmt::Kind::StructDecl &&
			d->kind != Stmt::Kind::OperatorDecl)
			genStmt(d);
	
	std::ofstream f(outputPath, std::ios::out | std::ios::trunc);
	if (!f.is_open()) return false;
	f << out.str();
	f.close();
	return true;
}
