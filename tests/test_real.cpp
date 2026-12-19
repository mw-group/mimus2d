// 真实规模模型的测试：用 Morphe（几十个网格、几千个顶点、十几条物理链）跑一遍，
// 检查结果始终是有限的数、不飞出画面、增量计算和从头计算一致、物理停得下来。
// 用法： test_real 模型.mimus [模型.mimus ...]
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
    explicit Model(const std::vector<unsigned char>& bytes) {
        data = std::malloc(bytes.size() + 8);
        std::memcpy(data, bytes.data(), bytes.size());
        uint32_t need = mimus_model_memory_size(data, (uint32_t)bytes.size());
        mem = std::malloc(need ? need : 8);
        m = mimus_model_init(data, (uint32_t)bytes.size(), mem, need);
    }
    ~Model() { std::free(data); std::free(mem); }
    Model(const Model&) = delete;
};

static uint32_t g_rng = 12345;
static float rnd() {   // 0..1
    g_rng = g_rng * 1664525u + 1013904223u;
    return (float)(g_rng >> 8) * (1.0f / 16777216.0f);
}

// 所有顶点都是有限的数，并且没有飞出画面太远；返回离画面最远的距离（以画面的长边为 1）
static bool sane(const mimus_model* m, float* worst = nullptr) {
    float w = mimus_canvas_width(m), h = mimus_canvas_height(m), big = w > h ? w : h;
    bool ok = true;
    float far = 0;
    for (uint32_t i = 0; i < mimus_mesh_count(m); i++) {
        const float* p = mimus_mesh_positions(m, i);
        float o = mimus_mesh_opacity(m, i);
        if (!(o >= 0 && o <= 1)) ok = false;
        for (uint32_t v = 0; v < mimus_mesh_vertex_count(m, i); v++) {
            float x = p[v * 2], y = p[v * 2 + 1];
            if (!std::isfinite(x) || !std::isfinite(y)) return false;
            float d = 0;
            if (x < 0) d = -x; else if (x > w) d = x - w;
            if (y < 0 && -y > d) d = -y; else if (y > h && y - h > d) d = y - h;
            if (d / big > far) far = d / big;
        }
        const float* c = mimus_mesh_color(m, i);
        for (int j = 0; j < 6; j++) if (!(c[j] >= 0 && c[j] <= 1)) ok = false;
    }
    if (worst && far > *worst) *worst = far;
    return ok && far < 0.5f;
}

// 两个模型的输出相差多少（像素）
static float diff(const mimus_model* a, const mimus_model* b) {
    float worst = 0;
    for (uint32_t i = 0; i < mimus_mesh_count(a); i++) {
        const float* pa = mimus_mesh_positions(a, i);
        const float* pb = mimus_mesh_positions(b, i);
        for (uint32_t v = 0; v < mimus_mesh_vertex_count(a, i) * 2; v++) {
            float d = std::fabs(pa[v] - pb[v]);
            if (!(d <= worst)) worst = d;
        }
        float d = std::fabs(mimus_mesh_opacity(a, i) - mimus_mesh_opacity(b, i)) * 1000;
        if (!(d <= worst)) worst = d;
        if (mimus_render_order(a)[i] != mimus_render_order(b)[i]) worst = 1e9f;
    }
    return worst;
}

static void snapshot(const mimus_model* m, std::vector<float>& out) {
    out.clear();
    for (uint32_t i = 0; i < mimus_mesh_count(m); i++) {
        const float* p = mimus_mesh_positions(m, i);
        out.insert(out.end(), p, p + mimus_mesh_vertex_count(m, i) * 2);
    }
}
static float moved(const std::vector<float>& a, const std::vector<float>& b) {
    float worst = 0;
    for (size_t i = 0; i < a.size(); i++) { float d = std::fabs(a[i] - b[i]); if (!(d <= worst)) worst = d; }
    return worst;
}

// 把栈上一大块内存涂成指定的字节，模拟“之前调用过别的函数、栈上留着脏数据”
__attribute__((noinline)) static void dirty_stack(unsigned char fill) {
    volatile unsigned char junk[48 * 1024];
    for (size_t i = 0; i < sizeof(junk); i++) junk[i] = fill;
}

