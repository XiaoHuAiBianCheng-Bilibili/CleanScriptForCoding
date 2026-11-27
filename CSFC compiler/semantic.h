#pragma once

#include "ast.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <functional>

// ============================================================
// CSFC 语义分析 —— 完整版，无简化
// ============================================================

struct SemType {
	enum class Kind {
		Bool, Integer, Decimal, Character,
		String, Str, Text, UTF8, UTF16, UTF32, ASCII_Str,
		Regex, FormatString,
		Array, Ptr, Struct, Void, Auto, Unknown
	} kind = Kind::Unknown;
	
	std::string name;                // 结构体名 / 原始类型名
	std::shared_ptr<SemType> elem;   // Array 元素 / Ptr 目标
	long long maxLen = -1;           // Str/Text 的 Max，-1 表示未指定
	long long minLen = 0;            // Str/Text 的 Min
	std::string encoding;            // Text/String 的编码，如 "UTF8"
	
	bool isNumeric() const {
		return kind == Kind::Integer || kind == Kind::Decimal;
	}
	bool isText() const {
		return kind == Kind::String || kind == Kind::Str ||
		kind == Kind::Text || kind == Kind::UTF8 ||
		kind == Kind::UTF16 || kind == Kind::UTF32 ||
		kind == Kind::ASCII_Str;
	}
	bool isIntegral() const { return kind == Kind::Integer; }
	bool isBool() const { return kind == Kind::Bool; }
	bool isUnknown() const { return kind == Kind::Unknown; }
	bool isVoid() const { return kind == Kind::Void; }
	bool isAuto() const { return kind == Kind::Auto; }
};

struct Symbol {
	enum class Kind { Var, Const, Func, Struct, Param, Operator } kind = Kind::Var;
	std::string name;
	SemType type;
	bool initialized = false;
	size_t line = 0, column = 0;
	
	// 函数
	std::vector<SemType> paramTypes;
	std::vector<bool> paramHasDefault;
	SemType returnType;
	bool noReturnType = false;
	bool variadic = false;
	
	// OPERATOR
	std::string targetFunc;
};

class Scope {
public:
	explicit Scope(Scope* parent = nullptr) : parent(parent) {}
	bool declare(const Symbol& s) {
		if (symbols.count(s.name)) return false;
		symbols[s.name] = s;
		return true;
	}
	Symbol* lookup(const std::string& name) {
		auto it = symbols.find(name);
		if (it != symbols.end()) return &it->second;
		return parent ? parent->lookup(name) : nullptr;
	}
	Scope* parent;
	std::unordered_map<std::string, Symbol> symbols;
};

class SemanticAnalyzer {
private:
	std::vector<std::string> errors;
	std::vector<std::string> warnings;
	
	Scope* current = nullptr;
	std::unique_ptr<Scope> globalScope;
	std::unordered_map<std::string, SemType> structTypes;
	std::unordered_map<std::string, std::unordered_map<std::string, SemType>> structFields;
	std::unordered_map<std::string, Symbol> operatorSuffixes;
	// 标准库函数表
	struct StdFunc {
		std::vector<SemType> params;
		SemType ret;
		bool variadic = false;
	};
	std::unordered_map<std::string, StdFunc> stdlib;
	
	// 函数上下文
	SemType currentFunctionReturn;
	bool currentFunctionNoReturn = false;
	int loopDepth = 0;
	
	// ---------- 诊断 ----------
	void error(const std::string& msg, size_t line, size_t col) {
		errors.push_back("(Line " + std::to_string(line) + ", Col " +
						 std::to_string(col) + ") " + msg);
	}
	void warning(const std::string& msg, size_t line, size_t col) {
		warnings.push_back("(Line " + std::to_string(line) + ", Col " +
						   std::to_string(col) + ") " + msg);
	}
	
	// ---------- 作用域 ----------
	void enterScope() { current = new Scope(current); }
	void exitScope()  { Scope* p = current->parent; delete current; current = p; }
	
	// ---------- 类型 ----------
	SemType resolveType(const std::shared_ptr<TypeExpr>& t);
	bool typeEquals(const SemType& a, const SemType& b);
	bool canImplicitConvert(const SemType& from, const SemType& to);
	bool isConstantExpr(const ExprPtr& e);
	long long parseConstantInt(const std::string& s, bool& ok);
	
	// ---------- 表达式 ----------
	SemType checkExpr(const ExprPtr& e);
	SemType checkCallExpr(const ExprPtr& e);
	SemType checkBinaryExpr(const ExprPtr& e);
	SemType checkUnaryExpr(const ExprPtr& e);
	SemType checkMemberExpr(const ExprPtr& e);
	SemType checkIndexExpr(const ExprPtr& e);
	SemType checkCastExpr(const ExprPtr& e);
	
	// ---------- 语句 ----------
	void checkStmt(const StmtPtr& s);
	void checkBlock(const std::vector<StmtPtr>& body);
	void checkVarDecl(const StmtPtr& s);
	void checkConstDecl(const StmtPtr& s);
	void checkAssign(const StmtPtr& s);
	void checkCallStmt(const StmtPtr& s);
	void checkReturn(const StmtPtr& s);
	void checkIf(const StmtPtr& s);
	void checkWhile(const StmtPtr& s);
	void checkFor(const StmtPtr& s);
	void checkBreakContinue(const StmtPtr& s);
	void checkFunction(const StmtPtr& fn);
	void checkStruct(const StmtPtr& st);
	void checkTry(const StmtPtr& s);
	void checkThrow(const StmtPtr& s);
	void checkImport(const StmtPtr& s);
	void checkOperator(const StmtPtr& op);
	void checkMainSignature(const StmtPtr& fn);
	SemType checkLValue(const ExprPtr& e);
	// ---------- 初始化 ----------
	void initBuiltinConstants();
	void initStdlib();
public:
	void analyze(const Program& prog);
	
	const std::vector<std::string>& getErrors() const { return errors; }
	const std::vector<std::string>& getWarnings() const { return warnings; }
};
/////////----------------实现-------------------//////////
#include <cctype>
#include <algorithm>
#include <sstream>
#include <climits>
#include <stdexcept>
// ============================================================
// 初始化
// ============================================================

