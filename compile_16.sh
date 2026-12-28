#!/bin/bash
# Script to compile 16 solver for Linux using GCC-12

set -e  # Exit on error

echo "========================================="
echo "Compiling 16 Solver for Linux"
echo "Using GCC-12 compiler"
echo "========================================="

# Use g++-12
CXX="g++-12"

# Check if g++-12 is installed
if ! command -v $CXX &> /dev/null; then
    echo "Error: g++-12 compiler not found. Please install it:"
    echo "  sudo apt-get install g++-12"
    exit 1
fi

# Create output directories
mkdir -p bin/solvers

# Compilation flags for GCC-12
CXXFLAGS="-O2 -std=c++20 -DNDEBUG -fopenmp -I./include -I./src/solve/Manual/lib"

echo ""
echo "Compiler: $CXX"
$CXX --version | head -1
echo "Compilation flags: $CXXFLAGS"
echo ""

# Compile
echo "Compiling 16 solver..."
if $CXX $CXXFLAGS "src/solve/Random/16/solve16.cpp" -o "bin/solvers/16.exe" 2>&1; then
    chmod +x "bin/solvers/16.exe"
    echo "✓ 16 solver compiled successfully"
    echo ""
    ls -lh "bin/solvers/16.exe" | awk '{print "  " $9 " (" $5 ")"}'
else
    echo "✗ Failed to compile 16 solver"
    exit 1
fi

