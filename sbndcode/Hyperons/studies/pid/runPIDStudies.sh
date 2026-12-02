#!/usr/bin/env bash
set -euo pipefail
if (( $# < 3 || $# > 6 )); then
    echo "Usage: $0 MODE INPUT_GLOB OUTPUT_DIR [TREE=tree] [WEIGHTED=false] [MIN_PURITY=0.0]" >&2
    exit 2
fi
MODE=$1
INPUT=$2
OUTPUT=$3
TREE=${4:-tree}
WEIGHTED=${5:-false}
PURITY=${6:-0.0}
case "$MODE" in inclusive|signal|preselected) ;; *) exit 2 ;; esac
case "$WEIGHTED" in true|false) ;; *) exit 2 ;; esac
[[ "$PURITY" =~ ^(0(\.[0-9]+)?|1(\.0+)?)$ ]] || exit 2
command -v root >/dev/null || { echo 'Set up ROOT first' >&2; exit 1; }
SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
# Resolve relative paths before moving into the study directory.
[[ "$INPUT" = /* ]] || INPUT="$PWD/$INPUT"
mkdir -p "$OUTPUT"
OUTPUT=$(cd -- "$OUTPUT" && pwd)
for value in "$INPUT" "$OUTPUT" "$TREE"; do
    [[ "$value" != *'"'* && "$value" != *'\'* && "$value" != *$'\n'* ]] || exit 2
done
cd "$SCRIPT_DIR"
{
    printf 'Mode: %s\nInput: %s\nOutput: %s\nTree: %s\nWeighted: %s\nMinimum purity: %s\n' "$MODE" "$INPUT" "$OUTPUT" "$TREE" "$WEIGHTED" "$PURITY"
    date -u
    git rev-parse HEAD 2>/dev/null || true
    git status --short 2>/dev/null || true
    root-config --version
    sha256sum PIDUtils.h pidPerformance.C runPIDStudies.sh
} > "$OUTPUT/run_config.txt"
root -l -b -q "pidPerformance.C+(\"$INPUT\",\"$OUTPUT\",\"$MODE\",\"$TREE\",$WEIGHTED,$PURITY)" 2>&1 | tee "$OUTPUT/run.log"

