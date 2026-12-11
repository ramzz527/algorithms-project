// 엣지 케이스 테스트: 모든 구현(Trie, Radix, TST, TrieMask, TrieCompact, RadixBuf)의 complete 결과를
// 정렬 배열 기준 정답과 비교한다.  빌드·실행: make test
//   1) 손으로 고른 경계 상황 (빈 사전, 빈 접두사, k = 0, 단어 = 접두사, 접두사가 단어보다 긴 경우,
//      간선 중간에서 끝나는 접두사, 중복 삽입, 알파벳 밖의 문자, 길이 1·26인 단어 등)
//   2) 무작위 소형 사전 2,000개 (알파벳 a~c, 길이 1~6) × 가능한 모든 접두사 × k = 0..4, 삽입 순서도 무작위
#include <algorithm>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "structures.hpp"
#include "variants.hpp"

static std::vector<std::string> reference(const std::set<std::string>& dict, const std::string& p, size_t k) {
    std::vector<std::string> out;
    for (auto it = dict.lower_bound(p); it != dict.end() && out.size() < k && it->compare(0, p.size(), p) == 0; ++it)
        out.push_back(*it);
    return out;
}

static size_t g_checks = 0, g_fail = 0;

template <class S>
void check(const char* name, const std::vector<std::string>& insert_order, const std::vector<std::string>& queries,
           const std::vector<size_t>& ks, bool verbose) {
    S s;
    for (auto& w : insert_order) s.insert(w);
    std::set<std::string> dict(insert_order.begin(), insert_order.end());
    std::vector<std::string> out;
    for (auto& q : queries)
        for (size_t k : ks) {
            s.complete(q, k, out);
            auto ref = reference(dict, q, k);
            ++g_checks;
            if (out != ref) {
                ++g_fail;
                if (verbose || g_fail <= 20) {
                    std::printf("FAIL %-11s prefix=\"%s\" k=%zu  got %zu result(s), expected %zu\n",
                                name, q.c_str(), k, out.size(), ref.size());
                }
            }
        }
}

template <class... Ts>
struct All {
    static void run(const std::vector<std::string>& w, const std::vector<std::string>& q, const std::vector<size_t>& k, bool v) {
        check<Trie>("Trie", w, q, k, v);
        check<RadixTree>("Radix", w, q, k, v);
        check<TST>("TST", w, q, k, v);
        check<TrieMask>("TrieMask", w, q, k, v);
        check<TrieCompact>("TrieCompact", w, q, k, v);
        check<RadixBuf>("RadixBuf", w, q, k, v);
    }
};

int main() {
    const std::vector<size_t> ks = {0, 1, 2, 3, 10, 1000};
    const std::string az = "abcdefghijklmnopqrstuvwxyz";
    std::vector<std::string> q_basic = {"", "a", "ab", "abc", "abcd", "abz", "abcde", "b", "ba", "bab", "babz", "z",
                                        "zzzz", az, az + "a", std::string(40, 'a'),
                                        "A", "Ab", "a-b", "a b", "1", "\xEA\xB0\x80"};  // 대문자·기호·숫자·한글(UTF-8)

    // 1-1. 빈 사전
    All<>::run({}, q_basic, ks, true);
    // 1-2. 일반 사전 (간선 분할이 일어나도록 고른 단어, 중복 삽입 포함)
    std::vector<std::string> w = {"abc", "a", "abd", "ab", "b", "ba", "bab", "abc", "a", az, "abcde", "z"};
    All<>::run(w, q_basic, ks, true);
    // 1-3. 같은 단어를 사전순·역순으로 삽입 (TST 불균형, Radix 분할 순서)
    std::vector<std::string> sorted_w(w);
    std::sort(sorted_w.begin(), sorted_w.end());
    All<>::run(sorted_w, q_basic, ks, true);
    std::reverse(sorted_w.begin(), sorted_w.end());
    All<>::run(sorted_w, q_basic, ks, true);
    // 1-4. 단어 하나뿐인 사전, 한 글자 단어 26개
    All<>::run({"hello"}, {"", "h", "he", "hello", "hellow", "x"}, ks, true);
    std::vector<std::string> letters;
    for (char c : az) letters.push_back(std::string(1, c));
    All<>::run(letters, {"", "a", "m", "z", "aa"}, ks, true);
    size_t manual = g_checks;

    // 2. 무작위 소형 사전
    std::mt19937 rng(20261016);
    for (int t = 0; t < 2000; ++t) {
        std::vector<std::string> dict;
        int n = std::uniform_int_distribution<int>(0, 12)(rng);
        for (int i = 0; i < n; ++i) {
            int len = std::uniform_int_distribution<int>(1, 6)(rng);
            std::string s;
            for (int j = 0; j < len; ++j) s += char('a' + std::uniform_int_distribution<int>(0, 2)(rng));
            dict.push_back(s);
        }
        std::set<std::string> qs = {""};
        for (auto& s : dict)
            for (size_t l = 1; l <= s.size() + 1; ++l) qs.insert(s.substr(0, l) + (l > s.size() ? "a" : ""));
        All<>::run(dict, std::vector<std::string>(qs.begin(), qs.end()), {0, 1, 2, 3, 4}, false);
    }
    std::printf("edge cases: %zu checks (manual %zu, random %zu), %zu failed  %s\n",
                g_checks, manual, g_checks - manual, g_fail, g_fail ? "FAIL" : "OK");
    return g_fail ? 1 : 0;
}
