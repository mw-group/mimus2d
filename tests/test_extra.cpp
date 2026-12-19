// 粘合、颜色随参数变化的测试。用法： test_extra build/extra.mimus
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
    const float* pos(uint32_t mesh) const { return mimus_mesh_positions(m, mesh); }
    const float* col(uint32_t mesh) const { return mimus_mesh_color(m, mesh); }
};
enum { A, B, C, D, E };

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

    std::printf("粘合\n");
    {
        Model x(bytes);
        CHECK(x.m != nullptr);
        // 默认姿势：成对的顶点本来就满足间距，粘合什么都不改
        NEAR(x.pos(A)[2], 10); NEAR(x.pos(A)[3], 0); NEAR(x.pos(A)[4], 0); NEAR(x.pos(A)[5], 10);
        NEAR(x.pos(B)[0], 10); NEAR(x.pos(B)[1], 0); NEAR(x.pos(B)[2], 4); NEAR(x.pos(B)[3], 10);
        NEAR(x.pos(B)[4], 20); NEAR(x.pos(B)[5], 10);          // 没有参与粘合的顶点
        x.set("Rot", 90);
        // 轴心上的那一对始终重合，不动
        NEAR(x.pos(A)[2], 10); NEAR(x.pos(A)[3], 0); NEAR(x.pos(B)[0], 10); NEAR(x.pos(B)[1], 0);
        // 另一对：b 转到了 (0, -6)，按 w = 0.25 拉到一起并保持间距 (4, 0)
        NEAR(x.pos(A)[4], -1); NEAR(x.pos(A)[5], 6);
        NEAR(x.pos(B)[2], 3);  NEAR(x.pos(B)[3], 6);
        NEAR(x.pos(B)[2] - x.pos(A)[4], 4); NEAR(x.pos(B)[3] - x.pos(A)[5], 0);
        NEAR(x.pos(B)[4], 0);  NEAR(x.pos(B)[5], 10);          // 没粘的顶点只是跟着转
        CHECK(mimus_mesh_changed(x.m, A) && mimus_mesh_changed(x.m, B));   // a 自己没动，但被粘合带着变了
        // 只改别的参数：不能在已经粘过的结果上再粘一次
        for (int i = 0; i < 5; i++) { x.set("Shift", i * 0.2f); x.set("Other", i * 0.2f); }
        NEAR(x.pos(A)[4], -1); NEAR(x.pos(A)[5], 6); NEAR(x.pos(B)[2], 3); NEAR(x.pos(B)[3], 6);
        x.set("Rot", 45); x.set("Rot", 90);
        NEAR(x.pos(A)[4], -1); NEAR(x.pos(A)[5], 6);
        x.set("Rot", 0);
        NEAR(x.pos(A)[4], 0);  NEAR(x.pos(A)[5], 10); NEAR(x.pos(B)[2], 4); NEAR(x.pos(B)[3], 10);
        // 力度一半、w = 0：c 不动，d 朝 c 走一半；力度 0 的那一组不起作用
        x.set("Shift", 1);
        NEAR(x.pos(C)[0], 58); NEAR(x.pos(C)[1], 50);
        NEAR(x.pos(D)[0], 54); NEAR(x.pos(D)[1], 50);
        NEAR(x.pos(D)[2], 60); NEAR(x.pos(A)[0], 0);
        x.set("Shift", 0);
        NEAR(x.pos(D)[0], 50);
    }

    std::printf("颜色随参数变化\n");
    {
        Model x(bytes);
        const float white[6] = {1, 1, 1, 0, 0, 0};
        for (int j = 0; j < 6; j++) NEAR(x.col(A)[j], white[j]);          // 没写颜色的网格
        NEAR(x.col(D)[0], 1); NEAR(x.col(D)[1], 0.8f); NEAR(x.col(D)[2], 1);   // 固定的颜色
        NEAR(x.col(D)[3], 0); NEAR(x.col(D)[5], 0.2f);
        x.set("Tint", 1);
        NEAR(x.col(D)[0], 0.2f); NEAR(x.col(D)[1], 0.8f); NEAR(x.col(D)[5], 0.2f);
        x.set("Tint", 0.5f);
        NEAR(x.col(D)[0], 0.6f);
        x.set("Glow", 1);                                                 // 两组叠加
        NEAR(x.col(D)[0], 0.6f); NEAR(x.col(D)[1], 0.4f); NEAR(x.col(D)[5], 0.6f);
        x.set("Tint", 0); x.set("Glow", 0);
        NEAR(x.col(D)[0], 1); NEAR(x.col(D)[1], 0.8f); NEAR(x.col(D)[5], 0.2f);
        CHECK(mimus_mesh_color(x.m, 999) == nullptr);
        x.set("Tint", std::nanf("")); x.set("Glow", 1e30f);
        for (int j = 0; j < 6; j++) CHECK(x.col(D)[j] >= 0 && x.col(D)[j] <= 1);
    }

    std::printf("损坏的文件\n");
    {
        uint32_t rng = 777, accepted = 0, rejected = 0;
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
                    x.P[i] = mimus_param_min(x.m, i) + (mimus_param_max(x.m, i) - mimus_param_min(x.m, i)) * (float)(next() % 101) / 100;
                mimus_update(x.m);
                float sum = 0;
                for (uint32_t i = 0; i < mimus_mesh_count(x.m); i++) {
                    for (uint32_t v = 0; v < mimus_mesh_vertex_count(x.m, i) * 2; v++) sum += mimus_mesh_positions(x.m, i)[v];
                    for (int j = 0; j < 6; j++) sum += mimus_mesh_color(x.m, i)[j];
                }
                (void)sum;
            }
        }
        std::printf("  %u 个被拒绝，%u 个被接受并运行\n", rejected, accepted);
        CHECK(rejected > 1000 && accepted > 1000);
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
