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
    mimus_view<float> f32;
    mimus_view<mimus::u16> u16s;
    mimus_view<mimus::u32> u32s;

    // —— 可写状态（都在宿主给的那块内存里）——
    float* param_values;
    float* param_prev;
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

    mimus::u32 first_update;
};

namespace mimus {
void update(mimus_model* m);
}

#endif
