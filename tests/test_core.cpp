// 核心的原生测试：数值检查 + 损坏文件的健壮性检查。
// 用法： test_core build/basic.mimus
#include <cmath>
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
static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
#define CHECK_NEAR(a, b) check(near((a), (b)), #a " ≈ " #b, __LINE__)

static std::vector<unsigned char> read_file(const char* path) {
    std::vector<unsigned char> out;
    FILE* f = std::fopen(path, "rb");
    if (!f) return out;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    out.resize((size_t)n);
    if (std::fread(out.data(), 1, (size_t)n, f) != (size_t)n) out.clear();
    std::fclose(f);
    return out;
}

struct Loaded {
    void* data = nullptr;
    void* mem = nullptr;
    mimus_model* m = nullptr;
    ~Loaded() { std::free(data); std::free(mem); }
};

static bool load(const std::vector<unsigned char>& bytes, Loaded* out) {
    out->data = std::malloc(bytes.size() + 8);
    std::memcpy(out->data, bytes.data(), bytes.size());
    if (mimus_validate(out->data, (uint32_t)bytes.size()) != MIMUS_OK) return false;
    uint32_t need = mimus_model_memory_size(out->data, (uint32_t)bytes.size());
    if (!need) return false;
    out->mem = std::malloc(need);
    out->m = mimus_model_init(out->data, (uint32_t)bytes.size(), out->mem, need);
    return out->m != nullptr;
}

static int mesh_index(const mimus_model* m, const char* name) {
    for (uint32_t i = 0; i < mimus_mesh_count(m); i++)
        if (!std::strcmp(mimus_mesh_name(m, i), name)) return (int)i;
    return -1;
}

