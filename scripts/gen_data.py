#!/usr/bin/env python3
"""실험 입력 데이터 생성 스크립트.

- 실제 단어: data/raw/words_alpha.txt (dwyl/english-words, Unlicense)에서
  영어 소문자 단어만 남기고 중복을 제거한 뒤, 고정 시드로 N개를 표본 추출한다.
- 합성 단어 2종 (N = 100,000):
    shared : 공통 접두사가 많은 사전 (적은 수의 어간 + 짧은 접미사)
    random : 공통 접두사가 적은 사전 (길이 6~12의 무작위 문자열)
- 질의: 조건마다 접두사 1,000개. 80%는 사전 단어에서 잘라낸 접두사(일치 보장),
  20%는 무작위 문자열(일치하지 않을 수 있음).

모든 파일은 같은 시드(20261016)로 만들어지므로 다시 실행해도 같은 결과가 나온다.
단어 파일의 줄 순서가 곧 삽입 순서이며, 세 자료구조에 똑같이 쓰인다.
"""
import os
import random
import string

SEED = 20261016
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "data", "raw", "words_alpha.txt")
OUT = os.path.join(ROOT, "data", "generated")

SIZES = [1_000, 10_000, 50_000, 100_000]
SYN_N = 100_000
M_LIST = [1, 3, 5, 8]
Q = 1_000
HIT_RATIO = 0.8
LETTERS = string.ascii_lowercase


def write(path, lines):
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def load_real():
    with open(RAW, encoding="utf-8") as f:
        words = {w.strip().lower() for w in f}
    words = sorted(w for w in words if w and all(c in LETTERS for c in w))
    return words


def gen_shared(rng, n):
    # 어간 300개(길이 4~6) + 접미사(길이 1~6). 같은 어간을 공유하는 단어가 수백 개씩 생긴다.
    stems = set()
    while len(stems) < 300:
        stems.add("".join(rng.choice(LETTERS) for _ in range(rng.randint(4, 6))))
    stems = sorted(stems)
    words = set()
    while len(words) < n:
        s = rng.choice(stems)
        suf = "".join(rng.choice(LETTERS) for _ in range(rng.randint(1, 6)))
        words.add(s + suf)
    return sorted(words)


def gen_random(rng, n):
    words = set()
    while len(words) < n:
        words.add("".join(rng.choice(LETTERS) for _ in range(rng.randint(6, 12))))
    return sorted(words)


def gen_queries(rng, words, m):
    long_enough = [w for w in words if len(w) >= m]
    qs = []
    for _ in range(Q):
        if rng.random() < HIT_RATIO and long_enough:
            qs.append(rng.choice(long_enough)[:m])
        else:
            qs.append("".join(rng.choice(LETTERS) for _ in range(m)))
    return qs


def main():
    os.makedirs(OUT, exist_ok=True)
    rng = random.Random(SEED)

    real = load_real()
    print(f"real vocabulary: {len(real)} words")
    datasets = {}
    for n in SIZES:
        sample = rng.sample(real, n)  # 표본 + 무작위 삽입 순서
        datasets[f"real_{n}"] = sample
    datasets["shared_100000"] = gen_shared(rng, SYN_N)
    datasets["random_100000"] = gen_random(rng, SYN_N)
    for name in ("shared_100000", "random_100000"):
        rng.shuffle(datasets[name])
    # 실험 E(보너스): 같은 단어를 사전순으로 삽입 -> TST 불균형 관찰
    datasets["real_100000_sorted"] = sorted(datasets["real_100000"])

    # 추가 삽입(갱신) 측정용: real_100000에 없는 단어 1,000개
    in_dict = set(datasets["real_100000"])
    extra = rng.sample([w for w in real if w not in in_dict], 1_000)
    write(os.path.join(OUT, "extra_1000.txt"), extra)

    for name, words in datasets.items():
        write(os.path.join(OUT, f"{name}.txt"), words)
        if name.endswith("_sorted"):
            continue  # 질의는 real_100000의 것을 그대로 쓴다
        for m in M_LIST:
            write(os.path.join(OUT, f"q_{name}_m{m}.txt"), gen_queries(rng, words, m))
        print(f"{name}: {len(words)} words")


if __name__ == "__main__":
    main()
