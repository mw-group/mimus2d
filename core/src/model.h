// 运行时的模型结构（只在核心内部可见）。
#ifndef MIMUS_MODEL_H
#define MIMUS_MODEL_H

#include "format.h"

template <typename T>
struct mimus_view {
    const T* ptr;
    mimus::u32 count;
    const T& operator[](mimus::u32 i) const { return ptr[i]; }
};

struct mimus_model {
    // —— 文件里的只读数据 ——
    const mimus::InfoRec* info;
    mimus_view<char> strs;
    mimus_view<mimus::ParamRec> params;
    mimus_view<mimus::GroupRec> groups;
    mimus_view<mimus::AxisRec> axes;
    mimus_view<mimus::BindRec> binds;
    mimus_view<mimus::DeformerRec> deformers;
    mimus_view<mimus::MeshRec> meshes;
    mimus_view<mimus::AddRec> adds;
    mimus_view<mimus::PhysRec> phys;
    mimus_view<mimus::PhysIoRec> phys_io;
    mimus_view<mimus::AutoRec> autos;
    mimus_view<float> f32;
    mimus_view<mimus::u16> u16s;
    mimus_view<mimus::u32> u32s;

    // —— 可写状态（都在宿主给的那块内存里）——
    float* param_values;
    float* param_prev;
    float* param_final;        // 宿主给的值叠上自动行为和物理之后，真正用来算形状的值
    float* group_opacity;      // 宿主可写
    float* group_effective;    // 乘上父组之后

    mimus::u32* bind_corner_first;  // 每个绑定在 corner_* 里的起点
    mimus::u32* corner_keyform;     // 参与混合的关键形状序号
    float* corner_weight;
    mimus::u8* bind_corner_count;
    mimus::u8* bind_dirty;

    mimus::u32* def_state_first;    // 每个变形器在 def_state 里的起点
    float* def_state;               // 格子：变换到画布后的控制点；轴心：2x3 矩阵
    float* def_opacity;
    mimus::u8* def_dirty;

    mimus::u32* mesh_pos_first;
    float* positions;
    float* mesh_own_opacity;
    float* mesh_opacity;
    float* mesh_order;
    mimus::u8* mesh_dirty;
    mimus::u32* render_order;

    // 每个对象的叠加记录在 adds 里的范围：[first[i], first[i+1])
    mimus::u32* mesh_add_first;     // 长度 = 网格数 + 1
    mimus::u32* def_add_first;      // 长度 = 变形器数 + 1

    // —— 自动行为与物理的状态 ——
    float* auto_state;              // 每条自动行为 2 个数：弹簧的位置和速度
    float* io_value;                // 每条物理输出当前要加到参数上的量
    mimus::u32* phys_part_first;    // 每条链的质点在 phys_part 里的起点
    float* phys_part;               // 每个质点 4 个数：x, y, 上一步的 x, y
    float* phys_anchor;             // 每条链 2 个数：上一次和这一次的锚点位置
    mimus::u32 auto_flags;
    mimus::u32 rng;
    mimus::u32 phys_ready;
    mimus::u32 blink_again;
    mimus::u32 talking;
    float clock, step_acc;
    float blink_next, blink_start, blink_value;
    float breath_phase, breath_value;
    float look_x, look_y;
    float mouth_level, mouth_target, syllable_until, phrase_until, pause_until;
    float wind;

    mimus::u32 first_update;
};

namespace mimus {
void update(mimus_model* m);
void behave_init(mimus_model* m);
void advance(mimus_model* m, float dt);
// 把宿主的参数值和自动行为、物理的结果合成到 param_final。with_physics=false 时停在物理之前。
void compose(mimus_model* m, bool with_physics);
}

#endif
