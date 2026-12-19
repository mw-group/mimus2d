// 模型包的测试。用法： test_pack 明文包 封装包 模型文件 贴图文件 附带文件
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../include/mimus2d.h"

static int g_fail = 0, g_checks = 0;
static void check(bool ok, const char* what, int line) {
    g_checks++;
    if (!ok) { g_fail++; std::printf("  失败 (第 %d 行): %s\n", line, what); }
}
#define CHECK(x) check((x), #x, __LINE__)

static std::vector<unsigned char> read(const char* path) {
    std::vector<unsigned char> b;
    if (FILE* f = std::fopen(path, "rb")) {
        std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
        b.resize((size_t)n);
        if (std::fread(b.data(), 1, (size_t)n, f) != (size_t)n) b.clear();
        std::fclose(f);
    }
    return b;
}
struct Buf {      // 8 字节对齐的可写副本
    void* p; uint32_t n;
    explicit Buf(const std::vector<unsigned char>& b) : p(std::aligned_alloc(8, (b.size() + 15) & ~(size_t)7)), n((uint32_t)b.size()) { std::memcpy(p, b.data(), b.size()); }
    ~Buf() { std::free(p); }
};
static bool same(const void* a, uint32_t n, const std::vector<unsigned char>& b) { return a && n == b.size() && std::memcmp(a, b.data(), n) == 0; }

// 从一个包（已经可以读的状态）加载模型并跑一帧
static bool run_model(void* data, uint32_t size) {
    if (mimus_validate(data, size) != MIMUS_OK) return false;
    uint32_t need = mimus_model_memory_size(data, size);
    if (!need) return false;
    void* mem = std::aligned_alloc(8, (need + 7) & ~7u);
    mimus_model* m = mimus_model_init(data, size, mem, need);
    bool ok = m != nullptr;
    if (m) { mimus_update(m); ok = mimus_mesh_count(m) > 0 && mimus_param_count(m) > 0; }
    std::free(mem);
    return ok;
}

int main(int argc, char** argv) {
    if (argc < 6) return 2;
    auto plain = read(argv[1]), sealed = read(argv[2]), model = read(argv[3]), tex = read(argv[4]), other = read(argv[5]);
    if (plain.empty() || sealed.empty() || model.empty() || tex.empty() || other.empty()) return 2;
    const bool sealed_only = mimus_sealed_only() != 0;

    std::printf("封装的模型包\n");
    {
        Buf b(sealed);
        CHECK(mimus_pack_count(b.p, b.n) == 0);                  // 还没解封：读不出来
        CHECK(mimus_validate(b.p, b.n) != MIMUS_OK);
        CHECK(mimus_unseal(b.p, b.n, MIMUS_KIND_MODEL) == 0);    // 类型不对
        CHECK(mimus_unseal(b.p, b.n, MIMUS_KIND_PACK) == plain.size());
        CHECK(mimus_pack_count(b.p, b.n) == 3);
        CHECK(mimus_pack_kind(b.p, b.n, 0) == MIMUS_PACK_MODEL && mimus_pack_kind(b.p, b.n, 1) == MIMUS_PACK_TEXTURE &&
              mimus_pack_kind(b.p, b.n, 2) == MIMUS_PACK_OTHER);
        CHECK(std::strcmp(mimus_pack_name(b.p, b.n, 2), "notes.txt") == 0);
        CHECK(same(mimus_pack_data(b.p, b.n, 0), mimus_pack_size(b.p, b.n, 0), model));
        CHECK(same(mimus_pack_data(b.p, b.n, 1), mimus_pack_size(b.p, b.n, 1), tex));
        CHECK(same(mimus_pack_data(b.p, b.n, 2), mimus_pack_size(b.p, b.n, 2), other));
        CHECK(mimus_pack_kind(b.p, b.n, 3) == 0 && mimus_pack_data(b.p, b.n, 3) == nullptr && mimus_pack_name(b.p, b.n, 99) == nullptr);
        CHECK(run_model(b.p, b.n));                              // 包本身直接当模型加载
    }

    std::printf("明文的模型包\n");
    {
        Buf b(plain);
        if (sealed_only) {       // 正式构建：不接受明文
            CHECK(mimus_pack_count(b.p, b.n) == 0);
            CHECK(mimus_validate(b.p, b.n) == MIMUS_ERR_SEAL);
        } else {
            CHECK(mimus_pack_count(b.p, b.n) == 3);
            CHECK(run_model(b.p, b.n));
            CHECK(mimus_pack_count((char*)b.p + 4, b.n - 4) == 0);   // 没对齐
        }
    }

    std::printf("被改过的包\n");
    {
        uint32_t rng = 99, bad_seal = 0;
        auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
        for (int it = 0; it < 2000; it++) {                      // 封装的包：改任何一个比特都解不开
            std::vector<unsigned char> c = sealed;
            c[next() % c.size()] ^= (unsigned char)(1u << (next() % 8));
            Buf b(c);
            if (mimus_unseal(b.p, b.n, MIMUS_KIND_PACK) == 0) bad_seal++;
        }
        CHECK(bad_seal == 2000);
        uint32_t accepted = 0, rejected = 0;
        for (int it = 0; it < 30000 && !sealed_only; it++) {     // 明文的包：随便改，不能越界
            std::vector<unsigned char> c = plain;
            int edits = 1 + (int)(next() % 3);
            for (int e = 0; e < edits; e++) {
                size_t p = it % 3 ? next() % 96 : next() % c.size();   // 多数改在文件头和条目表上
                uint32_t how = next() % 4;
                c[p] = how == 0 ? 0xFF : how == 1 ? 0 : how == 2 ? (unsigned char)(c[p] ^ (1u << (next() % 8))) : (unsigned char)next();
            }
            if (it % 7 == 0) c.resize(next() % c.size());        // 截短
            Buf b(c);
            uint32_t n = mimus_pack_count(b.p, b.n);
            if (!n) { rejected++; continue; }
            accepted++;
            unsigned long sum = 0;
            for (uint32_t i = 0; i < n; i++) {
                sum += std::strlen(mimus_pack_name(b.p, b.n, i)) + mimus_pack_kind(b.p, b.n, i);
                const unsigned char* d = (const unsigned char*)mimus_pack_data(b.p, b.n, i);
                for (uint32_t k = 0; k < mimus_pack_size(b.p, b.n, i); k += 97) sum += d[k];
            }
            (void)sum;
            run_model(b.p, b.n);
        }
        if (!sealed_only) {
            std::printf("  %u 个被拒绝，%u 个被接受并运行\n", rejected, accepted);
            CHECK(rejected > 1000 && accepted > 1000);
        }
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