static void test_values(const std::vector<unsigned char>& bytes) {
    std::printf("数值检查\n");
    Loaded L;
    CHECK(load(bytes, &L));
    if (!L.m) return;
    mimus_model* m = L.m;
    float* P = mimus_param_values(m);
    int A = mimus_param_find(m, "A"), B = mimus_param_find(m, "B");
    int Rot = mimus_param_find(m, "Rot"), Fade = mimus_param_find(m, "Fade");
    CHECK(A >= 0 && B >= 0 && Rot >= 0 && Fade >= 0);
    CHECK(mimus_param_find(m, "Nope") == -1);
    CHECK(mimus_mesh_count(m) == 8);
    CHECK_NEAR(mimus_canvas_width(m), 400);

    int plain = mesh_index(m, "m_plain"), piv = mesh_index(m, "m_piv");
    int piv2 = mesh_index(m, "m_piv2"), lat = mesh_index(m, "m_lat");
    int pil = mesh_index(m, "m_pil"), fade = mesh_index(m, "m_fade");
    CHECK(plain >= 0 && piv >= 0 && piv2 >= 0 && lat >= 0 && pil >= 0 && fade >= 0);

    // —— 默认值（init 时已经算过一次）——
    const float* p = mimus_mesh_positions(m, plain);
    CHECK_NEAR(p[0], 0); CHECK_NEAR(p[1], 0); CHECK_NEAR(p[2], 50);
    p = mimus_mesh_positions(m, piv);
    CHECK_NEAR(p[0], 110); CHECK_NEAR(p[1], 100);
    p = mimus_mesh_positions(m, piv2);          // (100,100) + (10,0) + 2×(1,0)
    CHECK_NEAR(p[0], 112); CHECK_NEAR(p[1], 100);
    p = mimus_mesh_positions(m, lat);
    CHECK_NEAR(p[0], 100); CHECK_NEAR(p[1], 100);
    CHECK_NEAR(p[2], 300); CHECK_NEAR(p[3], 100);   // 出界外推
    p = mimus_mesh_positions(m, pil);
    CHECK_NEAR(p[0], 105); CHECK_NEAR(p[1], 100);
    CHECK_NEAR(mimus_mesh_opacity(m, fade), 1);
    const uint32_t* order = mimus_render_order(m);
    CHECK(order[0] == (uint32_t)plain && order[7] == (uint32_t)fade);

    // —— 一个参数：走到四分之一 ——
    P[A] = 0.25f;
    mimus_update(m);
    p = mimus_mesh_positions(m, plain);
    CHECK_NEAR(p[0], 2.5f); CHECK_NEAR(p[1], 0);
    CHECK(mimus_mesh_changed(m, plain) == 1);
    CHECK(mimus_mesh_changed(m, piv) == 0);      // 和 A 无关的网格被跳过
    CHECK(mimus_mesh_changed(m, lat) == 1);      // 父变形器变了

    // —— 两个参数：四个角混合 ——
    P[A] = 0.5f; P[B] = 0.25f;
    mimus_update(m);
    p = mimus_mesh_positions(m, plain);
    CHECK_NEAR(p[0], 5); CHECK_NEAR(p[1], 5);

    // —— 叠加式关键形状：两个参数各加各的 ——
    {
        int add = mesh_index(m, "m_add"), padd = mesh_index(m, "m_pivadd");
        CHECK(add >= 0 && padd >= 0);
        P[A] = 1; P[B] = 0.5f;
        mimus_update(m);
        p = mimus_mesh_positions(m, add);
        CHECK_NEAR(p[0], 5); CHECK_NEAR(p[1], 3.5f);
        CHECK_NEAR(p[2], 15); CHECK_NEAR(p[3], 3.5f);
        p = mimus_mesh_positions(m, padd);        // 原点 (310,300)，转 90 度后 (10,0) → (0,10)
        CHECK_NEAR(p[0], 310); CHECK_NEAR(p[1], 310);
        P[A] = 0; P[B] = 0;
        mimus_update(m);
        p = mimus_mesh_positions(m, add);
        CHECK_NEAR(p[0], 0); CHECK_NEAR(p[1], 0);
        p = mimus_mesh_positions(m, padd);
        CHECK_NEAR(p[0], 310); CHECK_NEAR(p[1], 300);
    }

    // —— 格子被拉歪 ——
    P[A] = 1; P[B] = 0;
    mimus_update(m);
    p = mimus_mesh_positions(m, lat);
    CHECK_NEAR(p[0], 125); CHECK_NEAR(p[1], 125);
    order = mimus_render_order(m);               // m_plain 的顺序值变成 10，排到最后
    CHECK(order[7] == (uint32_t)plain && order[0] == (uint32_t)piv);

    // —— 旋转 90 度（y 向下，所以正角度在屏幕上是顺时针）——
    P[A] = 0; P[Rot] = 90;
    mimus_update(m);
    p = mimus_mesh_positions(m, piv);
    CHECK_NEAR(p[0], 100); CHECK_NEAR(p[1], 110);
    CHECK_NEAR(p[2], 90); CHECK_NEAR(p[3], 100);
    p = mimus_mesh_positions(m, piv2);
    CHECK_NEAR(p[0], 100); CHECK_NEAR(p[1], 112);
    P[Rot] = 45;                                  // 0 和 90 两个关键形状各取一半
    mimus_update(m);
    p = mimus_mesh_positions(m, piv);
    CHECK_NEAR(p[0], 100 + 10 * 0.70710678f); CHECK_NEAR(p[1], 100 + 10 * 0.70710678f);

    // —— 超出范围的值被夹住 ——
    P[Rot] = 1000;
    mimus_update(m);
    p = mimus_mesh_positions(m, piv);
    CHECK_NEAR(p[0], 100); CHECK_NEAR(p[1], 110);

    // —— 透明度：自己 × 组 × 父组 ——
    P[Fade] = 0.5f;
    float* G = mimus_group_opacities(m);
    int g0 = mimus_group_find(m, "g0");
    CHECK(g0 == 0);
    G[g0] = 0.5f;
    mimus_update(m);
    CHECK_NEAR(mimus_mesh_opacity(m, fade), 0.25f);
    CHECK_NEAR(mimus_mesh_opacity(m, plain), 1);

    // —— 不变的属性 ——
    CHECK(mimus_mesh_blend(m, pil) == MIMUS_BLEND_ADD);
    CHECK(mimus_mesh_mask_count(m, pil) == 1);
    CHECK(mimus_mesh_masks(m, pil)[0] == (uint32_t)plain);
    CHECK(mimus_mesh_index_count(m, plain) == 3);
    CHECK(mimus_mesh_indices(m, plain)[2] == 2);
    CHECK(mimus_mesh_multiply_color(m, plain) == 0xFFFFFFFFu);

    // —— NaN 不会让核心出错 ——
    P[A] = std::nanf("");
    mimus_update(m);
    p = mimus_mesh_positions(m, plain);
    CHECK(std::isfinite(p[0]));
}

