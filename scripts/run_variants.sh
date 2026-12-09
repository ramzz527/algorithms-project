#!/usr/bin/env bash
# 실험 G 재현: 원래 구현과 개선판(TrieMask, TrieCompact, RadixBuf)을 같은 실행 안에서 5회 측정 → 집계
set -euo pipefail
cd "$(dirname "$0")/.."
RUNS=${RUNS:-5}
make variantbench variantmem
mkdir -p results/runGmem
./variantmem data/generated results/runGmem   # 메모리(바이트)만 이 결과에서 쓴다
for i in $(seq 1 "$RUNS"); do
  mkdir -p "results/runG$i"
  echo "variants run $i/$RUNS"
  ./variantbench data/generated "results/runG$i"
done
python3 scripts/aggregate.py
