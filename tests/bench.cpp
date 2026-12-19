// 性能基准（原生）：每帧核心要算多久。三种情形：
//   待机   —— 自动行为和物理全开，视线慢慢移动，在说话，循环播放一个动作：角色“活着”时的常态
//   全在动 —— 每一帧所有参数都变：最坏情况
//   不动   —— 参数都不变：最好情况（没变的部分不重算）
// 用法： bench 模型.mimus [帧数]     输出一行 JSON，时间单位是微秒
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>

#include "../include/mimus2d.h"

static double now_us() {
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Result { double mean, p50, p99, worst; };
static Result summarize(std::vector<double>& t) {
    std::sort(t.begin(), t.end());
    double sum = 0;
    for (double x : t) sum += x;
    return {sum / (double)t.size(), t[t.size() / 2], t[(size_t)((double)t.size() * 0.99)], t.back()};
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    int frames = argc > 2 ? std::atoi(argv[2]) : 6000;
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) return 2;
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    void* data = std::malloc((size_t)n + 8);
    if (std::fread(data, 1, (size_t)n, f) != (size_t)n) return 2;
    std::fclose(f);
    double t0 = now_us();
    uint32_t need = mimus_model_memory_size(data, (uint32_t)n);
    if (!need) return 1;
    void* mem = std::malloc(need);
    mimus_model* m = mimus_model_init(data, (uint32_t)n, mem, need);
    if (!m) return 1;
    mimus_update(m);
    double load_us = now_us() - t0;
    uint32_t np = mimus_param_count(m), verts = 0;
    for (uint32_t i = 0; i < mimus_mesh_count(m); i++) verts += mimus_mesh_vertex_count(m, i);
    float* P = mimus_param_values(m);
    std::vector<double> t((size_t)frames);
    Result r[3];
    double changed = 0;
    for (int scene = 0; scene < 3; scene++) {
        for (uint32_t i = 0; i < np; i++) P[i] = mimus_param_default(m, i);
        mimus_set_auto(m, scene == 0 ? MIMUS_AUTO_ALL : 0);
        mimus_set_talking(m, scene == 0);
        if (scene == 0 && mimus_motion_count(m)) mimus_motion_set_idle(m, 0, 0);
        if (scene != 0) mimus_motion_stop(m, 0, 0);
        for (int w = 0; w < 300; w++) { mimus_advance(m, 1.0f / 60); mimus_update(m); }   // 预热
        for (int k = 0; k < frames; k++) {
            float time = (float)k / 60;
            if (scene == 0) mimus_set_look(m, std::sin(time * 0.7f), std::sin(time * 0.45f) * 0.5f);
            if (scene == 1)
                for (uint32_t i = 0; i < np; i++) {
                    float lo = mimus_param_min(m, i), hi = mimus_param_max(m, i);
                    P[i] = lo + (hi - lo) * (0.5f + 0.5f * std::sin(time * 3 + (float)i));
                }
            double a = now_us();
            if (scene == 0) mimus_advance(m, 1.0f / 60);
            mimus_update(m);
            t[(size_t)k] = now_us() - a;
            if (scene == 0)
                for (uint32_t i = 0; i < mimus_mesh_count(m); i++)
                    if (mimus_mesh_changed(m, i)) changed += mimus_mesh_vertex_count(m, i);
        }
        r[scene] = summarize(t);
    }
    std::printf("{\"meshes\": %u, \"vertices\": %u, \"params\": %u, \"memory\": %u, \"load\": %.0f, \"idle_changed\": %.0f",
                mimus_mesh_count(m), verts, np, need, load_us, changed / frames);
    const char* names[3] = {"idle", "all", "still"};
    for (int s = 0; s < 3; s++)
        std::printf(", \"%s\": {\"mean\": %.2f, \"p50\": %.2f, \"p99\": %.2f, \"worst\": %.2f}", names[s], r[s].mean, r[s].p50, r[s].p99, r[s].worst);
    std::printf("}\n");
    return 0;
}
