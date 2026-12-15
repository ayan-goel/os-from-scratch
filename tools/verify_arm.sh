#!/bin/sh
# Keep the final readback portable to /bin/sh. Brace lists are
# literal paths in dash, even after both matrices rendered successfully.
set -eu
cd "$(dirname "$0")/.."
bash tools/run_experiments.sh arm64 --workers "${WORKERS:-2}"
python3 tools/arm_report.py
report=results/arm64/report
for path in summary.tex paired.tex smp/summary.tex; do
    test "$(wc -l < "$report/$path")" -eq 5
    cat "$report/$path"
done
