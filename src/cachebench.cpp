// 캐시 미스 측정용 프로그램 (valgrind callgrind의 캐시 시뮬레이터로 실행)
//   ./cachebench <structure> <words.txt> <queries.txt> <k>
//   structure: Trie | Radix | TST | SortedArray
// 사전을 구축하고, 질의 세트를 한 번 워밍업으로 실행한 뒤(warmup), 한 번 더 실행한다(run_queries).
// callgrind의 --toggle-collect=run_queries 로 두 번째 실행만 집계한다.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "structures.hpp"
#include "variants.hpp"

struct SortedArray {
    std::vector<std::string> a;
    uint64_t visited = 0;
    void build(const std::vector<std::string>& w) { a = w; std::sort(a.begin(), a.end()); }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        auto it = std::lower_bound(a.begin(), a.end(), p);
        for (; it != a.end() && out.size() < k && it->compare(0, p.size(), p) == 0; ++it)
            out.push_back(*it);
    }
};

static std::vector<std::string> read_lines(const char* path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "cannot open " << path << "\n"; std::exit(1); }
    std::vector<std::string> v;
    std::string s;
    while (std::getline(f, s)) if (!s.empty()) v.push_back(s);
    return v;
}

static volatile size_t g_sink = 0;

template <class S>
__attribute__((noinline)) void warmup(S& s, const std::vector<std::string>& qs, size_t k) {
    std::vector<std::string> out;
    for (auto& q : qs) { s.complete(q, k, out); g_sink += out.size(); }
}
template <class S>
__attribute__((noinline)) void run_queries(S& s, const std::vector<std::string>& qs, size_t k) {
    std::vector<std::string> out;
    for (auto& q : qs) { s.complete(q, k, out); g_sink += out.size(); }
}

template <class S>
void go(S& s, const std::vector<std::string>& qs, size_t k) {
    warmup(s, qs, k);
    run_queries(s, qs, k);
    std::printf("queries=%zu visited_total=%llu\n", qs.size(), (unsigned long long)s.visited);
}

int main(int argc, char** argv) {
    if (argc != 5) { std::cerr << "usage: cachebench <Trie|Radix|TST|SortedArray> words queries k\n"; return 1; }
    std::string st = argv[1];
    auto words = read_lines(argv[2]);
    auto qs = read_lines(argv[3]);
    size_t k = std::stoul(argv[4]);
    if (st == "Trie") { Trie s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "Radix") { RadixTree s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "TST") { TST s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "TrieMask") { TrieMask s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "TrieCompact") { TrieCompact s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "RadixBuf") { RadixBuf s; for (auto& w : words) s.insert(w); go(s, qs, k); }
    else if (st == "SortedArray") { SortedArray s; s.build(words); go(s, qs, k); }
    else { std::cerr << "unknown structure\n"; return 1; }
    return 0;
}