void SemanticAnalyzer::initBuiltinConstants()
{
	struct ConstDef { const char* name; SemType::Kind kind; };
	static const ConstDef defs[] = {
		{"INT8_MAX", SemType::Kind::Integer}, {"INT16_MAX", SemType::Kind::Integer},
		{"INT32_MAX", SemType::Kind::Integer}, {"INT64_MAX", SemType::Kind::Integer},
		{"INT128_MAX", SemType::Kind::Integer}, {"INT256_MAX", SemType::Kind::Integer},
		{"INT512_MAX", SemType::Kind::Integer},
		{"INT8_MIN", SemType::Kind::Integer}, {"INT16_MIN", SemType::Kind::Integer},
		{"INT32_MIN", SemType::Kind::Integer}, {"INT64_MIN", SemType::Kind::Integer},
		{"INT128_MIN", SemType::Kind::Integer}, {"INT256_MIN", SemType::Kind::Integer},
		{"INT512_MIN", SemType::Kind::Integer},
		{"UINT8_MAX", SemType::Kind::Integer}, {"UINT16_MAX", SemType::Kind::Integer},
		{"UINT32_MAX", SemType::Kind::Integer}, {"UINT64_MAX", SemType::Kind::Integer},
		{"UINT128_MAX", SemType::Kind::Integer}, {"UINT256_MAX", SemType::Kind::Integer},
		{"UINT512_MAX", SemType::Kind::Integer},
		{"TEXT_MAX", SemType::Kind::Integer}, {"STR_MAX", SemType::Kind::Integer},
		{"SIZE_MAX", SemType::Kind::Integer}, {"SSIZE_MAX", SemType::Kind::Integer},
		{"PTRDIFF_MAX", SemType::Kind::Integer}, {"PTRDIFF_MIN", SemType::Kind::Integer},
		{"CHAR_MAX", SemType::Kind::Integer}, {"CHAR_MIN", SemType::Kind::Integer},
		{"UCHAR_MAX", SemType::Kind::Integer},
		{"ASCII_MAX", SemType::Kind::Integer}, {"ASCII_MIN", SemType::Kind::Integer},
		{"UTF8_MAX_BYTES", SemType::Kind::Integer},
		{"UTF16_MAX_CODE_UNITS", SemType::Kind::Integer},
		{"UNICODE_MAX", SemType::Kind::Integer},
		{"FLT_MAX", SemType::Kind::Decimal}, {"FLT_MIN", SemType::Kind::Decimal},
		{"DBL_MAX", SemType::Kind::Decimal}, {"DBL_MIN", SemType::Kind::Decimal},
		{"LDBL_MAX", SemType::Kind::Decimal}, {"LDBL_MIN", SemType::Kind::Decimal},
		{"FLT_EPSILON", SemType::Kind::Decimal}, {"DBL_EPSILON", SemType::Kind::Decimal},
		{"INFINITY", SemType::Kind::Decimal}, {"NAN", SemType::Kind::Decimal},
		{"PI", SemType::Kind::Decimal}, {"E", SemType::Kind::Decimal},
		{"TAU", SemType::Kind::Decimal}, {"PHI", SemType::Kind::Decimal},
		{"SQRT2", SemType::Kind::Decimal}, {"SQRT3", SemType::Kind::Decimal},
		{"LN2", SemType::Kind::Decimal}, {"LN10", SemType::Kind::Decimal},
		{"LOG2E", SemType::Kind::Decimal}, {"LOG10E", SemType::Kind::Decimal},
	};
	for (const auto& d : defs) {
		Symbol sym;
		sym.kind = Symbol::Kind::Const;
		sym.name = d.name;
		sym.type.kind = d.kind;
		sym.initialized = true;
		globalScope->declare(sym);
	}
}

