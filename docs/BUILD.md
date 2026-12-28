# Build Instructions for Puzzle Solvers

This document explains how to build the solver executables from C++ source code.

## Prerequisites

- C++ compiler (g++, MSVC, or similar)
- C++17 or later support

## Source Code Structure

```
src/solve/
├── Random/          # Main solver strategies
│   ├── 12 down/     # 12down.exe source
│   ├── 14/          # 14.exe source
│   ├── 16/          # 16.exe source
│   ├── 18/          # 18.exe source
│   ├── 20/          # 20.exe source
│   ├── 22/          # 22.exe source
│   └── 24/          # 24.exe source
├── Manual/          # Manual solver strategies
│   ├── all 1/       # manual1.exe source
│   └── all 2/       # manual2.exe source
└── Emergency/       # Emergency solver source
```

## Building on Windows

### Using g++ (MinGW/MSYS2)

For each solver, navigate to its directory and compile:

```bash
# Example: Build 14.exe
cd "src/solve/Random/14"
g++ -o "../../../../bin/solvers/14.exe" solve14.cpp -std=c++17 -O2

# Example: Build 12down.exe
cd "src/solve/Random/12 down"
g++ -o "../../../../bin/solvers/12down.exe" solve12.cpp -std=c++17 -O2

# Example: Build manual1.exe
cd "src/solve/Manual/all 1"
g++ -o "../../../../bin/manual1.exe" manual.cpp -std=c++17 -O2
```

### Using MSVC (Visual Studio)

```bash
# Example: Build 14.exe
cd "src/solve/Random/14"
cl solve14.cpp /EHsc /O2 /Fe:../../../../bin/solvers/14.exe

# Example: Build 12down.exe  
cd "src/solve/Random/12 down"
cl solve12.cpp /EHsc /O2 /Fe:../../../../bin/solvers/12down.exe
```

## Building All Solvers (Batch Script)

Create a `build_all.bat` script in the project root:

```batch
@echo off
echo Building all solvers...

:: Random solvers
cd "src/solve/Random/12 down"
g++ -o "../../../../bin/solvers/12down.exe" solve12.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/14"
g++ -o "../../../../bin/solvers/14.exe" solve14.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/16"
g++ -o "../../../../bin/solvers/16.exe" solve16.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/18"
g++ -o "../../../../bin/solvers/18.exe" solve18.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/20"
g++ -o "../../../../bin/solvers/20.exe" solve20.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/22"
g++ -o "../../../../bin/solvers/22.exe" solve22.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Random/24"
g++ -o "../../../../bin/solvers/24.exe" solve24.cpp -std=c++17 -O2
cd ../../../..

:: Manual solvers
cd "src/solve/Manual/all 1"
g++ -o "../../../../bin/manual1.exe" manual.cpp -std=c++17 -O2
cd ../../../..

cd "src/solve/Manual/all 2"
g++ -o "../../../../bin/manual2.exe" manual2.cpp -std=c++17 -O2
cd ../../../..

echo Build complete!
pause
```

## Compiler Flags Explained

- `-std=c++17` - Use C++17 standard
- `-O2` - Optimization level 2 (good balance of speed and compile time)
- `-O3` - Maximum optimization (optional, for better performance)
- `/EHsc` - MSVC exception handling
- `/O2` - MSVC optimization level 2

## Notes

- Each solver directory contains:
  - `*.cpp` - C++ source code
  - `tut.txt` - Tutorial/notes about the solver
- After building, executables are placed in `bin/solvers/` or `bin/`
- The GUI application automatically finds executables in these locations
