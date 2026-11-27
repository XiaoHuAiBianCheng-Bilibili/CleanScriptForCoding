# CleanScriptForCoding (CSFC)

CSFC（CleanScriptForCoding）是一门静态编译的脚本语言，源代码编译为 `*.exe` 可执行文件。语言使用 `@` 结束普通语句，使用 `$...$` 写注释，采用 `BEGIN_* / END_*` 块结构。

> **注意：本项目为娱乐项目，不喜勿喷。**

---

## 特性

- 静态类型，编译为 `*.exe`
- 普通语句以 `@` 结尾
- 注释使用 `$...$`
- 块结构使用 `BEGIN_IF / END_IF`、`BEGIN_WHILE / END_WHILE` 等
- 支持函数、结构体、指针、数组、模块导入、异常处理
- 1-based 数组索引
- 明确区分 `Integer` 与 `Decimal`，不自动互转
- 提供 `junk value`、未定义行为与实现定义行为的明确说明

---
### 编译编译器
compile
