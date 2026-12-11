# 자동완성 자료구조 성능 비교: Trie · Radix Tree · Ternary Search Tree

고급알고리즘 개인 프로젝트 "무엇이든 비교하기" (2023128011 안세민, [@ramzz527](https://github.com/ramzz527))

**문제**: 영어 소문자 단어 사전과 접두사 `prefix`, 최대 추천 수 `k`가 주어졌을 때,
`prefix`로 시작하는 단어를 사전순으로 최대 `k`개 반환한다.

세 자료구조를 C++17로 직접 구현하고, 같은 단어·같은 삽입 순서·같은 질의로
검색 시간, 구축 시간, 메모리, 추가 삽입 시간을 측정한다. 정렬 배열 + 이진 탐색을
정답 검증용 기준선(SortedArray)으로 함께 측정한다.

## 빠른 실행

Linux(Ubuntu 24.04)에서 확인했다. 필요한 도구는 작업마다 다르다.

| 작업 | 필요한 것 |
|---|---|
| 실험 A~E, G (측정·집계·그래프) | `g++`(C++17), `make`, Python 3.9+, `pandas`, `numpy`, `matplotlib` |
| 실험 F (캐시 시뮬레이션) | 위 + `valgrind` |
| 보고서 PDF 다시 만들기 | `pandoc`, Google Chrome |

```bash
sudo apt install g++ make python3-pip valgrind      # Ubuntu 기준
pip install pandas numpy matplotlib

./scripts/run_all.sh          # 데이터 생성 → 빌드 → 메모리 측정 1회 + 시간 측정 5회 → 집계 → 그래프 (실험 A~E, 약 5분)
python3 scripts/cache_sim.py  # 실험 F (약 2분)
./scripts/run_variants.sh     # 실험 G (약 4분)
python3 scripts/plot.py       # 실험 G 그래프까지 다시 그리기
```

엣지 케이스 테스트는 `make test`로 실행한다(약 10초). 빈 사전, 빈 접두사, k = 0, 단어와 같은 접두사, 단어보다 긴 접두사,
간선 중간에서 끝나는 접두사, 중복 삽입, 대문자·기호·한글 접두사, 삽입 순서를 바꾼 경우와 무작위 소형 사전 2,000개를
6개 구현 모두에 대해 정답과 비교하고, AddressSanitizer로 메모리 오류도 검사한다. 마지막 줄이 `0 failed  OK`이면 통과다.

**입력 규칙**: 단어와 접두사는 영어 소문자(a~z)만 쓴다. 규칙을 어긴 단어는 삽입하지 않고, 규칙을 어긴 접두사와 k = 0은 결과 0개를 돌려준다.

정상적으로 실행되면 `./bench`가 사전마다 아래처럼 정답 대조 결과를 출력한다. `MISMATCH`가 보이면 구현이 틀린 것이다.

```
== real_100000 (100000 words)
   Trie   build   32.90 ms  nodes  393016
   ...
   correctness: 12000 / 12000 results match reference  OK
```

단계별로 실행하려면:

```bash
python3 scripts/gen_data.py           # data/generated/ 생성 (시드 20261016, 다시 실행해도 같은 파일)
make bench benchmem                   # bench(시간 측정)와 benchmem(메모리 계측 포함) 빌드 (-O2 -std=c++17)
mkdir -p results/runmem results/run1
./benchmem data/generated results/runmem   # 메모리(바이트)만 이 결과에서 쓴다
./bench data/generated results/run1   # 1회 실행 → queries.csv, build.csv
python3 scripts/aggregate.py          # results/run*/ → results/*_summary.csv (중앙값·최솟값·최댓값)
python3 scripts/plot.py               # figures/*.png
```

캐시 미스 측정(실험 F)은 valgrind가 필요하며 따로 실행한다(4개 병렬 기준 약 5~10분).

```bash
sudo apt install valgrind
python3 scripts/cache_sim.py          # cachebench 빌드 → 53개 조건 × (L2 모델, L3 모델) 시뮬레이션 → results/cache.csv
# 캐시 크기 기본값은 i5-1340P. 다른 CPU는 --l2, --l3 로 지정 (python3 scripts/cache_sim.py --help)
```

구현 개선판 비교(실험 G)도 따로 실행한다(약 4분).

```bash
./scripts/run_variants.sh             # variantbench(시간) + variantmem(메모리) → results/runG*/ → variants_*_summary.csv
python3 scripts/plot.py               # figures/fig9_G_variants.png 포함
```

보고서 PDF는 `REPORT.md`에서 만든다(pandoc, Google Chrome 필요).

```bash
./scripts/build_report.sh             # REPORT.md → REPORT.pdf
```

`RUNS=3 ./scripts/run_all.sh`처럼 반복 횟수를 바꿀 수 있다.

## 저장소 구조

```
src/structures.hpp   Trie, RadixTree, TST 구현 (외부 라이브러리 없이 표준 라이브러리만 사용)
src/bench.cpp        정확성 검증 + 측정 (실험 A~E). 계측 없이 빌드하면 bench, memcount.cpp와 함께 빌드하면 benchmem
src/memcount.cpp     전역 operator new/delete 교체로 동적 할당 바이트 계측
src/cachebench.cpp   캐시 시뮬레이션용 질의 프로그램 (실험 F)
src/variants.hpp     구현 개선판 TrieMask, TrieCompact, RadixBuf (실험 G)
src/variantbench.cpp 원래 구현과 개선판 비교 측정 (실험 G)
src/edgetest.cpp     엣지 케이스 테스트 (make test)
scripts/gen_data.py  실험 입력 생성 (실제 단어 표본, 합성 사전 2종, 질의)
scripts/run_all.sh   전체 재현 스크립트
scripts/aggregate.py 5회 실행 결과 집계
scripts/plot.py      그래프 생성
scripts/cache_sim.py valgrind 캐시 시뮬레이션 실행·집계 (실험 F)
scripts/run_variants.sh  실험 G 5회 실행·집계
scripts/build_report.sh  REPORT.md → REPORT.pdf
data/raw/            원본 단어 목록 (dwyl/english-words, words_alpha.txt, Unlicense)
data/generated/      생성된 사전·질의 (gen_data.py로 다시 만들 수 있음)
results/             측정값 CSV (run1~5·runmem, runG1~5·runGmem 원본, *_summary.csv 집계, cache.csv)
figures/             결과 그래프
```

## 실험 설계

| 항목 | 설정 |
|---|---|
| 사전 | 실제 단어 N = 1K / 10K / 50K / 100K, 합성 100K 2종(공통 접두사 많음 `shared`, 적음 `random`) |
| 삽입 순서 | 시드 20261016으로 섞은 무작위 순서. 실험 E만 같은 100K 단어를 사전순으로 삽입 |
| 질의 | 조건마다 접두사 1,000개 (80%는 사전 단어에서 자른 접두사, 20%는 무작위 문자열) |
| 접두사 길이 m | 1 / 3 / 5 / 8 |
| 추천 수 k | 5 / 10 / 20 (k를 바꾸는 실험은 real 100K에서만, 나머지는 k = 10) |
| 반복 | 워밍업 1회 + 본 측정 7회의 중앙값. 각 회차는 1,000개 질의를 50번 연속 실행 |
| 전체 반복 | 벤치마크 프로그램 전체를 5회 실행해 조건별 중앙값, 오차 막대는 최솟값~최댓값 |
| 시간 측정 | `std::chrono::steady_clock`, 출력·파일 읽기·데이터 생성 제외 |
| 메모리 | 구축 전후 살아 있는 동적 할당 바이트 차이 (malloc 내부 오버헤드 제외). 계측 코드가 메모리 배치를 바꿔 시간에 영향을 주므로, 시간(bench)과 메모리(benchmem)는 다른 프로그램으로 잰다 |
| 정확성 | 모든 질의에서 세 구현의 결과를 정렬 배열 기준 정답과 비교 (`mismatches` 열) |

| 실험 | 내용 | 그래프 |
|---|---|---|
| A | 사전 크기 N 변화 (m=3, k=10) | `fig1_A_query_time_vs_N.png` |
| B | 접두사 길이 m, 추천 수 k 변화 (N=100K) | `fig3_B_query_time_vs_m.png`, `fig4_B_query_time_vs_k.png` |
| C | 접두사 분포 변화 (shared / real / random, 100K) | `fig5_C_distribution.png` |
| D | 구축 시간, 메모리, 노드 수, 추가 삽입 1,000회 | `fig2_D_memory_vs_N.png`, `fig6_D_build_time.png` |
| E (추가) | 삽입 순서(무작위 vs 사전순) | `fig8_E_insertion_order.png` |
| F (추가) | 캐시 시뮬레이션: 질의당 명령어 수, L1·L2 미스 | `results/cache.csv` |
| G (추가) | 구현 개선판과 원래 구현 비교 (공정성 확인) | `fig9_G_variants.png` |
| 해석 | 방문 노드 수 대비 실제 시간 | `fig7_time_vs_visited.png` |

## 결과 파일

| 파일 | 열 |
|---|---|
| `results/queries_summary.csv` | 사전, 구조, m, k, 질의당 시간(μs, 5회 중앙값과 최솟값·최댓값), 질의당 방문 노드 수, 평균 결과 수, 불일치 수 |
| `results/build_summary.csv` | 사전, 구조, 단어 수, 구축 시간(ms), 메모리(바이트), 노드 수, 단어당 바이트, 추가 삽입(μs/회), TST 최대 깊이 |
| `results/cache.csv` | 사전, 구조, m, k, 질의당 명령어 수, 데이터 읽기 수, L1 읽기 미스, L2 읽기 미스 |
| `results/variants_*_summary.csv` | 실험 G. 위 두 summary와 같은 형식 |

`results/run1~5/`, `results/runG1~5/`는 각 실행의 원본이고, `*_summary.csv`는 `scripts/aggregate.py`가 그것을 모은 것이다.

## 측정 환경

결과 CSV와 그래프는 다음 환경에서 얻었다.

| 항목 | 값 |
|---|---|
| CPU | Intel Core i5-1340P (P코어 4개 + E코어 8개, 16스레드) |
| 캐시 | L1d 48 KiB/코어, L2 1.25 MiB/P코어, L3 12 MiB (공유) |
| OS / 컴파일러 | Windows의 WSL2 Ubuntu 26.04 LTS / g++ 16.0.1, `-O2` |

P코어와 E코어가 섞인 CPU라 실행마다 시간이 흔들려서(5회 최솟값~최댓값 폭이 중앙값의 약 12%) 전체를 5회 반복해 중앙값을 쓴다.
다른 컴퓨터에서는 절댓값은 달라질 수 있지만 상대 순서와 경향은 같아야 한다. 메모리, 노드 수는 컴퓨터와 무관하게 같다.
캐시 시뮬레이션의 명령어 수는 컴파일러 버전에 따라 조금 달라진다.

## 출처와 라이선스

- 단어 목록: [dwyl/english-words](https://github.com/dwyl/english-words) `words_alpha.txt` (Unlicense)
- 자료구조 구현은 교과서적 정의(Trie, Patricia/Radix tree, Bentley & Sedgewick의 TST)를 바탕으로 작성했으며, 외부 코드는 가져오지 않았다.
- AI 사용 내역은 보고서의 "참고 자료와 AI 사용 내역" 절에 적었다.
