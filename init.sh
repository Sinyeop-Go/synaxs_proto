#!/bin/bash
set -e

# ANSI Color Codes
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m' # No Color

echo -e "${GREEN}=== Clean & Recreate Build Directory ===${NC}"
rm -rf build
mkdir -p build
cd build

echo -e "${GREEN}=== CMake Configuration ===${NC}"
cmake ..

echo -e "${GREEN}=== Building Targets ===${NC}"
make -j$(nproc 2>/dev/null || echo 4)

echo -e "${GREEN}=== Running Google Test & CTest ===${NC}"
ctest -V

echo -e "${GREEN}=== Verification Successful ===${NC}"
