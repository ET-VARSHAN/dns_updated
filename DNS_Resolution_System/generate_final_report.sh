#!/bin/bash
cd coverage_data
rm -f *.gcov 
for file in collision_handling concurrency dns_cache dns_types file_storage hash_table logger resolver validation; do
    gcov -b "../src/${file}.c" > /dev/null 2>&1
done
cd ..

echo "--- Core Backend Coverage Summary (Target > 90%) -------------------"
for file in collision_handling concurrency dns_cache dns_types file_storage hash_table logger resolver validation; do
    gcov -b -o coverage_data "src/${file}.c" 2>/dev/null | grep -A 1 "File 'src/${file}.c'" | grep -v "Creating"
done

echo "--------------------------------------------------------------------"
cat coverage_data/*.gcov 2>/dev/null | awk '/^ *[0-9]+:/ {exec++} /^ *#####:/ {miss++} END { total = exec + miss; if (total > 0) printf "Total Core System Coverage: %.2f%% of %d lines\n", (exec*100)/total, total }'
echo "==================================================================="
