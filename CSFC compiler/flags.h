#pragma once
#include <vector>
#include <string>
struct CompileOptions {
	bool unicode = false;
	bool debug = false;
	bool werror = false;
	bool nowarning = false;
	bool noStdlib = false;
	bool checkOnly = false;
	bool showVersion = false;
	int warnLevel = 1;
	std::string outputPath;
	std::string target;
	std::vector<std::string> inputs;
	std::vector<std::string> errors;
};
inline static bool parseArgs(int argc, char** argv, CompileOptions& opt)
{
	for (int i = 1; i < argc; ++i) {
		std::string a = argv[i];
		
		if (a == "--unicode")   { opt.unicode = true; continue; }
		if (a == "--debug")     { opt.debug = true; continue; }
		if (a == "--werror")    { opt.werror = true; continue; }
		if (a == "--nowarning") { opt.nowarning = true; continue; }
		if (a == "--no-stdlib") { opt.noStdlib = true; continue; }
		if (a == "--check")     { opt.checkOnly = true; continue; }
		if (a == "--version")   { opt.showVersion = true; continue; }
		
		if (a == "--output") {
			if (i + 1 >= argc) { opt.errors.push_back("--output requires a path"); return false; }
			opt.outputPath = argv[++i];
			continue;
		}
		if (a == "--target") {
			if (i + 1 >= argc) { opt.errors.push_back("--target requires a name"); return false; }
			opt.target = argv[++i];
			continue;
		}
		if (a == "--warn") {
			if (i + 1 >= argc) { opt.errors.push_back("--warn requires a level"); return false; }
			try { opt.warnLevel = std::stoi(argv[++i]); }
			catch (...) { opt.errors.push_back("--warn level must be an integer"); return false; }
			continue;
		}
		
		if (a.rfind("--", 0) == 0) {
			opt.errors.push_back("unknown option: " + a);
			return false;
		}
		opt.inputs.push_back(a);
	}
	return true;
}
