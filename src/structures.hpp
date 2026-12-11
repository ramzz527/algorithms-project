// 자동완성 자료구조 세 가지: Trie, Radix Tree, Ternary Search Tree
// 공통 인터페이스
//   insert(word)                : 단어 삽입 (중복 삽입은 무시)
//   complete(prefix, k, out)    : prefix로 시작하는 단어를 사전순으로 최대 k개 out에 담는다
//   node_count()                : 노드 수
//   visited                     : 마지막 complete 호출까지 누적된 방문 노드 수 (연산 횟수 지표)
// 세 구현 모두 표준 라이브러리만 사용한 본인 구현이다.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// 입력 규칙: 단어와 접두사는 영어 소문자(a~z)만 쓴다.
// 이 규칙을 어긴 단어는 insert가 무시하고, 이 규칙을 어긴 접두사는 결과 0개를 돌려준다
// (Trie는 글자로 배열 인덱스를 계산하므로, 검사하지 않으면 범위 밖 메모리를 읽는다).
inline bool valid_word(const std::string& w) {
    for (char c : w) if (c < 'a' || c > 'z') return false;
    return true;
}

// ---------------------------------------------------------------- Trie
class Trie {
    struct Node {
        Node* child[26] = {};
        bool end = false;
    };
    Node* root_;
    size_t nodes_ = 1;

    void collect(const Node* n, std::string& buf, size_t k, std::vector<std::string>& out) {
        ++visited;
        if (n->end) out.push_back(buf);
        for (int c = 0; c < 26 && out.size() < k; ++c) {
            if (n->child[c]) {
                buf.push_back(char('a' + c));
                collect(n->child[c], buf, k, out);
                buf.pop_back();
            }
        }
    }
    static void destroy(Node* n) {
        for (Node* c : n->child) if (c) destroy(c);
        delete n;
    }

public:
    uint64_t visited = 0;
    Trie() : root_(new Node) {}
    ~Trie() { destroy(root_); }
    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    void insert(const std::string& w) {
        if (w.empty() || !valid_word(w)) return;
        Node* n = root_;
        for (char ch : w) {
            Node*& c = n->child[ch - 'a'];
            if (!c) { c = new Node; ++nodes_; }
            n = c;
        }
        n->end = true;
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        const Node* n = root_;
        for (char ch : p) {
            ++visited;
            n = n->child[ch - 'a'];
            if (!n) return;
        }
        std::string buf = p;
        collect(n, buf, k, out);
    }
    size_t node_count() const { return nodes_; }
};

// ---------------------------------------------------------- Radix Tree
// 간선 문자열(label)을 자식 노드에 저장한다. 자식은 label 첫 글자 기준으로 정렬된 vector.
class RadixTree {
    struct Node {
        std::string label;           // 부모에서 이 노드로 오는 간선 문자열
        bool end = false;
        std::vector<Node*> kids;     // label[0] 오름차순
    };
    Node* root_;
    size_t nodes_ = 1;

    static Node* find_child(Node* n, char c, size_t* pos) {
        auto it = std::lower_bound(n->kids.begin(), n->kids.end(), c,
                                   [](const Node* a, char ch) { return a->label[0] < ch; });
        *pos = size_t(it - n->kids.begin());
        return (it != n->kids.end() && (*it)->label[0] == c) ? *it : nullptr;
    }
    void collect(const Node* n, std::string& buf, size_t k, std::vector<std::string>& out) {
        ++visited;
        if (n->end) out.push_back(buf);
        for (const Node* c : n->kids) {
            if (out.size() >= k) break;
            buf += c->label;
            collect(c, buf, k, out);
            buf.resize(buf.size() - c->label.size());
        }
    }
    static void destroy(Node* n) {
        for (Node* c : n->kids) destroy(c);
        delete n;
    }

public:
    uint64_t visited = 0;
    RadixTree() : root_(new Node) {}
    ~RadixTree() { destroy(root_); }
    RadixTree(const RadixTree&) = delete;
    RadixTree& operator=(const RadixTree&) = delete;