// 把文件随机改坏，核心必须要么拒绝，要么正常运行；配合 ASan 检查越界。
static void test_corruption(const std::vector<unsigned char>& bytes) {
    std::printf("损坏文件检查\n");
    unsigned seed = 12345;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    int accepted = 0, rejected = 0;
    for (int iter = 0; iter < 40000; iter++) {
        std::vector<unsigned char> b = bytes;
        int edits = 1 + (int)(rnd() % 4);
        for (int e = 0; e < edits; e++) {
            size_t pos = rnd() % b.size();
            switch (rnd() % 4) {
                case 0: b[pos] = (unsigned char)rnd(); break;
                case 1: b[pos] ^= (unsigned char)(1u << (rnd() % 8)); break;
                case 2: b[pos] = 0xFF; break;
                default: b[pos] = 0; break;
            }
        }
        if (iter % 7 == 0) b.resize(rnd() % (b.size() + 1));   // 截断
        Loaded L;
        if (b.empty() || !load(b, &L)) { rejected++; continue; }
        accepted++;
        float* P = mimus_param_values(L.m);
        for (int k = 0; k < 3; k++) {
            for (uint32_t i = 0; i < mimus_param_count(L.m); i++)
                P[i] = (float)(rnd() % 2000) / 10.0f - 100.0f;
            mimus_update(L.m);
            // 把所有输出读一遍
            volatile float sink = 0;
            for (uint32_t i = 0; i < mimus_mesh_count(L.m); i++) {
                const float* pos = mimus_mesh_positions(L.m, i);
                for (uint32_t v = 0; v < mimus_mesh_vertex_count(L.m, i) * 2; v++) sink = sink + pos[v];
                const uint16_t* idx = mimus_mesh_indices(L.m, i);
                for (uint32_t v = 0; v < mimus_mesh_index_count(L.m, i); v++) sink = sink + idx[v];
                const uint32_t* mk = mimus_mesh_masks(L.m, i);
                for (uint32_t v = 0; v < mimus_mesh_mask_count(L.m, i); v++) sink = sink + (float)mk[v];
                sink = sink + (float)std::strlen(mimus_mesh_name(L.m, i));
                CHECK(mimus_render_order(L.m)[i] < mimus_mesh_count(L.m));
            }
        }
    }
    std::printf("  改坏 40000 次：拒绝 %d，接受并正常运行 %d\n", rejected, accepted);
    CHECK(rejected > 0 && accepted > 0);
}

