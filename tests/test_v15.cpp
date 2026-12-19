// 1.5 增加的功能的测试。用法： test_v15 build/v15.mimus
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
#define NEAR(a, b) do { float va = (a), vb = (b); if (!near(va, vb)) std::printf("    %s = %g，应为 %g\n", #a, va, vb); check(near(va, vb), #a " ≈ " #b, __LINE__); } while (0)

struct Model {
    void* data = nullptr; void* mem = nullptr; mimus_model* m = nullptr;
    float* P = nullptr;
    explicit Model(const std::vector<unsigned char>& bytes) {
        data = std::malloc(bytes.size() + 8);
        std::memcpy(data, bytes.data(), bytes.size());
        uint32_t need = mimus_model_memory_size(data, (uint32_t)bytes.size());
        mem = std::malloc(need ? need : 8);
        m = mimus_model_init(data, (uint32_t)bytes.size(), mem, need);
        if (m) P = mimus_param_values(m);
    }
    ~Model() { std::free(data); std::free(mem); }
    void set(const char* n, float v) { P[mimus_param_find(m, n)] = v; mimus_update(m); }
    float x(uint32_t mesh) const { return mimus_mesh_positions(m, mesh)[0]; }
    float y(uint32_t mesh) const { return mimus_mesh_positions(m, mesh)[1]; }
    int at(uint32_t mesh) const {       // 这个网格排在第几个画
        for (uint32_t i = 0; i < mimus_mesh_count(m); i++) if (mimus_render_order(m)[i] == mesh) return (int)i;
        return -1;
    }
};
enum { SMOOTH, LINEAR, WHEEL, FLIPX, FLIPY, CULLED, X1, X2, Y, Z, LOW, TOP };

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::vector<unsigned char> bytes;
    if (FILE* f = std::fopen(argv[1], "rb")) {
        std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
        bytes.resize((size_t)n);
        if (std::fread(bytes.data(), 1, (size_t)n, f) != (size_t)n) bytes.clear();
        std::fclose(f);
    }
    if (bytes.empty()) return 2;

    std::printf("平滑插值\n");
    {
        Model a(bytes);
        CHECK(a.m != nullptr);
        // 关键值上必须正好等于关键形状
        for (float v : {-1.0f, 0.0f, 1.0f}) { a.set("S", v); NEAR(a.x(SMOOTH), v * v); a.set("L", v); NEAR(a.x(LINEAR), v * v); }
        a.set("S", 0.5f); a.set("L", 0.5f);
        NEAR(a.x(SMOOTH), 0.375f);          // 真实值 0.25；折线给 0.5
        NEAR(a.x(LINEAR), 0.5f);
        a.set("S", -0.5f); NEAR(a.x(SMOOTH), 0.375f);                    // 左右对称
        // 经过中间的关键值时不折：很靠近 0 的地方几乎是平的（折线在这里斜率是 1）
        a.set("S", 0.02f); float r = a.x(SMOOTH); a.set("S", -0.02f); float l = a.x(SMOOTH);
        CHECK(r < 0.002f && l < 0.002f && r >= 0 && l >= 0);
        a.set("L", 0.02f); NEAR(a.x(LINEAR), 0.02f);
        // 全程连续，而且比折线更接近真实的抛物线
        float prev = 1, worst_s = 0, worst_l = 0, jump = 0;
        for (int i = -100; i <= 100; i++) {
            float v = i / 100.0f;
            a.set("S", v); a.set("L", v);
            worst_s = std::fmax(worst_s, std::fabs(a.x(SMOOTH) - v * v));
            worst_l = std::fmax(worst_l, std::fabs(a.x(LINEAR) - v * v));
            jump = std::fmax(jump, std::fabs(a.x(SMOOTH) - prev));
            prev = a.x(SMOOTH);
        }
        std::printf("  和真实抛物线的最大偏差：平滑 %.3f，折线 %.3f\n", worst_s, worst_l);
        CHECK(worst_s < worst_l * 0.6f && jump < 0.03f);
        // 和另一根折线的轴一起用：权重加起来仍然是 1
        a.set("S", 0.5f); a.set("T", 0.5f);
        NEAR(a.y(SMOOTH), 2.5f); NEAR(mimus_mesh_positions(a.m, SMOOTH)[2], 10); NEAR(a.x(SMOOTH), 0.375f);
        a.set("S", 5); NEAR(a.x(SMOOTH), 1);        // 超出范围：停在两端
        NEAR(mimus_mesh_opacity(a.m, SMOOTH), 1);
    }

    std::printf("循环参数、翻转、背面剔除\n");
    {
        Model a(bytes);
        a.set("Ang", 90);  NEAR(a.x(WHEEL), 90);
        a.set("Ang", 370); NEAR(a.x(WHEEL), 10);
        a.set("Ang", -10); NEAR(a.x(WHEEL), 350);
        a.set("Ang", 725); NEAR(a.x(WHEEL), 5);
        a.set("Ang", std::nanf("")); CHECK(std::isfinite(a.x(WHEEL)));
        a.set("Ang", 1e38f); CHECK(std::isfinite(a.x(WHEEL)));
        a.set("S", 3); NEAR(a.x(SMOOTH), 1);         // 没标循环的参数照旧停在两端
        NEAR(a.x(FLIPX), 15); NEAR(a.y(FLIPX), 23);  // 原点 (20, 20)，自己的 (5, 3) 左右翻转
        NEAR(a.x(FLIPY), 25); NEAR(a.y(FLIPY), 17);
        CHECK((mimus_mesh_flags(a.m, CULLED) & MIMUS_MESH_CULL) != 0 && (mimus_mesh_flags(a.m, FLIPX) & MIMUS_MESH_CULL) == 0);
        const uint16_t* ix = mimus_mesh_indices(a.m, CULLED);
        const float* p = mimus_mesh_positions(a.m, CULLED);
        float cross = (p[ix[1] * 2] - p[ix[0] * 2]) * (p[ix[2] * 2 + 1] - p[ix[0] * 2 + 1]) -
                      (p[ix[1] * 2 + 1] - p[ix[0] * 2 + 1]) * (p[ix[2] * 2] - p[ix[0] * 2]);
        CHECK(cross > 0);                            // 编译器把三角形整理成了顺时针
    }

    std::printf("组的绘制顺序\n");
    {
        Model a(bytes);
        // 组 gA 的顺序值是 10：组里的 x2(1)、x1(5) 排在一起，位于 y(20)、z(30) 之前
        CHECK(a.at(X2) + 1 == a.at(X1) && a.at(X1) < a.at(Y) && a.at(Y) < a.at(Z));
        CHECK(a.at(CULLED) < a.at(X2));              // 顺序值 -5 的网格在最前面
        a.set("Ord", 1);                             // 组的顺序值变成 40：整组移到 z 之后
        CHECK(a.at(Y) < a.at(Z) && a.at(Z) < a.at(X2) && a.at(X2) + 1 == a.at(X1));
        a.set("Ord", 0.5f);                          // 25：在 y 和 z 之间
        CHECK(a.at(Y) < a.at(X2) && a.at(X2) + 1 == a.at(X1) && a.at(X1) < a.at(Z));
        a.set("Ord", 0);
        CHECK(a.at(X1) < a.at(Y));
    }

    std::printf("点击区域、自定义数据\n");
    {
        Model a(bytes);
        CHECK(mimus_hit_count(a.m) == 2);
        CHECK(std::strcmp(mimus_hit_name(a.m, 0), "body") == 0 && mimus_hit_mesh(a.m, 1) == TOP);
        CHECK(mimus_hit_test(a.m, 62, 62) == 1);     // 两个都盖住：取上面的 head
        CHECK(mimus_hit_test(a.m, 75, 62) == 0);     // 只有 body
        CHECK(mimus_hit_test(a.m, 90, 90) == -1 && mimus_hit_test(a.m, 5, 5) == -1);
        CHECK(mimus_hit_test(a.m, std::nanf(""), 0) == -1 && mimus_hit_test(a.m, 1e30f, 1e30f) == -1);
        a.set("Hide", 1);                            // head 完全透明后不再挡住下面的
        CHECK(mimus_hit_test(a.m, 62, 62) == 0);
        CHECK(mimus_hit_name(a.m, 9) == nullptr);

        CHECK(std::strcmp(mimus_user_data(a.m, MIMUS_USER_MODEL, 0, "author"), "metaware") == 0);
        CHECK(std::strcmp(mimus_user_data(a.m, MIMUS_USER_MODEL, 0, "note"), "测试") == 0);
        CHECK(std::strcmp(mimus_user_data(a.m, MIMUS_USER_PARAM, 0, "label"), "平滑") == 0);
        CHECK(std::strcmp(mimus_user_data(a.m, MIMUS_USER_GROUP, 2, "k"), "v") == 0);
        CHECK(std::strcmp(mimus_user_data(a.m, MIMUS_USER_MESH, CULLED, "tag"), "cloth") == 0);
        CHECK(mimus_user_data(a.m, MIMUS_USER_MESH, CULLED, "none") == nullptr);
        CHECK(mimus_user_data(a.m, MIMUS_USER_PARAM, 1, "label") == nullptr && mimus_user_data(a.m, 0, 0, nullptr) == nullptr);
        CHECK(mimus_user_count(a.m) == 5 && mimus_user_key(a.m, 99) == nullptr);
    }

    std::printf("损坏的文件\n");
    {
        uint32_t rng = 4242, accepted = 0, rejected = 0;
        auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
        for (int it = 0; it < 30000; it++) {
            std::vector<unsigned char> bad = bytes;
            int edits = 1 + (int)(next() % 3);
            for (int e = 0; e < edits; e++) {
                size_t p = next() % bad.size();
                uint32_t how = next() % 4;
                bad[p] = how == 0 ? 0xFF : how == 1 ? 0 : how == 2 ? (unsigned char)(bad[p] ^ (1u << (next() % 8))) : (unsigned char)next();
            }
            Model x(bad);
            if (!x.m) { rejected++; continue; }
            accepted++;
            for (int f = 0; f < 4; f++) {
                for (uint32_t i = 0; i < mimus_param_count(x.m); i++)
                    x.P[i] = mimus_param_min(x.m, i) + (mimus_param_max(x.m, i) - mimus_param_min(x.m, i)) * ((float)(next() % 141) - 20) / 100;
                mimus_update(x.m);
                float sum = 0;
                for (uint32_t i = 0; i < mimus_mesh_count(x.m); i++)
                    for (uint32_t v = 0; v < mimus_mesh_vertex_count(x.m, i) * 2; v++) sum += mimus_mesh_positions(x.m, i)[v];
                sum += (float)mimus_hit_test(x.m, (float)(next() % 100), (float)(next() % 100));
                for (uint32_t i = 0; i < mimus_user_count(x.m); i++) sum += (float)std::strlen(mimus_user_key(x.m, i)) + (float)std::strlen(mimus_user_value(x.m, i));
                for (uint32_t i = 0; i < mimus_hit_count(x.m); i++) sum += (float)std::strlen(mimus_hit_name(x.m, i));
                (void)sum;
            }
        }
        std::printf("  %u 个被拒绝，%u 个被接受并运行\n", rejected, accepted);
        CHECK(rejected > 1000 && accepted > 1000);
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
