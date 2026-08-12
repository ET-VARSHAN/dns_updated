#!/bin/bash
echo "==================================================================="
echo " Running Aggregated Code Coverage Analysis (Target: >80%)"
echo "==================================================================="

# Clean old coverage artifacts to ensure a fresh calculation
rm -rf coverage_data
mkdir -p coverage_data

# 1. Compile all source files into object files with coverage enabled
for file in src/*.c; do
    gcc -O0 -g --coverage -Iinclude -pthread -c "$file" -o "coverage_data/$(basename "$file" .c).o"
done

# 2. Link Unit Tests
gcc -O0 -g --coverage -Iinclude -Itests -pthread -o coverage_data/test_unit tests/test_unit.c \
    coverage_data/dns_types.o coverage_data/hash_table.o coverage_data/dns_cache.o \
    coverage_data/validation.o coverage_data/collision_handling.o coverage_data/logger.o -lpthread

# 3. Link Integration Tests
gcc -O0 -g --coverage -Iinclude -Itests -pthread -o coverage_data/test_integration tests/test_integration.c \
    coverage_data/dns_types.o coverage_data/hash_table.o coverage_data/dns_cache.o \
    coverage_data/collision_handling.o coverage_data/logger.o coverage_data/resolver.o \
    coverage_data/file_storage.o coverage_data/concurrency.o -lpthread

# 4. Link Main Application
gcc -O0 -g --coverage -Iinclude -pthread -o coverage_data/dns_system coverage_data/*.o -lpthread

# 5. Execute all three environments to accumulate max coverage
echo " -> Executing Unit Tests..."
./coverage_data/test_unit > /dev/null 2>&1

echo " -> Executing Integration Tests..."
./coverage_data/test_integration > /dev/null 2>&1

echo " -> Executing Main Application (Simulating User Input)..."
printf "1\ngoogle.com\n1\ngoogle.com\n1\nBAD_DOMAIN!\n2\ncustom.com\n1.2.3.4\n300\n3\ncustom.com\n4\n5\n7\n3\n8\n4\n2000\n9\n0\n" | ./coverage_data/dns_system > /dev/null 2>&1

# 6. Generate Reports
cd coverage_data
for file in ../src/*.c; do
    gcov -b "$file" > /dev/null 2>&1
done
cd ..

echo "--- Per-file coverage summary --------------------------------------"
for file in src/*.c; do
    gcov -b -o coverage_data "$file" 2>/dev/null | grep -A 1 "File '$file'" | grep -v "Creating"
done

echo "--------------------------------------------------------------------"
cat coverage_data/*.gcov 2>/dev/null | awk '/^ *[0-9]+:/ {exec++} /^ *#####:/ {miss++} END { total = exec + miss; if (total > 0) printf "Total Lines executed: %.2f%% of %d\n", (exec*100)/total, total }'
echo "==================================================================="