    void insert(const std::string& w) {
        if (w.empty() || !valid_word(w)) return;
        Node* n = root_;
        size_t i = 0;
        while (true) {
            if (i == w.size()) { n->end = true; return; }
            size_t pos;
            Node* c = find_child(n, w[i], &pos);
            if (!c) {  // 새 간선: 남은 문자열 전체를 한 노드에
                Node* leaf = new Node;
                leaf->label = w.substr(i);
                leaf->end = true;
                n->kids.insert(n->kids.begin() + pos, leaf);
                ++nodes_;
                return;
            }
            // 공통 접두사 길이 j
            const std::string& L = c->label;
            size_t j = 0;
            while (j < L.size() && i + j < w.size() && L[j] == w[i + j]) ++j;
            if (j == L.size()) { n = c; i += j; continue; }
            // 간선 분할: n -> mid(L[0..j)) -> c(L[j..))
            Node* mid = new Node;
            ++nodes_;
            mid->label = L.substr(0, j);
            c->label = L.substr(j);
            mid->kids.push_back(c);
            n->kids[pos] = mid;
            n = mid;
            i += j;
        }
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        Node* n = root_;
        size_t i = 0;
        std::string buf;
        while (i < p.size()) {
            ++visited;
            size_t pos;
            Node* c = find_child(n, p[i], &pos);
            if (!c) return;
            const std::string& L = c->label;
            size_t j = 0;
            while (j < L.size() && i + j < p.size() && L[j] == p[i + j]) ++j;
            if (i + j == p.size()) {  // 접두사가 이 간선 안(또는 끝)에서 끝남
                buf = p.substr(0, i) + L;
                collect(c, buf, k, out);
                return;
            }
            if (j < L.size()) return;  // 간선 중간에서 불일치
            n = c;
            i += j;
        }
        buf = p;  // 빈 접두사
        collect(n, buf, k, out);
    }
    size_t node_count() const { return nodes_; }
};

// ------------------------------------------------- Ternary Search Tree
class TST {
    struct Node {
        char c;
        bool end = false;
        Node *lo = nullptr, *eq = nullptr, *hi = nullptr;
        explicit Node(char ch) : c(ch) {}
    };
    Node* root_ = nullptr;
    size_t nodes_ = 0;
    size_t max_depth_ = 0;

    // n을 루트로 하는 부분 트리를 사전순(lo -> 자신/eq -> hi)으로 순회
    void collect(const Node* n, std::string& buf, size_t k, std::vector<std::string>& out) {
        if (!n || out.size() >= k) return;
        ++visited;
        collect(n->lo, buf, k, out);
        if (out.size() >= k) return;
        buf.push_back(n->c);
        if (n->end) out.push_back(buf);
        collect(n->eq, buf, k, out);
        buf.pop_back();
        collect(n->hi, buf, k, out);
    }
    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->lo); destroy(n->eq); destroy(n->hi);
        delete n;
    }

public:
    uint64_t visited = 0;
    TST() = default;
    ~TST() { destroy(root_); }
    TST(const TST&) = delete;
    TST& operator=(const TST&) = delete;

    void insert(const std::string& w) {
        if (w.empty() || !valid_word(w)) return;
        Node** pp = &root_;
        size_t i = 0, depth = 0;
        while (true) {
            if (!*pp) { *pp = new Node(w[i]); ++nodes_; }
            Node* n = *pp;
            ++depth;
            if (w[i] < n->c) pp = &n->lo;
            else if (w[i] > n->c) pp = &n->hi;
            else if (i + 1 == w.size()) { n->end = true; break; }
            else { ++i; pp = &n->eq; }
        }
        max_depth_ = std::max(max_depth_, depth);
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        if (p.empty()) { std::string b; collect(root_, b, k, out); return; }
        const Node* n = root_;
        size_t i = 0;
        while (n) {
            ++visited;
            if (p[i] < n->c) n = n->lo;
            else if (p[i] > n->c) n = n->hi;
            else if (i + 1 == p.size()) break;
            else { ++i; n = n->eq; }
        }
        if (!n) return;
        std::string buf = p;
        if (n->end) out.push_back(buf);
        collect(n->eq, buf, k, out);
    }
    size_t node_count() const { return nodes_; }
    size_t max_depth() const { return max_depth_; }  // 삽입 경로 최대 길이(불균형 지표)
};
