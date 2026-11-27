#pragma once
#include "Lexer.h"
#include "Parser.h"
#include "semantic.h"
#include "codegen.h"
#include "flags.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <filesystem>
#include <cstdio>

// ============================================================
// IMPORT 展开：递归读取被导入的 .csfc 文件，合并 AST
// ============================================================
inline bool expandImports(Program& prog, const std::string& baseDir,
						  std::set<std::string>& visited,
						  std::vector<std::string>& errors)
{
	std::vector<StmtPtr> newDecls;
	
	for (auto& d : prog.decls) {
		if (d->kind != Stmt::Kind::Import) {
			newDecls.push_back(std::move(d));
			continue;
		}
		
		std::string path = d->path;
		if (path.size() >= 2 && path.front() == '"' && path.back() == '"')
			path = path.substr(1, path.size() - 2);
		if (!path.empty() && path.front() != '/' && path.front() != '\\')
			path = baseDir + "/" + path;
		
		std::error_code ec;
		std::string canon = std::filesystem::weakly_canonical(path, ec).string();
		if (ec) canon = path;
		
		if (visited.count(canon)) continue;
		visited.insert(canon);
		
		std::ifstream in(path);
		if (!in) {
			errors.push_back("cannot open import: " + path);
			continue;
		}
		std::string src((std::istreambuf_iterator<char>(in)),
						std::istreambuf_iterator<char>());
		
		Lexer lexer(src);
		auto tokens = lexer.tokenize();
		for (auto& e : lexer.getErrors())
			errors.push_back("[" + path + "] lex: " + e);
		
		Parser parser(tokens);
		auto subProg = parser.parse();
		for (auto& e : parser.getErrors())
			errors.push_back("[" + path + "] parse: " + e);
		
		std::string subDir = std::filesystem::path(path).parent_path().string();
		expandImports(subProg, subDir, visited, errors);
		
		for (auto& sd : subProg.decls)
			newDecls.push_back(std::move(sd));
	}
	
	prog.decls = std::move(newDecls);
	return errors.empty();
}

// ============================================================
// 主入口
// ============================================================
inline int CleanScriptForCoding(int argc, char** argv)
{
	CompileOptions opt;
	if (!parseArgs(argc, argv, opt)) {
		for (auto& e : opt.errors) std::cerr << "error: " << e << "\n";
		return 1;
	}
	
	if (opt.showVersion) {
		std::cout << "CSFC Compiler v0.1\n";
		return 0;
	}
	
	if (opt.inputs.empty()) {
		std::cerr << "error: no input file\n";
		return 1;
	}
	
	const std::string& inputPath = opt.inputs[0];
	std::ifstream in(inputPath);
	if (!in) {
		std::cerr << "error: cannot open " << inputPath << "\n";
		return 1;
	}
	std::string src((std::istreambuf_iterator<char>(in)),
					std::istreambuf_iterator<char>());
	
	if (opt.outputPath.empty()) {
		std::string base = inputPath;
		size_t dot = base.find_last_of('.');
		if (dot != std::string::npos) base = base.substr(0, dot);
		opt.outputPath = base + ".exe";
	}
	std::string cppPath = opt.outputPath + ".cpp";
	
	// 词法
	Lexer lexer(src);
	std::vector<Token> tokens = lexer.tokenize();
	for (auto& e : lexer.getErrors()) std::cerr << "lex error: " << e << "\n";
	
	// 语法
	Parser parser(tokens);
	Program prog = parser.parse();
	for (auto& e : parser.getErrors()) std::cerr << "parse error: " << e << "\n";
	
	// IMPORT 展开
	std::set<std::string> visited;
	std::string baseDir = std::filesystem::path(inputPath).parent_path().string();
	if (baseDir.empty()) baseDir = ".";
	std::vector<std::string> importErrors;
	expandImports(prog, baseDir, visited, importErrors);
	for (auto& e : importErrors) std::cerr << "error: " << e << "\n";
	if (!importErrors.empty()) return 1;
	
	// 语义
	SemanticAnalyzer sem;
	sem.analyze(prog);
	
	for (auto& e : sem.getErrors()) std::cerr << "error: " << e << "\n";
	
	bool hasWarning = !sem.getWarnings().empty();
	if (!opt.nowarning) {
		for (auto& w : sem.getWarnings()) std::cerr << "warning: " << w << "\n";
	}
	if (opt.werror && hasWarning) {
		std::cerr << "error: warnings treated as errors (--werror)\n";
		return 1;
	}
	
	if (!sem.getErrors().empty()) return 1;
	
	if (opt.checkOnly) {
		std::cout << "check passed\n";
		return 0;
	}
	
	// 代码生成
	Codegen gen(cppPath);
	if (!gen.generate(prog, sem)) {
		std::cerr << "error: codegen failed\n";
		return 1;
	}
	
	// 调用 C++ 编译器
	std::string cmd = "g++ -std=c++17 -O2 \"" + cppPath +
	"\" -o \"" + opt.outputPath + "\"";
	if (opt.debug) cmd += " -g";
	if (opt.noStdlib) cmd += " -nostdlib";
	if (!opt.target.empty()) cmd += " -march=" + opt.target;
	
	int rc = std::system(cmd.c_str());
	if (rc != 0) {
		std::cerr << "error: C++ compilation failed\n";
		return 1;
	}
	
	std::remove(cppPath.c_str());
	return 0;
}
