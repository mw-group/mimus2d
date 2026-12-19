// 1.6 增加的功能的测试：姿势切换、元音口型、材质。用法： test_v16 build/v16.mimus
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
static bool near(float a, float b, float eps = 2e-3f) { return std::fabs(a - b) <= eps; }
#define NEAR(a, b) do { float va = (a), vb = (b); if (!near(va, vb)) std::printf("    %s = %g，应为 %g\n", #a, va, vb); check(near(va, vb), #a " ≈ " #b, __LINE__); } while (0)

struct Model {
    void* data = nullptr; void* mem = nullptr; mimus_model* m = nullptr;
    explicit Model(const std::vector<unsigned char>& bytes) {
        data = std::malloc(bytes.size() + 8);
        std::memcpy(data, bytes.data(), bytes.size());
        uint32_t need = mimus_model_memory_size(data, (uint32_t)bytes.size());
        mem = std::malloc(need ? need : 8);
        m = mimus_model_init(data, (uint32_t)bytes.size(), mem, need);
    }
    ~Model() { std::free(data); std::free(mem); }
    void run(float seconds, float fps = 120) {
        int frames = (int)std::lround(seconds * fps);
        for (int i = 0; i < frames; i++) { mimus_advance(m, 1.0f / fps); mimus_update(m); }
    }
    float op(uint32_t mesh) const { return mimus_mesh_opacity(m, mesh); }
    float fin(const char* n) const { return mimus_param_final(m)[mimus_param_find(m, n)]; }
};
enum { DOWN, UP, SIDE, HAT, FREE };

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

    std::printf("姿势切换\n");
    {
        Model a(bytes);
        CHECK(a.m != nullptr);
        CHECK(mimus_pose_count(a.m) == 2 && mimus_pose_find(a.m, "hat") == 1 && mimus_pose_find(a.m, "x") == -1);
        CHECK(mimus_pose_option_count(a.m, 0) == 3 && std::strcmp(mimus_pose_option_name(a.m, 0, 1), "up") == 0);
        CHECK(mimus_pose_option_name(a.m, 0, 3) == nullptr && mimus_pose_name(a.m, 5) == nullptr);
        // 一开始：默认的那个直接显示，其余不显示；默认写了 null 的都不显示
        NEAR(a.op(DOWN), 1); NEAR(a.op(UP), 0); NEAR(a.op(SIDE), 0); NEAR(a.op(HAT), 0); NEAR(a.op(FREE), 1);
        CHECK(mimus_pose_current(a.m, 0) == 0 && mimus_pose_current(a.m, 1) == -1);
        mimus_pose_set(a.m, 0, 1, -1);                    // 换成 up，0.5 秒
        a.run(0.25f);
        NEAR(a.op(DOWN), 0.5f); NEAR(a.op(UP), 0.5f); NEAR(a.op(SIDE), 0);     // 一半：一个淡出一个淡入
        a.run(0.3f);
        NEAR(a.op(DOWN), 0); NEAR(a.op(UP), 1);
        mimus_pose_set(a.m, 0, 2, 0.2f);                  // 换成 side：这个组自己的透明度是 0.5，两者相乘
        a.run(0.3f);
        NEAR(a.op(UP), 0); NEAR(a.op(SIDE), 0.5f);
        mimus_pose_set(a.m, 0, -1, 0);                    // 都不显示，立刻
        a.run(0.05f);
        NEAR(a.op(DOWN), 0); NEAR(a.op(UP), 0); NEAR(a.op(SIDE), 0);
        mimus_pose_set(a.m, 1, 0, -1); a.run(0.3f); NEAR(a.op(HAT), 1);
        mimus_pose_set(a.m, 1, 99, -1); a.run(0.3f); NEAR(a.op(HAT), 0);       // 不存在的选项 = 都不显示
        // 快速来回切，透明度始终在 0..1，而且同一时间不会两个都接近全显
        float worst = 0;
        for (int i = 0; i < 60; i++) {
            mimus_pose_set(a.m, 0, i % 3, 0.3f); a.run(0.04f);
            worst = std::fmax(worst, a.op(DOWN) + a.op(UP));
            CHECK(a.op(DOWN) >= 0 && a.op(DOWN) <= 1 && a.op(UP) >= 0 && a.op(UP) <= 1);
        }
        CHECK(worst <= 1.3f);
        mimus_pose_set(a.m, 99, 0, 0); mimus_pose_set(a.m, 0, 0, std::nanf(""));
        a.run(1.0f); NEAR(a.op(DOWN), 1);
        mimus_group_opacities(a.m)[0] = 0.4f; a.run(0.05f); NEAR(a.op(DOWN), 0.4f);   // 宿主自己写的透明度照样生效
    }

    std::printf("元音口型\n");
    {
        Model a(bytes);
        a.run(0.3f); NEAR(a.fin("Open"), 0); NEAR(a.fin("Form"), 0);
        mimus_set_vowel(a.m, MIMUS_VOWEL_A, 1); a.run(0.4f);
        NEAR(a.fin("Open"), 0.9f); NEAR(a.fin("Form"), 0);
        mimus_set_vowel(a.m, MIMUS_VOWEL_I, 1); a.run(0.4f);
        NEAR(a.fin("Open"), 0.3f); NEAR(a.fin("Form"), 0.8f);
        mimus_set_vowel(a.m, MIMUS_VOWEL_U, 0.5f); a.run(0.4f);
        NEAR(a.fin("Open"), 0); NEAR(a.fin("Form"), -0.4f);
        mimus_set_vowel(a.m, MIMUS_VOWEL_E, 1); a.run(0.4f);      // 模型没给 え 的数据：回到闭嘴
        NEAR(a.fin("Open"), 0); NEAR(a.fin("Form"), 0);
        mimus_set_vowel(a.m, MIMUS_VOWEL_NONE, 0); a.run(0.4f);
        NEAR(a.fin("Open"), 0);
        // 换元音是渐变的，不会跳
        float prev = a.fin("Open"), jump = 0;
        mimus_set_vowel(a.m, MIMUS_VOWEL_A, 1);
        for (int i = 0; i < 60; i++) { a.run(1.0f / 120); jump = std::fmax(jump, std::fabs(a.fin("Open") - prev)); prev = a.fin("Open"); }
        CHECK(jump < 0.15f);       // 约 0.1 秒换完；真的跳变会一下走 0.9
        mimus_set_vowel(a.m, 0, 0); a.run(0.4f);
        // 有语音音量、没有指定元音时：还是按音量开合（原来的口型）
        mimus_set_mouth(a.m, 1); a.run(0.4f); NEAR(a.fin("Open"), 1.0f); NEAR(a.fin("Form"), 0);
        mimus_set_vowel(a.m, MIMUS_VOWEL_O, 1); a.run(0.4f); NEAR(a.fin("Open"), 0.7f);   // 指定了元音：由元音负责，不重复张嘴
        mimus_set_vowel(a.m, 0, 0); mimus_set_mouth(a.m, -1); a.run(0.4f);
        // 自动说话：元音会换（Form 有正有负），嘴有开有合
        mimus_set_talking(a.m, 1);
        float fmin = 0, fmax = 0, omax = 0;
        for (int i = 0; i < 1200; i++) { a.run(1.0f / 120); fmin = std::fmin(fmin, a.fin("Form")); fmax = std::fmax(fmax, a.fin("Form")); omax = std::fmax(omax, a.fin("Open")); }
        CHECK(fmin < -0.2f && fmax > 0.2f && omax > 0.4f && omax <= 1.0f);
        mimus_set_talking(a.m, 0); a.run(0.5f); NEAR(a.fin("Open"), 0); NEAR(a.fin("Form"), 0);
        mimus_set_vowel(a.m, 99, std::nanf("")); a.run(0.2f); CHECK(std::isfinite(a.fin("Open")));
    }

    std::printf("材质\n");
    {
        Model a(bytes);
        CHECK(mimus_material_count(a.m) == 2);
        CHECK(mimus_mesh_material(a.m, UP) == 0 && mimus_mesh_material(a.m, HAT) == 1 && mimus_mesh_material(a.m, DOWN) == -1);
        CHECK(mimus_mesh_material(a.m, 999) == -1);
        CHECK(std::strcmp(mimus_material_name(a.m, 0), "glow") == 0 && std::strcmp(mimus_material_shader(a.m, 0), "sweep") == 0);
        CHECK(std::strcmp(mimus_material_shader(a.m, 1), "plain") == 0);     // 没写着色器名：用材质自己的名字
        CHECK(mimus_material_param_count(a.m, 0) == 3 && mimus_material_param_count(a.m, 1) == 0);
        NEAR(mimus_material_params(a.m, 0)[0], 0.25f); NEAR(mimus_material_params(a.m, 0)[2], -2);
        CHECK(mimus_material_name(a.m, 9) == nullptr && mimus_material_params(a.m, 9) == nullptr);
    }

    std::printf("损坏的文件\n");
    {
        uint32_t rng = 31337, accepted = 0, rejected = 0;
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
            unsigned long sum = 0;
            for (uint32_t i = 0; i < mimus_pose_count(x.m); i++) {
                sum += std::strlen(mimus_pose_name(x.m, i));
                for (uint32_t k = 0; k < mimus_pose_option_count(x.m, i); k++) sum += std::strlen(mimus_pose_option_name(x.m, i, k));
                mimus_pose_set(x.m, i, (int32_t)(next() % 5) - 1, 0.05f);
            }
            for (uint32_t i = 0; i < mimus_material_count(x.m); i++) {
                sum += std::strlen(mimus_material_name(x.m, i)) + std::strlen(mimus_material_shader(x.m, i));
                for (uint32_t k = 0; k < mimus_material_param_count(x.m, i); k++) sum += (unsigned long)(mimus_material_params(x.m, i)[k] != 0);
            }
            for (uint32_t i = 0; i < mimus_mesh_count(x.m); i++) sum += (unsigned long)(mimus_mesh_material(x.m, i) + 1);
            mimus_set_vowel(x.m, next() % 6, 1); mimus_set_talking(x.m, 1);
            for (int f = 0; f < 5; f++) { mimus_advance(x.m, 0.07f); mimus_update(x.m); }
            (void)sum;
        }
        std::printf("  %u 个被拒绝，%u 个被接受并运行\n", rejected, accepted);
        CHECK(rejected > 1000 && accepted > 1000);
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
