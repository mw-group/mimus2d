// 动作和表情的测试。用法： test_motion build/motion.mimus
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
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
    float* P = nullptr;
    std::vector<std::string> events;
    float max_jump = 0;       // 参数 A 相邻两帧之间最大跳了多少
    explicit Model(const std::vector<unsigned char>& bytes) {
        data = std::malloc(bytes.size() + 8);
        std::memcpy(data, bytes.data(), bytes.size());
        uint32_t need = mimus_model_memory_size(data, (uint32_t)bytes.size());
        mem = std::malloc(need ? need : 8);
        m = mimus_model_init(data, (uint32_t)bytes.size(), mem, need);
        if (m) P = mimus_param_values(m);
    }
    ~Model() { std::free(data); std::free(mem); }
    int mo(const char* n) const { return mimus_motion_find(m, n); }
    float fin(const char* n) const { return mimus_param_final(m)[mimus_param_find(m, n)]; }
    void run(float seconds, float fps = 120) {
        int frames = (int)std::lround(seconds * fps);
        for (int i = 0; i < frames; i++) {
            float before = fin("A");
            mimus_advance(m, 1.0f / fps);
            for (uint32_t k = 0; k < mimus_event_count(m); k++) events.push_back(mimus_event_name(m, k));
            mimus_update(m);
            max_jump = std::fmax(max_jump, std::fabs(fin("A") - before));
        }
    }
    std::string ev() const { std::string s; for (auto& e : events) s += e + " "; return s; }
};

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
    const uint32_t N = MIMUS_PRIORITY_NORMAL, I = MIMUS_PRIORITY_IDLE, F = MIMUS_PRIORITY_FORCE;

    std::printf("查询\n");
    {
        Model a(bytes);
        CHECK(a.m != nullptr);
        CHECK(mimus_motion_count(a.m) == 9);
        CHECK(a.mo("lin") == 0 && a.mo("没有") == -1 && mimus_motion_find(a.m, nullptr) == -1);
        CHECK(std::strcmp(mimus_motion_name(a.m, 2), "loop") == 0 && mimus_motion_name(a.m, 99) == nullptr);
        NEAR(mimus_motion_duration(a.m, 0), 2.0f);
        CHECK(mimus_motion_loops(a.m, 2) == 1 && mimus_motion_loops(a.m, 0) == 0);
        CHECK(mimus_expression_count(a.m) == 2 && mimus_expression_find(a.m, "angry") == 1);
        CHECK(mimus_motion_current(a.m, 0) == -1 && mimus_expression_current(a.m) == -1);
        a.P[0] = 0.7f; a.run(0.5f);
        NEAR(a.fin("A"), 0.7f);                       // 没播动作时完全是宿主的值
        NEAR(mimus_model_opacity(a.m), 1.0f);
    }

    std::printf("曲线：直线、阶梯、贝塞尔，事件\n");
    {
        Model a(bytes);
        CHECK(mimus_motion_play(a.m, 0, a.mo("lin"), N) == 1);
        a.run(0.5f);  NEAR(a.fin("A"), 0.5f);  NEAR(a.fin("B"), 2.0f);
        a.run(0.25f); NEAR(a.fin("A"), 0.75f);
        a.run(0.5f);  NEAR(a.fin("A"), 0.5f);  NEAR(a.fin("B"), 5.0f);   // t = 1.25：1 → -1 走了四分之一
        NEAR(mimus_motion_time(a.m, 0), 1.25f);
        a.run(0.5f);  NEAR(a.fin("A"), -0.5f);
        a.run(0.5f);                                                     // 播完：回到宿主的值
        NEAR(a.fin("A"), 0.0f); NEAR(a.fin("B"), 0.0f);
        CHECK(mimus_motion_current(a.m, 0) == -1);
        CHECK(a.ev() == "start mid end ");
        if (a.ev() != "start mid end ") std::printf("    事件: %s\n", a.ev().c_str());

        Model b(bytes);
        mimus_motion_play(b.m, 0, b.mo("bez"), N);
        b.run(0.25f); NEAR(b.fin("C"), 0.105893f); NEAR(b.fin("A"), 0.3125f);
        float q1 = b.fin("C");
        b.run(0.25f); NEAR(b.fin("C"), 0.5f);     NEAR(b.fin("A"), 1.0f);
        b.run(0.25f); NEAR(b.fin("C"), 0.894107f); NEAR(b.fin("C") + q1, 1.0f);   // 对称
    }

    std::printf("淡入淡出，按曲线单独设\n");
    {
        Model a(bytes);
        mimus_motion_play(a.m, 0, a.mo("fade"), N);
        a.run(0.25f); NEAR(a.fin("A"), 0.5f);
        a.run(0.75f); NEAR(a.fin("A"), 1.0f);
        a.run(0.75f); NEAR(a.fin("A"), 0.5f);     // t = 1.75：离结束还有 0.25 秒，淡出到一半
        a.run(0.3f);  NEAR(a.fin("A"), 0.0f);
        CHECK(a.max_jump < 0.03f);                // 全程没有跳变

        Model b(bytes);
        mimus_motion_play(b.m, 0, b.mo("percurve"), N);
        b.run(0.25f); NEAR(b.fin("A"), 0.5f); NEAR(b.fin("C"), 1.0f);   // C 这条曲线不要淡入
        b.run(1.5f);  NEAR(b.fin("A"), 0.5f); NEAR(b.fin("C"), 1.0f);   // 也不要淡出
    }

    std::printf("循环\n");
    {
        Model a(bytes);
        mimus_motion_play(a.m, 0, a.mo("loop"), N);
        a.run(3.2f);
        NEAR(a.fin("A"), 1.0f);                   // 循环的动作只在开头淡入一次
        CHECK(mimus_motion_current(a.m, 0) == a.mo("loop"));
        CHECK(mimus_motion_time(a.m, 0) >= 0 && mimus_motion_time(a.m, 0) < 1.0f);
        NEAR(mimus_motion_time(a.m, 0), 0.2f);
        CHECK(a.ev() == "tick tick tick ");
        mimus_motion_stop(a.m, 0, 0.4f);
        a.run(0.2f); NEAR(a.fin("A"), 0.5f);      // 0.4 秒淡出，走了一半
        a.run(0.3f); NEAR(a.fin("A"), 0.0f);
        CHECK(mimus_motion_current(a.m, 0) == -1);
        CHECK(a.max_jump < 0.04f);                // 0.4 秒淡出最快每帧走 0.031
    }

    std::printf("优先级、排队、待机\n");
    {
        Model a(bytes);
        CHECK(mimus_motion_play(a.m, 0, a.mo("fade"), N) == 1);
        CHECK(mimus_motion_play(a.m, 0, a.mo("neg"), N) == 0);     // 同级：拒绝
        CHECK(mimus_motion_play(a.m, 0, a.mo("neg"), I) == 0);     // 更低：拒绝
        CHECK(mimus_motion_current(a.m, 0) == a.mo("fade"));
        CHECK(mimus_motion_play(a.m, 0, a.mo("neg"), F) == 1);     // 强制：打断
        CHECK(mimus_motion_current(a.m, 0) == a.mo("neg"));
        CHECK(mimus_motion_play(a.m, 0, 999, F) == 0 && mimus_motion_play(a.m, 99, 0, F) == 0);
        CHECK(mimus_motion_play(a.m, 0, -1, F) == 0);

        Model b(bytes);
        mimus_motion_play(b.m, 0, b.mo("fade"), N);
        CHECK(mimus_motion_queue(b.m, 0, b.mo("lin"), N) == 1);    // 排在后面
        b.run(1.0f);
        CHECK(mimus_motion_current(b.m, 0) == b.mo("fade"));       // 还没轮到
        b.run(0.6f);                                               // fade 进入收尾（1.5 秒起），lin 接上
        CHECK(mimus_motion_current(b.m, 0) == b.mo("lin"));
        CHECK(near(mimus_motion_time(b.m, 0), 0.1f, 0.01f));       // 接上的那一小步不算时间，差 1/120 秒以内

        Model c(bytes);
        mimus_motion_set_idle(c.m, 0, c.mo("idle"));
        c.run(1.0f);
        CHECK(mimus_motion_current(c.m, 0) == c.mo("idle"));
        NEAR(c.fin("A"), -0.5f);
        CHECK(mimus_motion_play(c.m, 0, c.mo("fade"), N) == 1);    // 普通动作能打断待机
        c.run(1.0f); NEAR(c.fin("A"), 1.0f);
        c.run(1.5f);                                               // fade 播完，待机自己回来
        CHECK(mimus_motion_current(c.m, 0) == c.mo("idle"));
        NEAR(c.fin("A"), -0.5f);
        CHECK(c.max_jump < 0.1f);                                  // 来回切换都是渐变的（突变的话会一下跳 0.5 以上）
        CHECK(c.ev() == "late done ");                             // 收尾时被待机接替，剩下的事件也各发一次
        CHECK(mimus_motion_queue(c.m, 0, c.mo("lin"), N) == 1);    // 只有待机在播：排队等于马上播
        CHECK(mimus_motion_current(c.m, 0) == c.mo("lin"));
    }

    std::printf("交叉淡化、分层混合、速度\n");
    {
        Model a(bytes);
        mimus_motion_play(a.m, 0, a.mo("fade"), N);
        a.run(1.0f);                                 // A = 1
        mimus_motion_play(a.m, 0, a.mo("neg"), F);   // 换成 A = -1，淡入 0.5 秒
        a.run(0.25f); NEAR(a.fin("A"), 0.0f);        // 一半：旧的剩一半，新的来一半
        a.run(0.3f);  NEAR(a.fin("A"), -1.0f);
        CHECK(a.max_jump < 0.06f);

        Model b(bytes);
        mimus_motion_play(b.m, 0, b.mo("loop"), N);  // 第 0 层：A = 1
        mimus_motion_play(b.m, 1, b.mo("neg"), N);   // 第 1 层：A = -1
        mimus_motion_play(b.m, 2, b.mo("onlyC"), N); // 第 2 层：只动 C，不碰 A
        mimus_motion_set_weight(b.m, 1, 0.5f);
        b.run(1.0f);
        NEAR(b.fin("A"), 0.0f);                      // 1 + (-1 - 1) × 0.5
        NEAR(b.fin("C"), 2.0f);
        mimus_motion_set_weight(b.m, 1, 1.0f); b.run(0.1f); NEAR(b.fin("A"), -1.0f);
        mimus_motion_set_weight(b.m, 1, 0.0f); b.run(0.1f); NEAR(b.fin("A"), 1.0f);

        Model c(bytes);
        mimus_motion_play(c.m, 0, c.mo("lin"), N);
        mimus_motion_set_speed(c.m, 0, 2.0f);
        c.run(0.25f); NEAR(c.fin("A"), 0.5f); NEAR(mimus_motion_time(c.m, 0), 0.5f);
        mimus_motion_set_speed(c.m, 0, 0.0f);
        c.run(0.5f);  NEAR(c.fin("A"), 0.5f);        // 速度 0 = 暂停
    }

    std::printf("组透明度、模型透明度\n");
    {
        Model a(bytes);
        NEAR(mimus_mesh_opacity(a.m, 0), 1.0f);
        mimus_motion_play(a.m, 0, a.mo("grp"), N);
        a.run(0.1f);
        NEAR(mimus_mesh_opacity(a.m, 0), 0.25f);
        NEAR(mimus_model_opacity(a.m), 0.5f);
        NEAR(mimus_group_opacities(a.m)[0], 1.0f);   // 宿主自己写的值不被动作改掉
        mimus_motion_stop(a.m, 0, 0);
        a.run(0.1f);
        NEAR(mimus_mesh_opacity(a.m, 0), 1.0f); NEAR(mimus_model_opacity(a.m), 1.0f);
    }

    std::printf("表情\n");
    {
        Model a(bytes);
        a.P[mimus_param_find(a.m, "B")] = 3;
        mimus_expression_set(a.m, mimus_expression_find(a.m, "smile"), -1);
        CHECK(mimus_expression_current(a.m) == 0);
        a.run(0.25f); NEAR(a.fin("A"), 0.15f);       // 淡入 0.5 秒，走了一半
        a.run(0.5f);
        NEAR(a.fin("A"), 0.3f); NEAR(a.fin("B"), 6.0f); NEAR(a.fin("D"), 0.2f);
        mimus_expression_set(a.m, 1, -1);            // 换成 angry
        a.run(0.25f); NEAR(a.fin("A"), 0.15f - 0.2f);
        a.run(0.5f);  NEAR(a.fin("A"), -0.4f); NEAR(a.fin("B"), 3.0f); NEAR(a.fin("D"), 1.0f);
        mimus_expression_set(a.m, -1, 0.2f);
        CHECK(mimus_expression_current(a.m) == -1);
        a.run(0.3f);  NEAR(a.fin("A"), 0.0f);
        CHECK(a.max_jump < 0.03f);
        // 表情叠在动作之上
        mimus_motion_play(a.m, 0, a.mo("loop"), N);
        mimus_expression_set(a.m, 0, 0);
        a.run(1.0f);  NEAR(a.fin("A"), 1.3f);
        // 来回快速切换很多次也不出问题
        for (int i = 0; i < 40; i++) { mimus_expression_set(a.m, i % 3 - 1, 0.3f); a.run(0.03f); }
        mimus_expression_set(a.m, -1, 0); a.run(0.1f);
        NEAR(a.fin("A"), 1.0f);
    }

    std::printf("帧率无关、异常输入\n");
    {
        float v[3]; int k = 0;
        for (float fps : {30.0f, 60.0f, 120.0f}) {
            Model a(bytes);
            mimus_motion_set_idle(a.m, 0, a.mo("idle"));
            mimus_motion_play(a.m, 1, a.mo("lin"), N);
            mimus_expression_set(a.m, 0, -1);
            a.run(1.3f, fps);
            v[k++] = a.fin("A");
        }
        NEAR(v[0], v[2]); NEAR(v[1], v[2]);

        Model b(bytes);
        float nan = std::nanf(""), inf = INFINITY;
        mimus_motion_play(b.m, 0, b.mo("lin"), N);
        mimus_motion_set_speed(b.m, 0, nan); mimus_motion_set_weight(b.m, 0, nan);
        mimus_motion_set_speed(b.m, 1, inf); mimus_motion_stop(b.m, 0, nan); mimus_motion_stop(b.m, 77, 1);
        mimus_expression_set(b.m, 999, nan); mimus_expression_set(b.m, 0, inf);
        mimus_motion_set_idle(b.m, 0, 12345); mimus_motion_set_idle(b.m, 9, 0);
        b.P[0] = nan;
        b.run(1.0f);
        b.P[0] = 0;
        mimus_motion_set_speed(b.m, 0, 1e9f); mimus_motion_set_weight(b.m, 0, 1);
        mimus_motion_play(b.m, 0, b.mo("loop"), F);
        b.run(1.0f);
        CHECK(std::isfinite(b.fin("A")) && std::isfinite(mimus_motion_time(b.m, 0)));
        CHECK(mimus_event_name(b.m, 9999) == nullptr);
    }

    std::printf("损坏的文件\n");
    {
        // 逐个翻动字节：要么被拒绝，要么加载后随便播都不能越界（靠 AddressSanitizer 抓）
        uint32_t rng = 12345, accepted = 0, rejected = 0;
        auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
        for (int it = 0; it < 30000; it++) {
            std::vector<unsigned char> bad = bytes;
            int edits = 1 + (int)(next() % 3);
            for (int e = 0; e < edits; e++) {
                size_t pos = next() % bad.size();
                uint32_t how = next() % 4;
                bad[pos] = how == 0 ? 0xFF : how == 1 ? 0 : how == 2 ? (unsigned char)(bad[pos] ^ (1u << (next() % 8))) : (unsigned char)next();
            }
            Model x(bad);
            if (!x.m) { rejected++; continue; }
            accepted++;
            uint32_t n = mimus_motion_count(x.m);
            for (uint32_t l = 0; l < MIMUS_MOTION_LAYERS && n; l++) mimus_motion_play(x.m, l, (int32_t)(next() % n), F);
            if (mimus_expression_count(x.m)) mimus_expression_set(x.m, (int32_t)(next() % mimus_expression_count(x.m)), 0.05f);
            for (int f = 0; f < 6; f++) {
                mimus_advance(x.m, 0.11f);
                for (uint32_t k = 0; k < mimus_event_count(x.m); k++) (void)std::strlen(mimus_event_name(x.m, k));
                mimus_update(x.m);
                if (n && f == 2) mimus_motion_play(x.m, 0, (int32_t)(next() % n), F);
            }
        }
        std::printf("  %u 个被拒绝，%u 个被接受并运行\n", rejected, accepted);
        CHECK(rejected > 1000 && accepted > 1000);
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
