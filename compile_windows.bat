@echo off
REM Script to compile all Procon 2025 solvers and checker for Windows
REM Requires MinGW-w64 (g++) to be installed and in PATH

echo =========================================
echo Compiling Procon 2025 Solvers for Windows
echo Using MinGW g++ compiler
echo =========================================

REM Use g++ from MinGW
set CXX=g++

REM Check if g++ is available
where %CXX% >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo Error: g++ compiler not found. Please install MinGW-w64 and add it to PATH.
    echo Download from: https://sourceforge.net/projects/mingw-w64/
    pause
    exit /b 1
)

REM Create output directories
if not exist "bin\solvers" mkdir "bin\solvers"

REM Compilation flags for Windows
REM -O2: Good optimization
REM -std=c++20: Use C++20 standard
REM -fopenmp: Enable OpenMP for parallel processing
REM -I./include: Include directory for external headers
REM -I./src/solve/Manual/lib: Include directory for solver.hpp
set CXXFLAGS=-O2 -std=c++20 -DNDEBUG -fopenmp -D_WIN32_WINNT=0x0A00 -I./include -I./src/solve/Manual/lib

echo.
echo Compiler: %CXX%
%CXX% --version | findstr /C:"g++"
echo Compilation flags: %CXXFLAGS%
echo.

REM Function to compile a solver (simulated with goto in batch)
REM Arguments: source, output, name

echo --- Compiling Solvers ---

call :compile_solver "src/solve/Random/12 down/solve12.cpp" "bin/solvers/12down.exe" "12down solver"
call :compile_solver "src/solve/Random/14/solve14.cpp" "bin/solvers/14.exe" "14 solver"
call :compile_solver "src/solve/Random/16/solve16.cpp" "bin/solvers/16.exe" "16 solver"
call :compile_solver "src/solve/Random/18/solve18.cpp" "bin/solvers/18.exe" "18 solver"
call :compile_solver "src/solve/Random/20/solve20.cpp" "bin/solvers/20.exe" "20 solver"
call :compile_solver "src/solve/Random/22/solve22.cpp" "bin/solvers/22.exe" "22 solver"
call :compile_solver "src/solve/Random/24/solve24.cpp" "bin/solvers/24.exe" "24 solver"

echo.
echo --- Compiling Manual Solvers ---
call :compile_manual_solver "src/solve/Manual/all 1/manual.cpp" "bin/manual1.exe" "manual1 solver"
call :compile_manual_solver "src/solve/Manual/all 2/manual2.cpp" "bin/manual2.exe" "manual2 solver"

echo.
echo --- Compiling Checker ---
call :compile_solver "src/checker.cpp" "bin/checker.exe" "checker"

echo.
echo =========================================
echo Compilation completed!
echo =========================================
echo.
echo Compiled executables:
dir /B bin\solvers\*.exe bin\*.exe 2>nul
echo.
pause
exit /b 0

REM Subroutine to compile a solver
:compile_solver
set source=%~1
set output=%~2
set name=%~3

echo Compiling %name%...
%CXX% %CXXFLAGS% "%source%" -o "%output%" 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [32m✓ %name% compiled successfully[0m
) else (
    echo [31m✗ Failed to compile %name%[0m
)
goto :eof

REM Subroutine to compile a manual solver (needs ws2_32)
:compile_manual_solver
set source=%~1
set output=%~2
set name=%~3

echo Compiling %name%...
%CXX% %CXXFLAGS% "%source%" -o "%output%" -lws2_32 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [32m✓ %name% compiled successfully[0m
) else (
    echo [31m✗ Failed to compile %name%[0m
)
goto :eof