void SemanticAnalyzer::initStdlib()
{
	auto K = [](SemType::Kind k) { SemType t; t.kind = k; return t; };
	auto V = [&](std::vector<SemType> ps, SemType ret, bool variadic = false) {
		StdFunc f; f.params = std::move(ps); f.ret = ret; f.variadic = variadic;
		return f;
	};
	
	stdlib["INPUT"]  = V({K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["PRINT"]  = V({K(SemType::Kind::String), K(SemType::Kind::String),
		K(SemType::Kind::String), K(SemType::Kind::Integer)},
		K(SemType::Kind::Void));
	stdlib["PRINTLN"] = V({K(SemType::Kind::String)}, K(SemType::Kind::Void));
	stdlib["EPRINT"] = V({K(SemType::Kind::String)}, K(SemType::Kind::Void));
	
	stdlib["CONCAT"]  = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["LENGTH"]  = V({K(SemType::Kind::String)}, K(SemType::Kind::Integer));
	stdlib["SUBSTR"]  = V({K(SemType::Kind::String), K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::String));
	stdlib["INDEXOF"] = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Integer));
	stdlib["CONTAINS"] = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Bool));
	stdlib["STARTSWITH"] = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Bool));
	stdlib["ENDSWITH"] = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Bool));
	stdlib["REPLACE"] = V({K(SemType::Kind::String), K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["SPLIT"]   = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Array));
	stdlib["TRIM"]    = V({K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["UPPER"]   = V({K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["LOWER"]   = V({K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["TO_CHAR_ARRAY"] = V({K(SemType::Kind::String)}, K(SemType::Kind::Array));
	
	stdlib["ABS"]       = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["SQRT"]      = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["POW"]       = V({K(SemType::Kind::Decimal), K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["ROUND"]     = V({K(SemType::Kind::Decimal), K(SemType::Kind::Integer)}, K(SemType::Kind::Decimal));
	stdlib["FLOOR"]     = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Integer));
	stdlib["CEIL"]      = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Integer));
	stdlib["TRUNC"]     = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Integer));
	stdlib["MIN"]       = V({K(SemType::Kind::Decimal), K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["MAX"]       = V({K(SemType::Kind::Decimal), K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["CLAMP"]     = V({K(SemType::Kind::Decimal), K(SemType::Kind::Decimal), K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["GCD"]       = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	stdlib["LCM"]       = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	stdlib["PERM"]      = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	stdlib["COMB"]      = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	stdlib["FACTORIAL"] = V({K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["DMOD"]      = V({K(SemType::Kind::Decimal), K(SemType::Kind::Decimal)}, K(SemType::Kind::Decimal));
	stdlib["XOR"]       = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	
	stdlib["MATCH"]         = V({K(SemType::Kind::Regex), K(SemType::Kind::String)}, K(SemType::Kind::Bool));
	stdlib["FIND"]          = V({K(SemType::Kind::Regex), K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["FINDALL"]       = V({K(SemType::Kind::Regex), K(SemType::Kind::String)}, K(SemType::Kind::Array));
	stdlib["REPLACE_REGEX"] = V({K(SemType::Kind::Regex), K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["SPLIT_REGEX"]   = V({K(SemType::Kind::Regex), K(SemType::Kind::String)}, K(SemType::Kind::Array));
	stdlib["COMPILE_REGEX"] = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Regex));
	
	stdlib["FORMAT"] = V({K(SemType::Kind::FormatString)}, K(SemType::Kind::String), true);
	stdlib["FORMAT_STRING"] = V({K(SemType::Kind::String)}, K(SemType::Kind::String), true);
	
	stdlib["TO_INTEGER"] = V({K(SemType::Kind::Unknown)}, K(SemType::Kind::Integer));
	stdlib["TO_DECIMAL"] = V({K(SemType::Kind::Unknown)}, K(SemType::Kind::Decimal));
	stdlib["TO_STRING"]  = V({K(SemType::Kind::Unknown)}, K(SemType::Kind::String));
	stdlib["TO_BOOL"]    = V({K(SemType::Kind::Unknown)}, K(SemType::Kind::Bool));
	stdlib["CAST"]       = V({K(SemType::Kind::Unknown), K(SemType::Kind::Unknown)}, K(SemType::Kind::Unknown));
	
	stdlib["NOW"]     = V({}, K(SemType::Kind::Integer));
	stdlib["TIME"]    = V({}, K(SemType::Kind::Integer));
	stdlib["SLEEP"]   = V({K(SemType::Kind::Integer)}, K(SemType::Kind::Void));
	stdlib["EXIT"]    = V({K(SemType::Kind::Integer)}, K(SemType::Kind::Void));
	stdlib["GETENV"]  = V({K(SemType::Kind::String)}, K(SemType::Kind::String));
	stdlib["SETENV"]  = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Bool));
	
	stdlib["RANDOM"]  = V({}, K(SemType::Kind::Decimal));
	stdlib["RANDINT"] = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Integer));
	stdlib["SEED"]    = V({K(SemType::Kind::Integer)}, K(SemType::Kind::Void));
	
	{
		SemType arr;
		arr.kind = SemType::Kind::Array;
		arr.elem = std::make_shared<SemType>(K(SemType::Kind::Unknown));
		
		stdlib["ARRAY_NEW"]    = V({K(SemType::Kind::Integer)}, arr);
		stdlib["ARRAY_LENGTH"] = V({arr}, K(SemType::Kind::Integer));
		stdlib["ARRAY_GET"]    = V({arr, K(SemType::Kind::Integer)}, K(SemType::Kind::Unknown));
		stdlib["ARRAY_SET"]    = V({arr, K(SemType::Kind::Integer), K(SemType::Kind::Unknown)}, K(SemType::Kind::Void));
		stdlib["ARRAY_PUSH"]   = V({arr, K(SemType::Kind::Unknown)}, K(SemType::Kind::Void));
		stdlib["ARRAY_POP"]    = V({arr}, K(SemType::Kind::Unknown));
		stdlib["ARRAY_INSERT"] = V({arr, K(SemType::Kind::Integer), K(SemType::Kind::Unknown)}, K(SemType::Kind::Void));
		stdlib["ARRAY_REMOVE"] = V({arr, K(SemType::Kind::Integer)}, K(SemType::Kind::Unknown));
		stdlib["ARRAY_SLICE"]  = V({arr, K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, arr);
	}
	stdlib["FILE.open"]      = V({K(SemType::Kind::String), K(SemType::Kind::String)}, K(SemType::Kind::Unknown));
	stdlib["FILE.close"]     = V({}, K(SemType::Kind::Void));
	stdlib["FILE.read"]      = V({K(SemType::Kind::Integer)}, K(SemType::Kind::String));
	stdlib["FILE.readAll"]   = V({}, K(SemType::Kind::String));
	stdlib["FILE.readLine"]  = V({}, K(SemType::Kind::String));
	stdlib["FILE.write"]     = V({K(SemType::Kind::String)}, K(SemType::Kind::Integer));
	stdlib["FILE.writeLine"] = V({K(SemType::Kind::String)}, K(SemType::Kind::Integer));
	stdlib["FILE.flush"]     = V({}, K(SemType::Kind::Void));
	stdlib["FILE.seek"]      = V({K(SemType::Kind::Integer), K(SemType::Kind::Integer)}, K(SemType::Kind::Void));
	stdlib["FILE.tell"]      = V({}, K(SemType::Kind::Integer));
	stdlib["FILE.size"]      = V({}, K(SemType::Kind::Integer));
	stdlib["FILE.eof"]       = V({}, K(SemType::Kind::Bool));
}

// ============================================================
// 类型解析
// ============================================================

long long SemanticAnalyzer::parseConstantInt(const std::string& s, bool& ok)
{
	ok = false;
	if (s.empty()) return 0;
	
	static const std::unordered_map<std::string, long long> known = {
		{"INT8_MAX", 127LL}, {"INT16_MAX", 32767LL}, {"INT32_MAX", 2147483647LL},
		{"INT64_MAX", 9223372036854775807LL},
		{"INT8_MIN", -128LL}, {"INT16_MIN", -32768LL},
		{"INT32_MIN", -2147483648LL}, {"INT64_MIN", (-9223372036854775807LL - 1)},
		{"UINT8_MAX", 255LL}, {"UINT16_MAX", 65535LL},
		{"UINT32_MAX", 4294967295LL}, {"UINT64_MAX", 18446744073709551615ULL},
		{"TEXT_MAX", 2147483647LL}, {"STR_MAX", 2147483647LL},
		{"SIZE_MAX", 18446744073709551615ULL},
		{"ASCII_MAX", 127LL}, {"ASCII_MIN", 0LL},
		{"UNICODE_MAX", 0x10FFFFLL},
	};
	auto it = known.find(s);
	if (it != known.end()) { ok = true; return it->second; }
	
	try {
		size_t idx = 0;
		long long v = std::stoll(s, &idx, 0);
		if (idx == s.size()) { ok = true; return v; }
	} catch (...) {}
	return 0;
}

SemType SemanticAnalyzer::resolveType(const std::shared_ptr<TypeExpr>& t)
{
	SemType st;
	if (!t) return st;
	
	// 先处理 ARRAY / PTR 修饰
	if (t->modifier == "ARRAY") {
		auto inner = std::make_shared<TypeExpr>(*t);
		inner->modifier.clear();
		SemType elem = resolveType(inner);
		SemType arr;
		arr.kind = SemType::Kind::Array;
		arr.elem = std::make_shared<SemType>(elem);
		return arr;
	}
	if (t->modifier == "PTR") {
		auto inner = std::make_shared<TypeExpr>(*t);
		inner->modifier.clear();
		SemType elem = resolveType(inner);
		SemType ptr;
		ptr.kind = SemType::Kind::Ptr;
		ptr.elem = std::make_shared<SemType>(elem);
		return ptr;
	}
	
	// 再处理基础类型
	const std::string& n = t->name;
	if (n == "Bool")        { st.kind = SemType::Kind::Bool; return st; }
	if (n == "Integer")     { st.kind = SemType::Kind::Integer; return st; }
	if (n == "Decimal")     { st.kind = SemType::Kind::Decimal; return st; }
	if (n == "Character" || n == "Char") { st.kind = SemType::Kind::Character; return st; }
	if (n == "String")      { st.kind = SemType::Kind::String; return st; }
	if (n == "Str")         { st.kind = SemType::Kind::Str; return st; }
	if (n == "Text")        { st.kind = SemType::Kind::Text; return st; }
	if (n == "UTF8")        { st.kind = SemType::Kind::UTF8; return st; }
	if (n == "UTF16")       { st.kind = SemType::Kind::UTF16; return st; }
	if (n == "UTF32")       { st.kind = SemType::Kind::UTF32; return st; }
	if (n == "ASCII_Str")   { st.kind = SemType::Kind::ASCII_Str; return st; }
	if (n == "Regex")       { st.kind = SemType::Kind::Regex; return st; }
	if (n == "FormatString"){ st.kind = SemType::Kind::FormatString; return st; }
	if (n == "NO_RETURN_TYPE") { st.kind = SemType::Kind::Void; return st; }
	if (n == "Auto")        { st.kind = SemType::Kind::Auto; return st; }
	if (n == "FILE") { st.kind = SemType::Kind::Unknown; st.name = "FILE"; return st; }
	auto it = structTypes.find(n);
	if (it != structTypes.end()) {
		st = it->second;
	} else {
		st.kind = SemType::Kind::Unknown;
		st.name = n;
	}
	
	// 处理 <Max, Min, Encoding>
	for (const auto& arg : t->args) {
		auto eq = arg.find('=');
		if (eq == std::string::npos) continue;
		std::string key = arg.substr(0, eq);
		std::string val = arg.substr(eq + 1);
		auto trim = [](std::string& s) {
			while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
			while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
		};
		trim(key); trim(val);
		if (key == "Max") { bool ok = false; long long v = parseConstantInt(val, ok); if (ok) st.maxLen = v; }
		else if (key == "Min") { bool ok = false; long long v = parseConstantInt(val, ok); if (ok) st.minLen = v; }
		else if (key == "Encoding") st.encoding = val;
	}
	
	return st;
}
bool SemanticAnalyzer::typeEquals(const SemType& a, const SemType& b)
{
	if (a.kind != b.kind) return false;
	switch (a.kind) {
	case SemType::Kind::Struct:
		return a.name == b.name;
	case SemType::Kind::Array:
	case SemType::Kind::Ptr:
		if (!a.elem || !b.elem) return false;
		return typeEquals(*a.elem, *b.elem);
	case SemType::Kind::Str:
	case SemType::Kind::Text:
		return a.maxLen == b.maxLen && a.minLen == b.minLen &&
		a.encoding == b.encoding;
	default:
		return true;
	}
}

bool SemanticAnalyzer::canImplicitConvert(const SemType& from, const SemType& to)
{
	if (typeEquals(from, to)) return true;
	if (from.isUnknown() || to.isUnknown()) return true;
	
	if (from.kind == SemType::Kind::Array && to.kind == SemType::Kind::Array) {
		if (!from.elem || !to.elem) return true;
		return canImplicitConvert(*from.elem, *to.elem);
	}
	if (from.kind == SemType::Kind::Ptr && to.kind == SemType::Kind::Ptr) {
		if (!from.elem || !to.elem) return true;
		return canImplicitConvert(*from.elem, *to.elem);
	}
	
	if (from.kind == SemType::Kind::String && to.kind == SemType::Kind::UTF8) return true;
	if (from.kind == SemType::Kind::UTF8 && to.kind == SemType::Kind::String) return true;
	if (from.kind == SemType::Kind::Str && to.kind == SemType::Kind::String) return true;
	if (from.kind == SemType::Kind::String && to.kind == SemType::Kind::Str) return true;
	
	return false;
}
bool SemanticAnalyzer::isConstantExpr(const ExprPtr& e)
{
	if (!e) return false;
	switch (e->kind) {
	case Expr::Kind::IntegerLiteral:
	case Expr::Kind::HexLiteral:
	case Expr::Kind::BinaryLiteral:
	case Expr::Kind::DecimalLiteral:
	case Expr::Kind::StringLiteral:
	case Expr::Kind::CharacterLiteral:
	case Expr::Kind::BoolLiteral:
	case Expr::Kind::NullLiteral:
		return true;
		case Expr::Kind::Identifier: {
			Symbol* sym = current->lookup(e->value);
			return sym && sym->kind == Symbol::Kind::Const;
		}
	case Expr::Kind::Binary:
		return isConstantExpr(e->children[0]) && isConstantExpr(e->children[1]);
	case Expr::Kind::Unary:
		return isConstantExpr(e->children[0]);
	default:
		return false;
	}
}

// ============================================================
// 表达式检查
// ============================================================

SemType SemanticAnalyzer::checkExpr(const ExprPtr& e)
{
	SemType ty;
	if (!e) return ty;
	
	switch (e->kind) {
	case Expr::Kind::IntegerLiteral:
	case Expr::Kind::HexLiteral:
	case Expr::Kind::BinaryLiteral:
		ty.kind = SemType::Kind::Integer; return ty;
	case Expr::Kind::DecimalLiteral:
		ty.kind = SemType::Kind::Decimal; return ty;
	case Expr::Kind::StringLiteral:
		ty.kind = SemType::Kind::String; return ty;
	case Expr::Kind::CharacterLiteral:
		ty.kind = SemType::Kind::Character; return ty;
	case Expr::Kind::BoolLiteral:
		ty.kind = SemType::Kind::Bool; return ty;
	case Expr::Kind::NullLiteral:
		ty.kind = SemType::Kind::Unknown; return ty;
		
		case Expr::Kind::Identifier: {
			Symbol* sym = current->lookup(e->value);
			if (!sym) {
				error("undeclared identifier '" + e->value + "'", e->line, e->column);
				return ty;
			}
			if (sym->kind == Symbol::Kind::Var && !sym->initialized)
				warning("reading uninitialized variable '" + e->value + "'",
						e->line, e->column);
			return sym->type;
		}
		
		case Expr::Kind::Binary:   return checkBinaryExpr(e);
		case Expr::Kind::Unary:    return checkUnaryExpr(e);
		case Expr::Kind::Call:     return checkCallExpr(e);
		case Expr::Kind::Member:   return checkMemberExpr(e);
		case Expr::Kind::Index:    return checkIndexExpr(e);
		case Expr::Kind::Cast:     return checkCastExpr(e);
		
	default:
		return ty;
	}
}

SemType SemanticAnalyzer::checkBinaryExpr(const ExprPtr& e)
{
	SemType ty;
	SemType l = checkExpr(e->children[0]);
	SemType r = checkExpr(e->children[1]);
	const std::string& op = e->value;
	
	auto oit = operatorSuffixes.find(op);
	if (oit != operatorSuffixes.end()) {
		const Symbol& o = oit->second;
		if (o.paramTypes.size() != 2) {
			error("operator '" + op + "' bound to function with " +
				  std::to_string(o.paramTypes.size()) + " parameters, expected 2",
				  e->line, e->column);
			return ty;
		}
		if (!canImplicitConvert(l, o.paramTypes[0]) && !l.isUnknown())
			error("left operand type mismatch for operator '" + op + "'",
				  e->line, e->column);
		if (!canImplicitConvert(r, o.paramTypes[1]) && !r.isUnknown())
			error("right operand type mismatch for operator '" + op + "'",
				  e->line, e->column);
		return o.returnType;
	}
	
	if (op == "&&" || op == "||") {
		if (!l.isBool() || !r.isBool())
			error("logical operator '" + op + "' requires Bool operands",
				  e->line, e->column);
		ty.kind = SemType::Kind::Bool; return ty;
	}
	
	if (op == "==" || op == "!=" || op == "<" || op == "<=" ||
		op == ">" || op == ">=") {
		bool compatible = typeEquals(l, r);
		if (!compatible) {
			if ((l.isIntegral() && r.kind == SemType::Kind::Decimal) ||
				(l.kind == SemType::Kind::Decimal && r.isIntegral()))
				compatible = true;
			if (l.isText() && r.isText()) compatible = true;
		}
		if (!compatible && !l.isUnknown() && !r.isUnknown())
			error("cannot compare different types with '" + op + "'",
				  e->line, e->column);
		ty.kind = SemType::Kind::Bool; return ty;
	}
	
	if (op == "&" || op == "|" || op == "<<" || op == ">>" || op == ">>>") {
		if (!l.isIntegral() || !r.isIntegral())
			error("bitwise operator '" + op + "' requires Integer operands",
				  e->line, e->column);
		ty.kind = SemType::Kind::Integer; return ty;
	}
	
	if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%" || op == "^") {
		if (!l.isNumeric() || !r.isNumeric()) {
			error("arithmetic operator '" + op + "' requires numeric operands",
				  e->line, e->column);
			return ty;
		}
		if (l.kind != r.kind) {
			error("cannot mix Integer and Decimal in '" + op +
				  "' without explicit cast", e->line, e->column);
			return ty;
		}
		if (op == "%" && !l.isIntegral()) {
			error("'%' only applies to Integer; use DMOD for Decimal",
				  e->line, e->column);
			return ty;
		}
		ty.kind = l.kind;
		return ty;
	}
	
	return ty;
}

SemType SemanticAnalyzer::checkUnaryExpr(const ExprPtr& e)
{
	SemType ty;
	
	// ADDR 特殊处理：不触发“读取未初始化”警告
	if (e->value == "ADDR") {
		auto& child = e->children[0];
		if (child->kind != Expr::Kind::Identifier &&
			child->kind != Expr::Kind::Member &&
			child->kind != Expr::Kind::Index)
			error("ADDR requires an lvalue", e->line, e->column);
		SemType target = checkLValue(child);
		ty.kind = SemType::Kind::Ptr;
		ty.elem = std::make_shared<SemType>(target);
		return ty;
	}
	
	SemType operand = checkExpr(e->children[0]);
	
	if (e->value == "!") {
		if (!operand.isBool())
			error("'!' requires Bool operand", e->line, e->column);
		ty.kind = SemType::Kind::Bool;
	} else if (e->value == "~") {
		if (!operand.isIntegral())
			error("'~' requires Integer operand", e->line, e->column);
		ty.kind = SemType::Kind::Integer;
	} else if (e->value == "-" || e->value == "+") {
		if (!operand.isNumeric())
			error("unary '" + e->value + "' requires numeric operand", e->line, e->column);
		ty = operand;
	} else if (e->value == "PTR_TO") {
		if (operand.kind != SemType::Kind::Ptr)
			error("PTR_TO requires pointer operand", e->line, e->column);
		else if (operand.elem)
			ty = *operand.elem;
	}
	return ty;
}

SemType SemanticAnalyzer::checkCallExpr(const ExprPtr& e)
{
	SemType ty;
	const std::string& name = e->value;
	
	if (name == "ALLOC") {
		if (e->children.size() == 1) {
			auto& c = e->children[0];
			if (c->kind == Expr::Kind::Identifier) {
				auto texpr = std::make_shared<TypeExpr>();
				texpr->name = c->value;
				SemType t = resolveType(texpr);
				if (t.kind != SemType::Kind::Unknown) {
					ty.kind = SemType::Kind::Ptr;
					ty.elem = std::make_shared<SemType>(t);
					return ty;
				}
			}
			SemType n = checkExpr(c);
			if (!n.isIntegral() && !n.isUnknown())
				error("ALLOC size must be Integer", e->line, e->column);
		}
		ty.kind = SemType::Kind::Ptr;
		return ty;
	}
	if (name == "FREE") {
		if (e->children.size() != 1) {
			error("FREE expects exactly 1 argument", e->line, e->column);
		} else {
			SemType p = checkExpr(e->children[0]);
			if (p.kind != SemType::Kind::Ptr && !p.isUnknown())
				error("FREE requires pointer argument", e->line, e->column);
		}
		ty.kind = SemType::Kind::Void;
		return ty;
	}
	if (name == "REALLOC") {
		if (e->children.size() != 2) {
			error("REALLOC expects 2 arguments", e->line, e->column);
		} else {
			SemType p = checkExpr(e->children[0]);
			SemType n = checkExpr(e->children[1]);
			if (p.kind != SemType::Kind::Ptr && !p.isUnknown())
				error("REALLOC first argument must be pointer", e->line, e->column);
			if (!n.isIntegral() && !n.isUnknown())
				error("REALLOC size must be Integer", e->line, e->column);
		}
		ty.kind = SemType::Kind::Ptr;
		return ty;
	}
	
	// 先查 FILE.xxx（对象方法调用）
	auto dot = name.find('.');
	if (dot != std::string::npos) {
		std::string objName = name.substr(0, dot);
		std::string method = name.substr(dot + 1);
		Symbol* obj = current->lookup(objName);
		if (obj && obj->type.name == "FILE") {
			auto fsit = stdlib.find("FILE." + method);
			if (fsit != stdlib.end()) {
				const StdFunc& f = fsit->second;
				size_t start = 1;
				if (e->children.size() > start &&
					e->children[0]->kind == Expr::Kind::Identifier &&
					e->children[0]->value == objName)
					start = 1;
				else
					start = 0;
				size_t realN = e->children.size() - start;
				if (!f.variadic) {
					if (realN < f.params.size())
						error("method '" + name + "' expects " + std::to_string(f.params.size()) +
							  " argument(s), got " + std::to_string(realN), e->line, e->column);
				}
				for (size_t i = start; i < e->children.size() && i - start < f.params.size(); ++i) {
					SemType at = checkExpr(e->children[i]);
					if (!canImplicitConvert(at, f.params[i - start]) && !at.isUnknown())
						error("argument " + std::to_string(i - start + 1) + " of '" + name +
							  "' has incompatible type", e->line, e->column);
				}
				return f.ret;
			}
		}
	}
	
	auto sit = stdlib.find(name);
	if (sit != stdlib.end()) {
		const StdFunc& f = sit->second;
		size_t actual = e->children.size();
		size_t start = 0;
		if (actual > 0 && e->children[0]->kind == Expr::Kind::Identifier &&
			e->children[0]->value == name)
			start = 1;
		size_t realN = actual - start;
		
		if (!f.variadic) {
			size_t minN = f.params.size();
			if (name == "PRINT") minN = 1;
			if (name == "INPUT") minN = 0;
			if (realN < minN || realN > f.params.size())
				error("function '" + name + "' expects " + std::to_string(f.params.size()) +
					  " argument(s), got " + std::to_string(realN), e->line, e->column);
		}
		for (size_t i = start; i < actual && i - start < f.params.size(); ++i) {
			SemType at = checkExpr(e->children[i]);
			if (!canImplicitConvert(at, f.params[i - start]) && !at.isUnknown())
				error("argument " + std::to_string(i - start + 1) + " of '" + name +
					  "' has incompatible type", e->line, e->column);
		}
		return f.ret;
	}
	
	Symbol* fn = current->lookup(name);
	if (!fn || fn->kind != Symbol::Kind::Func) {
		error("call to undeclared function '" + name + "'", e->line, e->column);
		return ty;
	}
	size_t start = 0;
	if (!e->children.empty() && e->children[0]->kind == Expr::Kind::Identifier &&
		e->children[0]->value == name)
		start = 1;
	size_t realN = e->children.size() - start;
	
	if (!fn->variadic) {
		size_t required = fn->paramTypes.size();
		for (size_t i = 0; i < fn->paramHasDefault.size(); ++i)
			if (fn->paramHasDefault[i]) { required = i; break; }
		if (realN < required || realN > fn->paramTypes.size())
			error("function '" + name + "' expects " + std::to_string(required) + ".." +
				  std::to_string(fn->paramTypes.size()) + " argument(s), got " +
				  std::to_string(realN), e->line, e->column);
	}
	for (size_t i = start; i < e->children.size() && i - start < fn->paramTypes.size(); ++i) {
		SemType at = checkExpr(e->children[i]);
		if (!canImplicitConvert(at, fn->paramTypes[i - start]) && !at.isUnknown())
			error("argument " + std::to_string(i - start + 1) + " of '" + name +
				  "' has incompatible type", e->line, e->column);
	}
	return fn->returnType;
}

SemType SemanticAnalyzer::checkMemberExpr(const ExprPtr& e)
{
	SemType ty;
	SemType base = checkExpr(e->children[0]);
	
	if (base.kind == SemType::Kind::Struct) {
		auto it = structFields.find(base.name);
		if (it != structFields.end()) {
			auto fit = it->second.find(e->value);
			if (fit != it->second.end()) return fit->second;
		}
		error("struct '" + base.name + "' has no field '" + e->value + "'",
			  e->line, e->column);
		return ty;
	}
	if (base.kind == SemType::Kind::Ptr && base.elem &&
		base.elem->kind == SemType::Kind::Struct) {
		auto it = structFields.find(base.elem->name);
		if (it != structFields.end()) {
			auto fit = it->second.find(e->value);
			if (fit != it->second.end()) return fit->second;
		}
		error("struct '" + base.elem->name + "' has no field '" + e->value + "'",
			  e->line, e->column);
		return ty;
	}
	error("member access on non-struct type", e->line, e->column);
	return ty;
}

SemType SemanticAnalyzer::checkIndexExpr(const ExprPtr& e)
{
	SemType ty;
	SemType base = checkExpr(e->children[0]);
	SemType idx = checkExpr(e->children[1]);
	
	if (base.kind != SemType::Kind::Array && !base.isUnknown())
		error("indexing non-array type", e->line, e->column);
	if (!idx.isIntegral() && !idx.isUnknown())
		error("array index must be Integer", e->line, e->column);
	
	if (e->children[1]->kind == Expr::Kind::IntegerLiteral) {
		try {
			long long v = std::stoll(e->children[1]->value);
			if (v == 0)
				warning("array index 0 is out of bounds (ARRAY is 1-based)",
						e->line, e->column);
		} catch (...) {}
	}
	
	if (base.elem) ty = *base.elem;
	return ty;
}

SemType SemanticAnalyzer::checkCastExpr(const ExprPtr& e)
{
	SemType target = resolveType(e->type);
	if (e->children.empty()) {
		error("CAST requires a value", e->line, e->column);
		return target;
	}
	SemType src = checkExpr(e->children[0]);
	bool numeric = src.isNumeric() && target.isNumeric();
	bool toText = src.isNumeric() && target.isText();
	bool fromText = src.isText() && target.isNumeric();
	bool same = typeEquals(src, target);
	if (!numeric && !toText && !fromText && !same &&
		!src.isUnknown() && !target.isUnknown())
		error("invalid CAST from '" + src.name + "' to '" + target.name + "'",
			  e->line, e->column);
	return target;
}

// ============================================================
// 语句检查
// ============================================================

void SemanticAnalyzer::checkVarDecl(const StmtPtr& s)
{

	SemType ty = resolveType(s->type);
#ifdef DEBUG_CSFC_IN_SEMANTIC
#include <iostream>
	std::cerr << "DEBUG checkVarDecl: var=" << s->name
	<< " typeName='" << (s->type ? s->type->name : "?")
	<< "' modifier='" << (s->type ? s->type->modifier : "?")
	<< "' decl kind=" << (int)ty.kind
	<< " decl elem=" << (ty.elem ? (int)ty.elem->kind : -1) << "\n";
#endif
	if (ty.kind == SemType::Kind::Unknown && s->type && s->type->name != "FILE") {
		error("unknown type '" + (s->type ? s->type->name : "?") +
			  "' for variable '" + s->name + "'", s->line, s->column);
	}
	if (s->init) {
		SemType it = checkExpr(s->init);
#ifdef DEBUG_CSFC_IN_SEMANTIC
		std::cerr << "DEBUG var " << s->name
		<< ": decl kind=" << (int)ty.kind
		<< " init kind=" << (int)it.kind
		<< " decl elem=" << (ty.elem ? (int)ty.elem->kind : -1)
		<< " init elem=" << (it.elem ? (int)it.elem->kind : -1) << "\n";
#endif
		if (!canImplicitConvert(it, ty) && !it.isUnknown())
			error("initializer type mismatch for '" + s->name + "'",
				  s->line, s->column);
	}
	Symbol sym;
	sym.kind = Symbol::Kind::Var;
	sym.name = s->name;
	sym.type = ty;
	sym.initialized = (s->init != nullptr);
	sym.line = s->line; sym.column = s->column;
	if (!current->declare(sym))
		error("redeclaration of '" + s->name + "'", s->line, s->column);
}

void SemanticAnalyzer::checkConstDecl(const StmtPtr& s)
{
	SemType ty = resolveType(s->type);
	if (!s->init) {
		error("constant '" + s->name + "' must have initializer",
			  s->line, s->column);
		return;
	}
	SemType it = checkExpr(s->init);
	if (!isConstantExpr(s->init))
		error("constant '" + s->name + "' initializer is not a compile-time constant",
			  s->line, s->column);
	if (!canImplicitConvert(it, ty) && !it.isUnknown())
		error("constant initializer type mismatch for '" + s->name + "'",
			  s->line, s->column);
	Symbol sym;
	sym.kind = Symbol::Kind::Const;
	sym.name = s->name;
	sym.type = ty;
	sym.initialized = true;
	sym.line = s->line; sym.column = s->column;
	if (!current->declare(sym))
		error("redeclaration of constant '" + s->name + "'", s->line, s->column);
}
SemType SemanticAnalyzer::checkLValue(const ExprPtr& e)
{
	if (!e) return SemType{};
	if (e->kind == Expr::Kind::Identifier) {
		Symbol* sym = current->lookup(e->value);
		if (!sym) {
			error("undeclared identifier '" + e->value + "'", e->line, e->column);
			return SemType{};
		}
		sym->initialized = true;
		return sym->type;
	}
	if (e->kind == Expr::Kind::Member) {
		SemType base = checkLValue(e->children[0]);
		if (base.kind == SemType::Kind::Struct) {
			auto it = structFields.find(base.name);
			if (it != structFields.end()) {
				auto fit = it->second.find(e->value);
				if (fit != it->second.end()) return fit->second;
			}
		}
		return SemType{};
	}
	if (e->kind == Expr::Kind::Index) {
		SemType base = checkExpr(e->children[0]);
		checkExpr(e->children[1]);
		if (base.elem) return *base.elem;
		return SemType{};
	}
	return checkExpr(e);
}
void SemanticAnalyzer::checkAssign(const StmtPtr& s)
{
	if (!s->init) return;
	if (s->init->kind == Expr::Kind::Binary && s->init->value == "=")
	{
		checkLValue(s->init->children[0]);
		checkExpr(s->init->children[1]);
	}
	else checkExpr(s->init);
}
void SemanticAnalyzer::checkCallStmt(const StmtPtr& s)
{
	if (s->init) checkExpr(s->init);
}

void SemanticAnalyzer::checkReturn(const StmtPtr& s)
{
	if (currentFunctionNoReturn) {
		if (s->init)
			error("function declared NO_RETURN_TYPE must not return a value",
				  s->line, s->column);
		return;
	}
	if (!s->init) {
		if (currentFunctionReturn.kind != SemType::Kind::Void &&
			currentFunctionReturn.kind != SemType::Kind::Auto)
			error("function must return a value", s->line, s->column);
		return;
	}
	SemType rt = checkExpr(s->init);
	if (!canImplicitConvert(rt, currentFunctionReturn) && !rt.isUnknown() &&
		currentFunctionReturn.kind != SemType::Kind::Auto)
		error("return type mismatch: expected '" + currentFunctionReturn.name +
			  "', got '" + rt.name + "'", s->line, s->column);
}

void SemanticAnalyzer::checkIf(const StmtPtr& s)
{
	SemType cond = checkExpr(s->init);
	if (!cond.isBool() && !cond.isUnknown())
		error("IF condition must be Bool", s->line, s->column);
	checkBlock(s->body);
	for (auto& e : s->elifBody) {
		SemType ec = checkExpr(e->init);
		if (!ec.isBool() && !ec.isUnknown())
			error("ELIF condition must be Bool", e->line, e->column);
		checkBlock(e->body);
	}
	checkBlock(s->elseBody);
}

void SemanticAnalyzer::checkWhile(const StmtPtr& s)
{
	SemType cond = checkExpr(s->init);
	if (!cond.isBool() && !cond.isUnknown())
		error("WHILE condition must be Bool", s->line, s->column);
	loopDepth++;
	checkBlock(s->body);
	loopDepth--;
}

void SemanticAnalyzer::checkFor(const StmtPtr& s)
{
	enterScope();
	
	if (s->forIsCount) {
		SemType e = checkExpr(s->forCount);
		if (e.isIntegral()) {
			// FOR (次数)
		} else if (e.isBool()) {
			// FOR (条件)
		} else if (!e.isUnknown()) {
			error("FOR expression must be Integer (count) or Bool (condition)",
				  s->line, s->column);
		}
		loopDepth++;
		checkBlock(s->body);
		loopDepth--;
	} else {
		if (s->forInit) checkStmt(s->forInit);
		if (s->forCond) {
			SemType c = checkExpr(s->forCond);
			if (!c.isBool() && !c.isUnknown())
				error("FOR condition must be Bool", s->line, s->column);
		}
		if (s->forUpdate) checkStmt(s->forUpdate);
		loopDepth++;
		checkBlock(s->body);
		loopDepth--;
	}
	
	exitScope();
}

void SemanticAnalyzer::checkBreakContinue(const StmtPtr& s)
{
	if (loopDepth == 0)
		error(std::string(s->kind == Stmt::Kind::Break ? "BREAK" : "CONTINUE") +
			  " outside loop", s->line, s->column);
}

void SemanticAnalyzer::checkTry(const StmtPtr& s)
{
	checkBlock(s->body);
	for (auto& c : s->catchBody) {
		enterScope();
		Symbol sym;
		sym.kind = Symbol::Kind::Var;
		sym.name = c->name;
		sym.type = resolveType(c->type);
		sym.initialized = true;
		current->declare(sym);
		checkBlock(c->body);
		exitScope();
	}
	checkBlock(s->finallyBody);
}

void SemanticAnalyzer::checkThrow(const StmtPtr& s)
{
	if (s->init) checkExpr(s->init);
}

void SemanticAnalyzer::checkImport(const StmtPtr& s)
{
	if (s->path.empty())
		error("IMPORT path must not be empty", s->line, s->column);
}

void SemanticAnalyzer::checkStruct(const StmtPtr& st)
{
	SemType ty;
	ty.kind = SemType::Kind::Struct;
	ty.name = st->name;
	structTypes[st->name] = ty;
	
	auto& fields = structFields[st->name];
	enterScope();
	for (auto& f : st->fields) {
		if (f->kind == Stmt::Kind::VarDecl) {
			SemType ft = resolveType(f->type);
			if (fields.count(f->name))
				error("duplicate field '" + f->name + "'", f->line, f->column);
			else
				fields[f->name] = ft;
			
			Symbol fs;
			fs.kind = Symbol::Kind::Var;
			fs.name = f->name;
			fs.type = ft;
			fs.initialized = (f->init != nullptr);
			current->declare(fs);
			
			if (f->init) checkExpr(f->init);
		} else if (f->kind == Stmt::Kind::FunctionDecl) {
			checkFunction(f);
		}
	}
	exitScope();
}

void SemanticAnalyzer::checkFunction(const StmtPtr& fn)
{
	SemType savedRet = currentFunctionReturn;
	bool savedNoRet = currentFunctionNoReturn;
	
	currentFunctionReturn = resolveType(fn->type);
	currentFunctionNoReturn = (fn->type && fn->type->name == "NO_RETURN_TYPE");
	
	enterScope();
	
	for (auto& p : fn->params) {
		Symbol ps;
		ps.kind = Symbol::Kind::Param;
		ps.name = p.second;
		ps.type = resolveType(p.first);
		ps.initialized = true;
		if (!current->declare(ps))
			error("duplicate parameter '" + p.second + "'", fn->line, fn->column);
	}
	
	checkBlock(fn->body);
	
	if (!currentFunctionNoReturn &&
		currentFunctionReturn.kind != SemType::Kind::Void &&
		currentFunctionReturn.kind != SemType::Kind::Auto) {
		bool hasReturn = false;
		for (auto& st : fn->body)
			if (st->kind == Stmt::Kind::Return) { hasReturn = true; break; }
		if (!hasReturn)
			warning("function '" + fn->name + "' has return type but no RETURN",
					fn->line, fn->column);
	}
	
	exitScope();
	
	currentFunctionReturn = savedRet;
	currentFunctionNoReturn = savedNoRet;
}

void SemanticAnalyzer::checkMainSignature(const StmtPtr& fn)
{
	if (fn->name != "MAIN") return;
	
	SemType ret = resolveType(fn->type);
	if (ret.kind != SemType::Kind::Integer)
		error("MAIN must return Integer", fn->line, fn->column);
	
	if (fn->noArgs) return;
	
	if (fn->params.size() != 2) {
		error("MAIN must take NO_ARGS or (Str argc(ARRAY), Integer argv)",
			  fn->line, fn->column);
		return;
	}
	SemType p0 = resolveType(fn->params[0].first);
	SemType p1 = resolveType(fn->params[1].first);
	bool ok0 = (p0.kind == SemType::Kind::Array && p0.elem &&
				p0.elem->kind == SemType::Kind::Str);
	bool ok1 = (p1.kind == SemType::Kind::Integer);
	if (!ok0 || !ok1)
		error("MAIN parameters must be (Str argc(ARRAY), Integer argv)",
			  fn->line, fn->column);
}

void SemanticAnalyzer::checkOperator(const StmtPtr& op)
{
	if (!op) return;
	
	if (op->name.empty()) {
		error("OPERATOR suffix must not be empty", op->line, op->column);
		return;
	}
	if (operatorSuffixes.count(op->name)) {
		error("duplicate OPERATOR suffix '" + op->name + "'",
			  op->line, op->column);
		return;
	}
	if (!op->init || op->init->kind != Expr::Kind::Identifier) {
		error("OPERATOR must bind to a function name", op->line, op->column);
		return;
	}
	const std::string& targetName = op->init->value;
	Symbol* fn = globalScope->lookup(targetName);
	if (!fn) {
		error("OPERATOR target function '" + targetName + "' is not declared",
			  op->line, op->column);
		return;
	}
	if (fn->kind != Symbol::Kind::Func) {
		error("OPERATOR target '" + targetName + "' is not a function",
			  op->line, op->column);
		return;
	}
	
	if (op->noArgs) {
		if (!fn->paramTypes.empty())
			error("OPERATOR ARG(NO_ARGS) does not match function '" +
				  targetName + "'", op->line, op->column);
	} else {
		if (op->params.size() != fn->paramTypes.size()) {
			error("OPERATOR ARG count does not match function '" + targetName + "'",
				  op->line, op->column);
			return;
		}
		for (size_t i = 0; i < op->params.size(); ++i) {
			SemType declared = resolveType(op->params[i].first);
			if (!typeEquals(declared, fn->paramTypes[i]))
				error("OPERATOR ARG " + std::to_string(i + 1) +
					  " type does not match function '" + targetName + "'",
					  op->line, op->column);
		}
	}
	
	Symbol sym;
	sym.kind = Symbol::Kind::Operator;
	sym.name = op->name;
	sym.targetFunc = targetName;
	sym.returnType = fn->returnType;
	sym.paramTypes = fn->paramTypes;
	sym.noReturnType = fn->noReturnType;
	sym.line = op->line;
	sym.column = op->column;
	operatorSuffixes[op->name] = sym;
}

// ============================================================
// 语句分派与主入口
// ============================================================

void SemanticAnalyzer::checkStmt(const StmtPtr& s)
{
	if (!s) return;
	
	switch (s->kind) {
		case Stmt::Kind::VarDecl:     checkVarDecl(s); break;
		case Stmt::Kind::ConstDecl:   checkConstDecl(s); break;
		case Stmt::Kind::Assign:      checkAssign(s); break;
		case Stmt::Kind::CallStmt:    checkCallStmt(s); break;
		case Stmt::Kind::ExprStmt:    if (s->init) checkExpr(s->init); break;
		case Stmt::Kind::Return:      checkReturn(s); break;
		case Stmt::Kind::If:          checkIf(s); break;
		case Stmt::Kind::While:       checkWhile(s); break;
		case Stmt::Kind::For:         checkFor(s); break;
	case Stmt::Kind::Break:
		case Stmt::Kind::Continue:    checkBreakContinue(s); break;
		case Stmt::Kind::Try:         checkTry(s); break;
		case Stmt::Kind::Throw:       checkThrow(s); break;
		case Stmt::Kind::Import:      checkImport(s); break;
		case Stmt::Kind::StructDecl:  checkStruct(s); break;
		case Stmt::Kind::FunctionDecl: checkFunction(s); break;
		case Stmt::Kind::OperatorDecl: checkOperator(s); break;
		default: break;
	}
}

void SemanticAnalyzer::checkBlock(const std::vector<StmtPtr>& body)
{
	enterScope();
	for (auto& st : body) checkStmt(st);
	exitScope();
}

void SemanticAnalyzer::analyze(const Program& prog)
{
	initStdlib();
	
	globalScope = std::make_unique<Scope>(nullptr);
	current = globalScope.get();
	initBuiltinConstants();
	
	for (auto& d : prog.decls) {
		if (d->kind == Stmt::Kind::StructDecl) {
			SemType ty;
			ty.kind = SemType::Kind::Struct;
			ty.name = d->name;
			structTypes[d->name] = ty;
		}
	}
	
	for (auto& d : prog.decls) {
		if (d->kind == Stmt::Kind::FunctionDecl) {
			Symbol fn;
			fn.kind = Symbol::Kind::Func;
			fn.name = d->name;
			fn.returnType = resolveType(d->type);
			fn.noReturnType = (d->type && d->type->name == "NO_RETURN_TYPE");
			fn.variadic = d->variadic;
			for (auto& p : d->params) {
				fn.paramTypes.push_back(resolveType(p.first));
				fn.paramHasDefault.push_back(false);
			}
			fn.line = d->line;
			fn.column = d->column;
			if (!globalScope->declare(fn))
				error("redeclaration of function '" + d->name + "'",
					  d->line, d->column);
		}
	}
	
	for (auto& d : prog.decls) {
		if (d->kind == Stmt::Kind::FunctionDecl) {
			checkFunction(d);
			checkMainSignature(d);
		} else if (d->kind == Stmt::Kind::StructDecl) {
			checkStruct(d);
		} else if (d->kind == Stmt::Kind::OperatorDecl) {
			checkOperator(d);
		} else {
			checkStmt(d);
		}
	}
	
	if (!globalScope->lookup("MAIN"))
		error("missing MAIN function", 0, 0);
	
	current = nullptr;
}
