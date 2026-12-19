// 只在 WebAssembly 构建里使用：没有标准库时编译器可能需要的几个函数，
// 以及给宿主（JS）在 WASM 内存里要一块空间用的简单分配器。
#ifdef __wasm__
#include <stddef.h>
#include <stdint.h>

extern "C" {

void* memcpy(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

void* memmove(void* dst, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    const unsigned char* s = (const unsigned char*)src;
    if (d < s) for (size_t i = 0; i < n; i++) d[i] = s[i];
    else for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    return dst;
}

void* memset(void* dst, int c, size_t n) {
    unsigned char* d = (unsigned char*)dst;
    for (size_t i = 0; i < n; i++) d[i] = (unsigned char)c;
    return dst;
}

extern unsigned char __heap_base;
static uintptr_t g_top = 0;

// 只增不减的分配器，返回 8 字节对齐的地址；内存不够时返回 0。
// 模型的生命周期由宿主管理：要整体释放就调用 mimus_wasm_reset。
__attribute__((visibility("default")))
void* mimus_wasm_alloc(uint32_t size) {
    if (!g_top) g_top = (uintptr_t)&__heap_base;
    uintptr_t p = (g_top + 7) & ~(uintptr_t)7;
    uintptr_t end = p + size;
    if (end < p) return nullptr;
    uintptr_t have = (uintptr_t)__builtin_wasm_memory_size(0) * 65536;
    if (end > have) {
        uintptr_t pages = (end - have + 65535) / 65536;
        if (__builtin_wasm_memory_grow(0, pages) == (size_t)-1) return nullptr;
    }
    g_top = end;
    return (void*)p;
}

__attribute__((visibility("default")))
void mimus_wasm_reset(void) { g_top = (uintptr_t)&__heap_base; }

// 临时用一块内存：先 mark，用完 release 回到那个位置（后分配的先释放）。
__attribute__((visibility("default")))
uint32_t mimus_wasm_mark(void) {
    if (!g_top) g_top = (uintptr_t)&__heap_base;
    return (uint32_t)g_top;
}

__attribute__((visibility("default")))
void mimus_wasm_release(uint32_t mark) {
    if (mark >= (uintptr_t)&__heap_base && mark <= g_top) g_top = mark;
}

}  // extern "C"
#endif
