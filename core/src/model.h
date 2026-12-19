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

namespace mimus {
// 一个正在播放（或正在淡出）的动作
struct MotionEntry {
    i32 motion;          // -1 = 空
    float time;          // 动作内的时间
    float age;           // 开始播放以来过了多久（用来算淡入）
    float out_age;       // 被打断后过了多久；负数 = 没有被打断
    float out_dur;       // 被打断时用多长时间淡出
    u32 priority;
    u32 quiet;           // 1 = 是被 play / stop 打断的，之后不再发事件
};
struct MotionLayer {
    MotionEntry slot[kLayerSlots];   // [0] 当前，[1][2] 正在淡出
    i32 queued;          // 排队等着的动作，-1 = 没有
    u32 queued_priority;
    i32 idle;            // 这一层空下来时自动循环的动作，-1 = 没有
    float weight, speed;
};
struct FiredEvent { u32 name, motion, layer; };
struct ExprEntry { i32 expr; float u, rate; u32 leaving; };   // u：0..1 的进度；rate：每秒变化多少
}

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
    mimus_view<mimus::MotionRec> motions;
    mimus_view<mimus::CurveRec> curves;
    mimus_view<mimus::EventRec> events;
    mimus_view<mimus::ExprRec> exprs;
    mimus_view<mimus::ExprItemRec> expr_items;
    mimus_view<mimus::GlueRec> glues;
    mimus_view<mimus::ColorRec> colors;
    mimus_view<mimus::GordRec> gords;
    mimus_view<mimus::HitRec> hits;
    mimus_view<mimus::UserRec> users;
    mimus_view<mimus::PoseRec> poses;
    mimus_view<mimus::MaterialRec> materials;
    mimus_view<float> f32;
    mimus_view<mimus::u16> u16s;
    mimus_view<mimus::u32> u32s;

    // —— 可写状态（都在宿主给的那块内存里）——
    float* param_values;
    float* param_prev;
    float* param_final;        // 宿主给的值叠上自动行为和物理之后，真正用来算形状的值
    float* group_opacity;      // 宿主可写
    float* group_final;        // 宿主给的值叠上动作之后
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
    mimus::i32* pose_choice;        // 每个姿势现在选的是第几个（-1 = 都不显示）
    float* pose_rate;               // 每个姿势淡入淡出的速度（每秒走多少）
    mimus::u32* pose_w_first;       // 每个姿势的权重在 pose_w 里的起点
    float* pose_w;                  // 每个姿势的每个选项一个 0..1 的进度
    float* group_order;             // 每条“组的绘制顺序”记录这一帧的顺序值
    mimus::u32* mesh_block;         // 每个网格属于哪条“组的绘制顺序”记录（序号 + 1；0 = 不属于）
    mimus::u8* mesh_glued;          // 这个网格有没有参与粘合
    float* mesh_color;              // 每个网格 6 个数：乘色 rgb、屏幕色 rgb
    mimus::u32* mesh_color_first;   // 每个网格的颜色记录在 colors 里的范围，长度 = 网格数 + 1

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
    // 元音口型：每个元音一个弹簧（位置、速度）；宿主指定的元音和强度；自动说话时随机选的元音
    float vowel_state[mimus::kVowels * 2];
    mimus::u32 vowel_host, vowel_auto, has_vowel;
    float vowel_level;

    // —— 动作与表情的状态 ——
    mimus::MotionLayer layers[mimus::kMotionLayers];
    mimus::FiredEvent fired[mimus::kMaxFired];
    mimus::u32 fired_count;
    mimus::ExprEntry expr_slots[mimus::kExprSlots];
    float model_opacity;

    mimus::u32 first_update;
};

namespace mimus {
void update(mimus_model* m);
void behave_init(mimus_model* m);
void advance(mimus_model* m, float dt);
// 把宿主的参数值和自动行为、物理的结果合成到 param_final。with_physics=false 时停在物理之前。
void compose(mimus_model* m, bool with_physics);
// 动作与表情（motion.cpp）
void motion_init(mimus_model* m);
void motion_tick(mimus_model* m, float h);            // 往前走一小步
void motion_apply(mimus_model* m, float* f);          // 把动作、表情叠到参数值 f 上，并算出组和模型的透明度
bool curve_ok(const mimus_model& m, const CurveRec& c);
float curve_eval(const float* keys, u32 count, float t);
}

#endif
