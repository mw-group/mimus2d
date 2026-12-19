// 物理和自动行为的测试。用法： test_behave build/behave.mimus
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
    int id(const char* n) const { return mimus_param_find(m, n); }
    float fin(const char* n) const { return mimus_param_final(m)[id(n)]; }
    void run(float seconds, float fps) {
        int frames = (int)std::lround(seconds * fps);
        for (int i = 0; i < frames; i++) { mimus_advance(m, 1.0f / fps); mimus_update(m); }
    }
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

    std::printf("物理\n");
    {
        Model a(bytes);
        CHECK(a.m != nullptr);
        if (!a.m) return 1;
        mimus_set_auto(a.m, MIMUS_AUTO_PHYSICS);
        a.run(1.0f, 60);
        CHECK(std::fabs(a.fin("Out1")) < 1e-4f);              // 没人动它：静止垂着
        // 上端突然被带到右边：链先落在后面（偏向左，输出为负），然后荡回来、冲过头，最后停住
        a.P[a.id("In")] = 1;
        float lo = 0, hi = 0, tip_lo = 0;
        bool tip_later = false;
        float t_root = -1, t_tip = -1;
        for (int i = 0; i < 60 * 6; i++) {
            mimus_advance(a.m, 1.0f / 60); mimus_update(a.m);
            float o1 = a.fin("Out1"), o2 = a.fin("Out2");
            if (o1 < lo) { lo = o1; t_root = i / 60.0f; }
            if (o1 > hi) hi = o1;
            if (o2 < tip_lo) { tip_lo = o2; t_tip = i / 60.0f; }
        }
        tip_later = t_tip > t_root;
        std::printf("  第 1 节最多落后 %.2f（第 %.2f 秒），回弹过头 %.2f；第 2 节最弯 %.2f（第 %.2f 秒）；6 秒后 %.4f\n",
                    lo, t_root, hi, tip_lo, t_tip, a.fin("Out1"));
        CHECK(lo < -0.15f);          // 明显落后
        CHECK(hi > 0.02f);           // 回弹时冲过了中点
        CHECK(tip_later);            // 发梢比发根晚到：波动是从根传到梢的
        CHECK(std::fabs(a.fin("Out1")) < 0.01f);              // 最后停住
        CHECK(a.P[a.id("Out1")] == 0);                         // 宿主写的值没有被核心改动
    }
    {
        // 帧率无关：输入按同一条平滑曲线在 0.3 秒内从 0 走到 1，
        // 分别用 30 帧和 120 帧去跑，0.6 秒时的结果应该很接近
        float r[2];
        float fps[2] = {30, 120};
        for (int k = 0; k < 2; k++) {
            Model a(bytes);
            mimus_set_auto(a.m, MIMUS_AUTO_PHYSICS);
            a.run(0.5f, fps[k]);
            int frames = (int)std::lround(0.6f * fps[k]);
            for (int i = 1; i <= frames; i++) {
                float u = (i / fps[k]) / 0.3f;
                if (u > 1) u = 1;
                a.P[a.id("In")] = u * u * (3 - 2 * u);
                mimus_advance(a.m, 1.0f / fps[k]); mimus_update(a.m);
            }
            r[k] = a.fin("Out1");
        }
        std::printf("  同一时刻：30 帧 %.3f，120 帧 %.3f\n", r[0], r[1]);
        CHECK(std::fabs(r[0] - r[1]) < 0.06f);
    }

    std::printf("眨眼与呼吸\n");
    {
        Model a(bytes);
        mimus_seed(a.m, 7);
        int blinks = 0, open_frames = 0, frames = 60 * 30;
        bool was_closed = false;
        float bmin = 9, bmax = -9;
        for (int i = 0; i < frames; i++) {
            mimus_advance(a.m, 1.0f / 60); mimus_update(a.m);
            float e = a.fin("Eye"), b = a.fin("Breath");
            if (e < 0.05f && !was_closed) blinks++;
            was_closed = e < 0.05f;
            if (e > 0.95f) open_frames++;
            if (b < bmin) bmin = b;
            if (b > bmax) bmax = b;
        }
        std::printf("  30 秒里眨眼 %d 次，睁着的时间占 %.0f%%；呼吸范围 %.2f–%.2f\n",
                    blinks, 100.0 * open_frames / frames, bmin, bmax);
        CHECK(blinks >= 10 && blinks <= 40);     // 间隔设的是 1–2 秒
        CHECK(open_frames > frames * 0.8);
        CHECK(bmin < 0.02f && bmax > 0.98f);
        // 宿主把眼睛设成闭着时，眨眼不会把它睁开
        a.P[a.id("Eye")] = 0;
        a.run(3, 60);
        CHECK(a.fin("Eye") == 0);
        // 关掉自动行为后，完全按宿主的值
        a.P[a.id("Eye")] = 1;
        mimus_set_auto(a.m, 0);
        a.run(3, 60);
        CHECK(a.fin("Eye") == 1 && a.fin("Breath") == 0);
    }
    {
        // 同样的种子，得到同样的眨眼时刻
        float v[2];
        for (int k = 0; k < 2; k++) {
            Model a(bytes);
            mimus_seed(a.m, 99);
            float sum = 0;
            for (int i = 0; i < 600; i++) { mimus_advance(a.m, 1.0f / 60); mimus_update(a.m); sum += a.fin("Eye"); }
            v[k] = sum;
        }
        CHECK(v[0] == v[1]);
    }

    std::printf("跟随与口型\n");
    {
        Model a(bytes);
        mimus_set_auto(a.m, MIMUS_AUTO_LOOK | MIMUS_AUTO_LIP);
        mimus_set_look(a.m, 1, -1);
        a.run(0.15f, 60);
        float fast = a.fin("GazeFast"), slow = a.fin("GazeSlow");
        std::printf("  0.15 秒后：快的 %.2f，慢的 %.2f\n", fast, slow);
        CHECK(fast > 0.7f);                      // 眼睛已经基本到位
        CHECK(std::fabs(slow) < 0.01f);          // x 和 y 各乘 0.5 后相互抵消：目标本来就是 0
        mimus_set_look(a.m, 1, 1);
        a.run(0.15f, 60);
        CHECK(a.fin("GazeSlow") > 0.02f && a.fin("GazeSlow") < 0.6f);   // 慢的那个还在路上
        a.run(3, 60);
        CHECK(std::fabs(a.fin("GazeFast") - 1) < 0.01f && std::fabs(a.fin("GazeSlow") - 1) < 0.02f);

        mimus_set_mouth(a.m, 0.8f);              // 有语音：直接给音量
        a.run(0.5f, 60);
        CHECK(std::fabs(a.fin("Mouth") - 0.8f) < 0.03f);
        mimus_set_mouth(a.m, -1);                // 没有语音：按说话的节奏自动开合
        mimus_set_talking(a.m, 1);
        float mx = 0, mn = 9; int closed = 0;
        for (int i = 0; i < 600; i++) {
            mimus_advance(a.m, 1.0f / 60); mimus_update(a.m);
            float v = a.fin("Mouth");
            if (v > mx) mx = v;
            if (v < mn) mn = v;
            if (v < 0.05f) closed++;
        }
        std::printf("  说话 10 秒：嘴最大 %.2f，最小 %.2f，闭着 %d 帧\n", mx, mn, closed);
        CHECK(mx > 0.6f && mn < 0.05f && closed > 20 && closed < 560);
        mimus_set_talking(a.m, 0);
        a.run(1, 60);
        CHECK(a.fin("Mouth") < 0.01f);
    }

    std::printf("异常输入\n");
    {
        Model a(bytes);
        mimus_advance(a.m, std::nanf(""));
        mimus_advance(a.m, -5);
        mimus_advance(a.m, 1e9f);
        mimus_set_look(a.m, std::nanf(""), 1e9f);
        mimus_set_mouth(a.m, std::nanf(""));
        mimus_set_wind(a.m, std::nanf(""));
        a.P[a.id("In")] = std::nanf("");
        a.run(2, 60);
        bool finite = true;
        for (uint32_t i = 0; i < mimus_param_count(a.m); i++)
            if (i != (uint32_t)a.id("In") && !std::isfinite(mimus_param_final(a.m)[i])) finite = false;
        CHECK(finite);
    }

    std::printf("%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
