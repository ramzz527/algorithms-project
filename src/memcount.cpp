#include <cstdlib>
#include <new>

// ------------------------------------------------- 메모리 계측
// 전역 operator new/delete를 바꿔 "현재 살아 있는 동적 할당 바이트"를 센다.
// 각 블록 앞에 16바이트 헤더를 두어 크기를 기록한다(헤더 자체와 malloc 내부 오버헤드는 집계하지 않는다).
size_t g_live = 0;
void* operator new(size_t n) {
    void* p = std::malloc(n + 16);
    if (!p) throw std::bad_alloc();
    *static_cast<size_t*>(p) = n;
    g_live += n;
    return static_cast<char*>(p) + 16;
}
void operator delete(void* p) noexcept {
    if (!p) return;
    char* base = static_cast<char*>(p) - 16;
    g_live -= *reinterpret_cast<size_t*>(base);
    std::free(base);
}
void operator delete(void* p, size_t) noexcept { operator delete(p); }
void* operator new[](size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, size_t) noexcept { operator delete(p); }

