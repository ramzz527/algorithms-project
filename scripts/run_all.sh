#!/usr/bin/env bash
# 전체 실험 재현: 데이터 생성 -> 빌드 -> 벤치마크 5회 -> 집계 -> 그래프
# 클라우드 VM처럼 잡음이 큰 환경을 고려해 벤치마크 프로그램 전체를 RUNS번 돌리고
# 조건별로 중앙값(그리고 최솟값·최댓값)을 쓴다.
set -euo pipefail
cd "$(dirname "$0")/.."
RUNS=${RUNS:-5}

python3 scripts/gen_data.py
make bench benchmem
mkdir -p results/runmem
echo "memory run"
./benchmem data/generated results/runmem   # 메모리(바이트)만 이 결과에서 쓴다
for i in $(seq 1 "$RUNS"); do
  mkdir -p "results/run$i"
  echo "run $i/$RUNS"
  ./bench data/generated "results/run$i"
done
python3 scripts/aggregate.py
python3 scripts/plot.py
