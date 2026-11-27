@echo off
cd /d "%~dp0"

g++.exe main.cpp -o csfc.exe -std=c++17
if errorlevel 1 (
				 echo [ERROR] Compilation failed.
				 pause
				 exit /b 1
				 )
	
echo [OK] csfc.exe generated.(compile:csfc.exe ^<FILEPATH^>.csfc)
pause
