// 用固定的一组参数值跑模型，把所有输出打印出来。原生版和 WASM 版的输出应该一致。
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../include/mimus2d.h"

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) return 2;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    void* data = std::malloc((size_t)n);
    if (std::fread(data, 1, (size_t)n, f) != (size_t)n) return 2;
    std::fclose(f);
    uint32_t need = mimus_model_memory_size(data, (uint32_t)n);
    if (!need) return 1;
    void* mem = std::malloc(need);
    mimus_model* m = mimus_model_init(data, (uint32_t)n, mem, need);
    if (!m) return 1;
    float* P = mimus_param_values(m);
    for (int step = 0; step < 8; step++) {
        for (uint32_t i = 0; i < mimus_param_count(m); i++) {
            double x = step * 0.37 + i * 0.11;
            x -= (double)(long)x;
            P[i] = (float)(mimus_param_min(m, i) + (mimus_param_max(m, i) - mimus_param_min(m, i)) * x);
        }
        mimus_update(m);
        std::printf("step %d\n", step);
        for (uint32_t i = 0; i < mimus_mesh_count(m); i++) {
            std::printf("%u %.4f", mimus_render_order(m)[i], mimus_mesh_opacity(m, i));
            const float* p = mimus_mesh_positions(m, i);
            for (uint32_t v = 0; v < mimus_mesh_vertex_count(m, i) * 2; v++) std::printf(" %.3f", p[v]);
            for (int j = 0; j < 6; j++) std::printf(" %.4f", mimus_mesh_color(m, i)[j]);
            std::printf("\n");
        }
    }
    // 动作和表情：每一层播一个，走 90 帧，打印合成后的参数值
    uint32_t nm = mimus_motion_count(m);
    for (uint32_t i = 0; i < mimus_param_count(m); i++) P[i] = mimus_param_default(m, i);
    for (uint32_t l = 0; l < MIMUS_MOTION_LAYERS && nm; l++) mimus_motion_play(m, l, (int32_t)((l * 3 + 1) % nm), MIMUS_PRIORITY_NORMAL);
    if (mimus_expression_count(m)) mimus_expression_set(m, 0, -1);
    for (int step = 0; step < 90 && nm; step++) {
        mimus_advance(m, 1.0f / 60);
        mimus_update(m);
        if (step == 40) mimus_motion_play(m, 0, 0, MIMUS_PRIORITY_FORCE);
        std::printf("motion %d %u", step, mimus_event_count(m));
        for (uint32_t i = 0; i < mimus_param_count(m); i++) std::printf(" %.4f", mimus_param_final(m)[i]);
        std::printf(" %.4f\n", mimus_model_opacity(m));
    }
    return 0;
}