static void test_model(const char* path) {
    std::vector<unsigned char> bytes;
    if (FILE* f = std::fopen(path, "rb")) {
        std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
        bytes.resize((size_t)n);
        if (std::fread(bytes.data(), 1, (size_t)n, f) != (size_t)n) bytes.clear();
        std::fclose(f);
    }
    CHECK(!bytes.empty());
    if (bytes.empty()) return;
    Model a(bytes);
    CHECK(a.m != nullptr);
    if (!a.m) return;
    mimus_model* m = a.m;
    uint32_t np = mimus_param_count(m), nm = mimus_mesh_count(m), verts = 0, tris = 0;
    for (uint32_t i = 0; i < nm; i++) { verts += mimus_mesh_vertex_count(m, i); tris += mimus_mesh_index_count(m, i) / 3; }
    std::printf("%s\n  %u 个网格，%u 个顶点，%u 个三角形，%u 个参数，%u 个动作，%u 个表情，文件 %zu 字节\n",
                path, nm, verts, tris, np, mimus_motion_count(m), mimus_expression_count(m), bytes.size());
    CHECK(nm >= 30 && verts >= 2500 && np >= 25);
    float* P = mimus_param_values(m);
    float worst = 0;

    // 1. 默认姿势
    mimus_set_auto(m, 0);
    mimus_update(m);
    CHECK(sane(m, &worst));

    // 2. 每个参数单独从最小走到最大：结果正常，而且是连续的（相邻两步之间不会突然跳一大段）
    {
        float big = mimus_canvas_width(m) > mimus_canvas_height(m) ? mimus_canvas_width(m) : mimus_canvas_height(m);
        std::vector<float> prev, cur;
        float jump = 0;
        bool ok = true;
        const int steps = 64;
        for (uint32_t p = 0; p < np; p++) {
            float lo = mimus_param_min(m, p), hi = mimus_param_max(m, p);
            for (int s = 0; s <= steps; s++) {
                P[p] = lo + (hi - lo) * (float)s / (float)steps;
                mimus_update(m);
                if (!sane(m, &worst)) ok = false;
                snapshot(m, cur);
                if (s) { float d = moved(prev, cur) / big; if (d > jump) jump = d; }
                prev.swap(cur);
            }
            P[p] = mimus_param_default(m, p);
        }
        CHECK(ok);
        // 走 1/64 的行程，任何一个顶点的移动都不到画面长边的 3%
        CHECK(jump < 0.03f);
        std::printf("  逐个参数扫描：单步最大移动是画面长边的 %.2f%%\n", jump * 100);
    }

    // 3. 增量计算和从头计算一致：每帧只改几个参数，结果要和“新建一个模型、直接设成同样的值”一样
    {
        float worst_diff = 0;
        bool ok = true;
        for (uint32_t i = 0; i < np; i++) P[i] = mimus_param_default(m, i);
        mimus_update(m);
        for (int frame = 0; frame < 60; frame++) {
            int changes = 1 + (int)(rnd() * 4);
            if (frame % 10 == 9) changes = (int)np;          // 偶尔全部一起变
            for (int c = 0; c < changes; c++) {
                uint32_t p = changes == (int)np ? (uint32_t)c : (uint32_t)(rnd() * (float)np) % np;
                P[p] = mimus_param_min(m, p) + (mimus_param_max(m, p) - mimus_param_min(m, p)) * rnd();
            }
            mimus_update(m);
            if (!sane(m, &worst)) ok = false;
            Model fresh(bytes);
            mimus_set_auto(fresh.m, 0);
            std::memcpy(mimus_param_values(fresh.m), P, np * sizeof(float));
            mimus_update(fresh.m);
            float d = diff(m, fresh.m);
            if (!(d <= worst_diff)) worst_diff = d;
        }
        CHECK(ok);
        CHECK(worst_diff < 0.01f);
        std::printf("  增量计算与从头计算：最大相差 %.5f 像素\n", worst_diff);
    }

    // 4. 所有参数同时取随机值（包括超出范围的值和不是数的值）
    {
        bool ok = true;
        for (int frame = 0; frame < 400; frame++) {
            for (uint32_t i = 0; i < np; i++) {
                float lo = mimus_param_min(m, i), hi = mimus_param_max(m, i);
                float r = rnd();
                P[i] = r < 0.02f ? NAN : r < 0.04f ? 1e30f : r < 0.06f ? -1e30f : lo + (hi - lo) * (rnd() * 1.4f - 0.2f);
            }
            mimus_update(m);
            if (!sane(m, &worst)) ok = false;
        }
        CHECK(ok);
    }

    // 5. 每个动作、每个表情都播一遍，自动行为和物理全开
    {
        Model b(bytes);
        bool ok = true;
        for (uint32_t i = 0; i < mimus_motion_count(b.m); i++) {
            CHECK(mimus_motion_play(b.m, 0, (int32_t)i, MIMUS_PRIORITY_FORCE) == 1);
            int frames = (int)(mimus_motion_duration(b.m, i) * 60) + 30;
            if (frames > 900) frames = 900;
            for (int f = 0; f < frames; f++) { mimus_advance(b.m, 1.0f / 60); mimus_update(b.m); if (!sane(b.m, &worst)) ok = false; }
        }
        for (uint32_t i = 0; i < mimus_expression_count(b.m); i++) {
            mimus_expression_set(b.m, (int32_t)i, -1);
            for (int f = 0; f < 90; f++) { mimus_advance(b.m, 1.0f / 60); mimus_update(b.m); if (!sane(b.m, &worst)) ok = false; }
        }
        for (uint32_t i = 0; i < mimus_pose_count(b.m); i++)
            for (int32_t k = -1; k < (int32_t)mimus_pose_option_count(b.m, i); k++) {
                mimus_pose_set(b.m, i, k, -1);
                for (int f = 0; f < 45; f++) { mimus_advance(b.m, 1.0f / 60); mimus_update(b.m); if (!sane(b.m, &worst)) ok = false; }
            }
        CHECK(ok);
    }

    // 6. 物理：猛摇头、刮风、掉帧（一帧隔了半秒）、帧间隔是 0 或负数，都不能出问题；之后停下来要能静止
    {
        Model b(bytes);
        mimus_set_auto(b.m, MIMUS_AUTO_PHYSICS);
        float* Q = mimus_param_values(b.m);
        int hx = mimus_param_find(b.m, "HeadX"), hz = mimus_param_find(b.m, "HeadZ"), bx = mimus_param_find(b.m, "BodyX");
        CHECK(hx >= 0 && hz >= 0);
        bool ok = true;
        for (int f = 0; f < 1200; f++) {
            float t = (float)f / 60;
            if (hx >= 0) Q[hx] = std::sin(t * 23) > 0 ? mimus_param_max(b.m, (uint32_t)hx) : mimus_param_min(b.m, (uint32_t)hx);
            if (hz >= 0) Q[hz] = mimus_param_max(b.m, (uint32_t)hz) * std::sin(t * 31);
            if (bx >= 0) Q[bx] = std::sin(t * 17);
            mimus_set_wind(b.m, f % 200 < 100 ? 3.0f : -3.0f);
            float dt = f % 97 == 0 ? 0.5f : f % 53 == 0 ? 0.0f : f % 71 == 0 ? -1.0f : f % 89 == 0 ? NAN : 1.0f / 60;
            mimus_advance(b.m, dt);
            mimus_update(b.m);
            if (!sane(b.m, &worst)) ok = false;
        }
        CHECK(ok);
        for (uint32_t i = 0; i < np; i++) Q[i] = mimus_param_default(b.m, i);
        mimus_set_wind(b.m, 0);
        std::vector<float> s0, s1;
        // 长发的摆锤阻尼小，猛摇之后要十几秒才完全停（实测 20 秒时已不到行程的万分之一），所以等 30 秒再量
        for (int f = 0; f < 1800; f++) { mimus_advance(b.m, 1.0f / 60); mimus_update(b.m); }
        snapshot(b.m, s0);
        for (int f = 0; f < 60; f++) { mimus_advance(b.m, 1.0f / 60); mimus_update(b.m); }
        snapshot(b.m, s1);
        float still = moved(s0, s1);
        CHECK(sane(b.m, &worst));
        CHECK(still < 0.05f);
        std::printf("  物理：折腾 20 秒后停手，30 秒后一秒内的最大移动 %.4f 像素\n", still);
    }

    // 7. 帧率不同，结果应当基本一样（内部按固定的小步走）
    {
        Model x(bytes), y(bytes);
        for (mimus_model* q : {x.m, y.m}) { mimus_seed(q, 7); mimus_motion_play(q, 0, 0, MIMUS_PRIORITY_FORCE); }
        for (int f = 0; f < 120; f++) { mimus_advance(x.m, 1.0f / 30); mimus_update(x.m); }
        for (int f = 0; f < 480; f++) { mimus_advance(y.m, 1.0f / 120); mimus_update(y.m); }
        float d = diff(x.m, y.m);
        CHECK(d < 0.5f);
        std::printf("  30 帧和 120 帧各跑 4 秒：最大相差 %.4f 像素\n", d);
    }
    // 8. 初始状态不能依赖内存里原来的内容：栈上留着不同的脏数据时建出来的两个模型，跑起来必须一模一样
    //    （这一项是 12-20 用真实模型对比原生和 WASM 时发现的问题：眨眼的时刻因此不一致）
    {
        dirty_stack(0xFF);
        Model x(bytes);
        dirty_stack(0x3B);
        Model y(bytes);
        float d = 0;
        for (int f = 0; f < 600; f++) {
            mimus_advance(x.m, 1.0f / 60); mimus_update(x.m);
            mimus_advance(y.m, 1.0f / 60); mimus_update(y.m);
            float e = diff(x.m, y.m);
            if (!(e <= d)) d = e;
            for (uint32_t i = 0; i < np; i++)
                if (mimus_param_final(x.m)[i] != mimus_param_final(y.m)[i]) d = 1e9f;
        }
        CHECK(d == 0);
    }
    std::printf("  离画面最远：画面长边的 %.1f%%\n", worst * 100);
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    for (int i = 1; i < argc; i++) test_model(argv[i]);
    std::printf("真实模型测试：%d 项检查，%d 项失败\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