// 封装文件：正确的能解开且内容一致；任何改动、类型不对、重复解封都必须被拒绝。
// 封装是 Python 的 cryptography 库做的，核心用自己的实现解，所以这也在交叉验证加密算法。
static void test_seal(const std::vector<unsigned char>& plain, const char* sealed_path,
                      const char* blob_plain_path, const char* blob_sealed_path) {
    std::printf("封装文件检查\n");
    std::vector<unsigned char> sealed = read_file(sealed_path);
    CHECK(sealed.size() == plain.size() + 48);
    if (sealed.size() != plain.size() + 48) return;

    auto copy = [](const std::vector<unsigned char>& v) {
        void* p = std::malloc(v.size() + 8);
        std::memcpy(p, v.data(), v.size());
        return (unsigned char*)p;
    };
    uint32_t n = (uint32_t)sealed.size();

    unsigned char* a = copy(sealed);
    CHECK(mimus_validate(a, n) == MIMUS_ERR_SEAL);              // 没解封就拿去用
    CHECK(mimus_unseal(a, n, MIMUS_KIND_TEXTURE) == 0);          // 类型不对
    CHECK(mimus_unseal(a, n, MIMUS_KIND_MODEL) == plain.size());
    CHECK(std::memcmp(a + MIMUS_SEAL_HEADER, plain.data(), plain.size()) == 0);
    CHECK(mimus_validate(a, n) == MIMUS_OK);
    uint32_t need = mimus_model_memory_size(a, n);
    void* mem = std::malloc(need ? need : 8);
    mimus_model* m = mimus_model_init(a, n, mem, need);
    CHECK(m != nullptr);
    if (m) CHECK(mimus_mesh_count(m) == 8);
    CHECK(mimus_unseal(a, n, MIMUS_KIND_MODEL) == 0);            // 不能解封第二次
    std::free(mem);
    std::free(a);

    // 明文前面伪造一个文件头，冒充“已经解封过”的文件
    std::vector<unsigned char> fake(sealed.begin(), sealed.begin() + 32);
    fake.insert(fake.end(), plain.begin(), plain.end());
    fake.insert(fake.end(), 16, 0);
    fake[24] = 1;
    unsigned char* f = copy(fake);
    CHECK(mimus_validate(f, (uint32_t)fake.size()) == MIMUS_ERR_SEAL);
    std::free(f);

    // 改任何一个比特都必须被拒绝
    unsigned seed = 777;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    int accepted = 0;
    for (int i = 0; i < 3000; i++) {
        std::vector<unsigned char> b = sealed;
        b[rnd() % b.size()] ^= (unsigned char)(1u << (rnd() % 8));
        unsigned char* c = copy(b);
        if (mimus_unseal(c, n, MIMUS_KIND_MODEL) != 0) accepted++;
        std::free(c);
    }
    std::printf("  改动 3000 次，被接受 %d 次\n", accepted);
    CHECK(accepted == 0);
    for (uint32_t cut : {0u, 10u, 47u, 48u, n - 1}) {            // 截断
        unsigned char* c = copy(sealed);
        CHECK(mimus_unseal(c, cut, MIMUS_KIND_MODEL) == 0);
        std::free(c);
    }

    // 较大的数据（贴图）：解出来要和原文件逐字节一致
    std::vector<unsigned char> bp = read_file(blob_plain_path), bs = read_file(blob_sealed_path);
    CHECK(!bp.empty() && bs.size() == bp.size() + 48);
    if (!bp.empty() && bs.size() == bp.size() + 48) {
        unsigned char* c = copy(bs);
        CHECK(mimus_unseal(c, (uint32_t)bs.size(), MIMUS_KIND_TEXTURE) == bp.size());
        CHECK(std::memcmp(c + MIMUS_SEAL_HEADER, bp.data(), bp.size()) == 0);
        std::free(c);
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("用法: test_core model.mimus\n"); return 2; }
    std::vector<unsigned char> bytes = read_file(argv[1]);
    if (bytes.empty()) { std::printf("读不到 %s\n", argv[1]); return 2; }
    CHECK(mimus_version() == (0u << 16 | 1u << 8 | 0u));
    if (mimus_sealed_only()) {
        // 只接受封装文件的构建：明文模型必须被拒绝
        std::printf("只接受封装文件的构建\n");
        CHECK(mimus_validate(bytes.data(), (uint32_t)bytes.size()) == MIMUS_ERR_SEAL);
        CHECK(mimus_model_memory_size(bytes.data(), (uint32_t)bytes.size()) == 0);
        if (argc >= 5) test_seal(bytes, argv[2], argv[3], argv[4]);
        std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
        return g_fail ? 1 : 0;
    }
    CHECK(mimus_validate(bytes.data(), 3) == MIMUS_ERR_TOO_SMALL);
    test_values(bytes);
    test_corruption(bytes);
    if (argc >= 5) test_seal(bytes, argv[2], argv[3], argv[4]);
    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
