#!/usr/bin/env bash
# Regenerate the concurrency latency sweep for both models. Closed-loop: each concurrency level
# holds exactly C requests in flight. REPEATS independent runs per cell guard against thermal
# drift; cell order is shuffled per repeat (fixed seed) so any drift does not alias onto C.
# Usage: ./reproduce.sh [PORT_15B] [PORT_05B] [REPEATS]
set -euo pipefail
cd "$(dirname "$0")"
P15="${1:-8081}"; P05="${2:-8082}"; REPEATS="${3:-3}"
REQUESTS=80; WARMUP=16; NPRED=64
LEVELS=(1 2 3 4 6 8 12)
make >/dev/null
: > results/latbench.jsonl
# Deterministic per-repeat permutation of the concurrency levels (breaks thermal aliasing).
shuf_levels() { printf '%s\n' "${LEVELS[@]}" | awk -v s="$1" 'BEGIN{srand(s)} {print rand()"\t"$0}' | sort -k1,1n | cut -f2; }
for rep in $(seq 1 "$REPEATS"); do
  for C in $(shuf_levels "$rep"); do
    for pm in "qwen15b:$P15" "qwen05b:$P05"; do
      model="${pm%%:*}"; port="${pm##*:}"
      caffeinate -dimsu ./bin/latbench --url "http://127.0.0.1:${port}/completion" \
        --concurrency "$C" --requests "$REQUESTS" --warmup "$WARMUP" --npredict "$NPRED" \
        --model "$model" --run "$rep" >> results/latbench.jsonl
      echo "  done model=$model C=$C rep=$rep"
    done
  done
done
.venv/bin/python tools/analyze.py
.venv/bin/python tools/verify.py
echo "regenerated results; see bench_results/frontier.md"
