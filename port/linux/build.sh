#!/bin/bash
cd ~/linux-terminal/terminal/port/linux
cmake --build build -j8 > /tmp/b.log 2>&1
echo "== error files:"
grep -E "error:" /tmp/b.log | sed "s|/home/martin/linux-terminal/terminal/||" | awk -F: '{print $1}' | sort | uniq -c | sort -rn | head -15
echo "== first errors:"
grep -E "error:" /tmp/b.log | head -12
