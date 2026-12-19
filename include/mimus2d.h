/* Mimus2D Core —— 对外 C 接口
 *
 * 用法：
 *   1. 把 .mimus 文件读进一块 4 字节对齐的内存 data。
 *   2. mimus_validate(data, size) 必须返回 MIMUS_OK。
 *   3. n = mimus_model_memory_size(data, size)；准备 n 字节、8 字节对齐的内存 mem。
 *   4. m = mimus_model_init(data, size, mem, n)。
 *   5. 每帧：改 mimus_param_values(m) 里的数 → mimus_update(m) → 读各网格的结果去画。
 *
 * data 和 mem 在模型使用期间必须保持有效。核心自己不分配、不释放内存。
 * 同一个模型不能被多个线程同时使用；不同模型之间互不影响。
 */
#ifndef MIMUS2D_H
#define MIMUS2D_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  define MIMUS_API __declspec(dllexport)
#else
#  define MIMUS_API __attribute__((visibility("default")))
#endif

#define MIMUS_VERSION_MAJOR 0
#define MIMUS_VERSION_MINOR 1
#define MIMUS_VERSION_PATCH 0

typedef struct mimus_model mimus_model;

enum {
    MIMUS_OK = 0,
    MIMUS_ERR_TOO_SMALL = 1,   /* 文件太短 */
    MIMUS_ERR_MAGIC = 2,       /* 不是 .mimus 文件 */
    MIMUS_ERR_VERSION = 3,     /* 主版本不支持 */
    MIMUS_ERR_ALIGN = 4,       /* data 没有按 4 字节对齐 */
    MIMUS_ERR_CHUNK = 5,       /* 块目录或块的范围不合法 */
    MIMUS_ERR_STRING = 6,      /* 名字引用越界 */
    MIMUS_ERR_PARAM = 7,
    MIMUS_ERR_GROUP = 8,
    MIMUS_ERR_BINDING = 9,
    MIMUS_ERR_DEFORMER = 10,
    MIMUS_ERR_MESH = 11,
    MIMUS_ERR_SEAL = 12,       /* 封装文件没有先解封、校验失败，或这个构建只接受封装文件 */
    MIMUS_ERR_MOTION = 13      /* 动作或表情的数据不合法 */
};

enum { MIMUS_KIND_MODEL = 1, MIMUS_KIND_TEXTURE = 2, MIMUS_KIND_PACK = 3 };
#define MIMUS_SEAL_HEADER 32

enum { MIMUS_BLEND_NORMAL = 0, MIMUS_BLEND_ADD = 1, MIMUS_BLEND_MULTIPLY = 2 };
enum { MIMUS_MESH_MASK_INVERTED = 1, MIMUS_MESH_CULL = 2 /* 翻到背面时不画；正面 = 屏幕上顺时针（y 向下） */ };

/* 版本号：major<<16 | minor<<8 | patch */
MIMUS_API uint32_t mimus_version(void);

/* 封装文件（加密 + 完整性校验，见 docs/SECURITY.md）
 *
 * mimus_unseal：校验并原地解密一个封装文件。data 必须可写、4 字节对齐。
 *   成功返回明文的字节数，失败（不是封装文件、被改过、类型不对、密钥不对）返回 0。
 *   - 模型：解封后把同一个 data、size 原样交给 mimus_validate / mimus_model_init。
 *   - 贴图等其他数据：明文在 data + MIMUS_SEAL_HEADER，长度是返回值。
 * mimus_sealed_only：这个构建是否只接受封装过的模型（正式发布用的构建返回 1）。 */
MIMUS_API uint32_t mimus_unseal(void* data, uint32_t size, uint32_t kind);
MIMUS_API uint32_t mimus_sealed_only(void);

/* 模型包：一个文件里装模型、贴图和别的附带文件，通常整个封装（加密）成一个文件。
 *
 * 用法：把文件读进 8 字节对齐的内存 → mimus_unseal(data, size, MIMUS_KIND_PACK)
 *   → 同一个 data、size 直接交给 mimus_validate / mimus_model_memory_size / mimus_model_init（用包里的第一个模型）
 *   → 用下面的函数取出贴图等其他文件。data 在模型使用期间必须保持有效。
 * 包不合法（或还没解封）时 mimus_pack_count 返回 0，其余函数返回 0 或 NULL。 */
enum { MIMUS_PACK_MODEL = 1, MIMUS_PACK_TEXTURE = 2, MIMUS_PACK_OTHER = 3 };
MIMUS_API uint32_t    mimus_pack_count(const void* data, uint32_t size);
MIMUS_API uint32_t    mimus_pack_kind(const void* data, uint32_t size, uint32_t i);
MIMUS_API const char* mimus_pack_name(const void* data, uint32_t size, uint32_t i);
MIMUS_API const void* mimus_pack_data(const void* data, uint32_t size, uint32_t i);
MIMUS_API uint32_t    mimus_pack_size(const void* data, uint32_t size, uint32_t i);

/* 加载 */
MIMUS_API int32_t      mimus_validate(const void* data, uint32_t size);
MIMUS_API uint32_t     mimus_model_memory_size(const void* data, uint32_t size);
MIMUS_API mimus_model* mimus_model_init(const void* data, uint32_t size,
                                        void* memory, uint32_t memory_size);

/* 画布 */
MIMUS_API float    mimus_canvas_width(const mimus_model* m);
MIMUS_API float    mimus_canvas_height(const mimus_model* m);
MIMUS_API uint32_t mimus_texture_count(const mimus_model* m);

/* 参数：values 数组可以直接写，超出范围的值在计算时会被夹到范围内 */
MIMUS_API uint32_t    mimus_param_count(const mimus_model* m);
MIMUS_API const char* mimus_param_name(const mimus_model* m, uint32_t i);
MIMUS_API float       mimus_param_min(const mimus_model* m, uint32_t i);
MIMUS_API float       mimus_param_max(const mimus_model* m, uint32_t i);
MIMUS_API float       mimus_param_default(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_param_find(const mimus_model* m, const char* name); /* -1 = 没有 */
MIMUS_API float*      mimus_param_values(mimus_model* m);

/* 组：opacities 数组可以直接写（0..1） */
MIMUS_API uint32_t    mimus_group_count(const mimus_model* m);
MIMUS_API const char* mimus_group_name(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_group_find(const mimus_model* m, const char* name);
MIMUS_API float*      mimus_group_opacities(mimus_model* m);

/* 每帧调用一次 */
MIMUS_API void mimus_update(mimus_model* m);

/* 自动行为与物理（模型文件里带了相应的数据才有效果）
 *
 * 每帧的用法： 写参数 → mimus_advance(m, 距上一帧的秒数) → mimus_update(m) → 读结果去画。
 * 不调用 mimus_advance 的话，核心完全按宿主写的参数值算，和以前一样。
 *
 * 各项的合成顺序是固定的：
 *   宿主写的值 → 动作（按层，0 层最先）→ 表情 → 眨眼（相乘）→ 呼吸（相加）→ 跟随（相加）→ 物理（相加，输入取前面几步的结果）→ 口型（相加）
 * 最后夹到参数的范围内。
 *
 * 内部按固定的 1/120 秒小步走，所以帧率高低不影响结果。 */
enum {
    MIMUS_AUTO_BLINK = 1, MIMUS_AUTO_BREATH = 2, MIMUS_AUTO_LOOK = 4,
    MIMUS_AUTO_PHYSICS = 8, MIMUS_AUTO_LIP = 16, MIMUS_AUTO_ALL = 31
};
MIMUS_API void mimus_advance(mimus_model* m, float dt);
MIMUS_API void mimus_set_auto(mimus_model* m, uint32_t flags);     /* 默认全开 */
MIMUS_API void mimus_set_look(mimus_model* m, float x, float y);   /* 看向哪里，-1..1；x 右为正，y 下为正 */
MIMUS_API void mimus_set_talking(mimus_model* m, uint32_t on);     /* 没有语音时：按说话的节奏自动开合嘴 */
MIMUS_API void mimus_set_mouth(mimus_model* m, float level);       /* 有语音时：直接给音量 0..1；负数 = 不用音量 */
/* 元音口型（模型里给了各个元音的嘴形数据才有效果）。vowel：0 不发音，1 あ 2 い 3 う 4 え 5 お；level：0..1 的强度。
 * 宿主按台词一个字一个字地调用。没有调用过（vowel = 0）而 mimus_set_talking 开着时，核心自己随机换元音。 */
enum { MIMUS_VOWEL_NONE = 0, MIMUS_VOWEL_A = 1, MIMUS_VOWEL_I = 2, MIMUS_VOWEL_U = 3, MIMUS_VOWEL_E = 4, MIMUS_VOWEL_O = 5 };
MIMUS_API void mimus_set_vowel(mimus_model* m, uint32_t vowel, float level);
MIMUS_API void mimus_set_wind(mimus_model* m, float x);            /* 横向的风，正 = 吹向画面右 */
MIMUS_API void mimus_seed(mimus_model* m, uint32_t seed);          /* 眨眼等随机行为的种子 */
/* 合成之后、真正使用的参数值（只读，长度 = 参数个数），在 mimus_update 之后有效 */
MIMUS_API const float* mimus_param_final(const mimus_model* m);

/* 动作（模型文件里带了动作数据才有）
 *
 * 动作在“层”上播放，一共 MIMUS_MOTION_LAYERS 层，各层同时生效，后面的层盖在前面的层上面。
 * 同一层里一次只有一个当前动作：换动作时旧的淡出、新的淡入。
 * 一个动作只影响它自己有曲线的那些参数，别的参数不受影响。
 *
 * 优先级：待机 < 普通 < 强制。mimus_motion_play 在当前动作的优先级更高或相同时会被拒绝（返回 0），
 * “强制”总能打断。mimus_motion_queue 不打断，等当前动作播完再接上（每层只记一个，后来的同级或更高的替换它）。
 * mimus_motion_set_idle 指定这一层空下来时自动循环的动作。
 *
 * 时间由 mimus_advance 推进。事件：动作播到带标记的时刻时记下来，
 * 在下一次 mimus_advance 之前用 mimus_event_* 读取（一次最多 16 个）。 */
enum { MIMUS_PRIORITY_IDLE = 1, MIMUS_PRIORITY_NORMAL = 2, MIMUS_PRIORITY_FORCE = 3 };
#define MIMUS_MOTION_LAYERS 4
MIMUS_API uint32_t    mimus_motion_count(const mimus_model* m);
MIMUS_API const char* mimus_motion_name(const mimus_model* m, uint32_t i);
MIMUS_API float       mimus_motion_duration(const mimus_model* m, uint32_t i);   /* 秒 */
MIMUS_API uint32_t    mimus_motion_loops(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_motion_find(const mimus_model* m, const char* name);  /* -1 = 没有 */
MIMUS_API uint32_t mimus_motion_play(mimus_model* m, uint32_t layer, int32_t motion, uint32_t priority);   /* 1 = 开始播了 */
MIMUS_API uint32_t mimus_motion_queue(mimus_model* m, uint32_t layer, int32_t motion, uint32_t priority);  /* 1 = 已播或已排上 */
MIMUS_API void     mimus_motion_set_idle(mimus_model* m, uint32_t layer, int32_t motion);                  /* -1 = 不要待机动作 */
MIMUS_API void     mimus_motion_stop(mimus_model* m, uint32_t layer, float fade);       /* fade 秒内淡出；负数 = 用动作自己的 */
MIMUS_API void     mimus_motion_set_weight(mimus_model* m, uint32_t layer, float weight); /* 这一层的总权重 0..1，默认 1 */
MIMUS_API void     mimus_motion_set_speed(mimus_model* m, uint32_t layer, float speed);   /* 播放速度，默认 1 */
MIMUS_API int32_t  mimus_motion_current(const mimus_model* m, uint32_t layer);          /* 当前动作，-1 = 没有 */
MIMUS_API float    mimus_motion_time(const mimus_model* m, uint32_t layer);             /* 当前动作播到第几秒 */
MIMUS_API uint32_t    mimus_event_count(const mimus_model* m);
MIMUS_API const char* mimus_event_name(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t    mimus_event_motion(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t    mimus_event_layer(const mimus_model* m, uint32_t i);
/* 动作里“模型整体透明度”曲线的结果，0..1，没有这种曲线时恒为 1。核心不替宿主乘，画的时候自己用。 */
MIMUS_API float    mimus_model_opacity(const mimus_model* m);

/* 表情：对一组参数做相加、相乘或覆盖，叠在动作之上、眨眼等自动行为之下。
 * mimus_expression_set 换表情：旧的淡出、新的淡入；expr = -1 表示回到没有表情。fade 为负 = 用表情自带的秒数。 */
MIMUS_API uint32_t    mimus_expression_count(const mimus_model* m);
MIMUS_API const char* mimus_expression_name(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_expression_find(const mimus_model* m, const char* name);
MIMUS_API void        mimus_expression_set(mimus_model* m, int32_t expr, float fade);
MIMUS_API int32_t     mimus_expression_current(const mimus_model* m);

/* 姿势切换：一组互斥的部件，同一时间只显示其中一个（比如放下的手臂和举起的手臂各画一套）。
 * mimus_pose_set 换成第 choice 个，旧的淡出、新的淡入；choice = -1 表示都不显示。fade 为负 = 用模型里写的秒数。
 * 时间由 mimus_advance 推进。 */
MIMUS_API uint32_t    mimus_pose_count(const mimus_model* m);
MIMUS_API const char* mimus_pose_name(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_pose_find(const mimus_model* m, const char* name);
MIMUS_API uint32_t    mimus_pose_option_count(const mimus_model* m, uint32_t i);
MIMUS_API const char* mimus_pose_option_name(const mimus_model* m, uint32_t i, uint32_t k);   /* 就是那个组的名字 */
MIMUS_API int32_t     mimus_pose_current(const mimus_model* m, uint32_t i);
MIMUS_API void        mimus_pose_set(mimus_model* m, uint32_t i, int32_t choice, float fade);

/* 材质：模型给某些网格指定了着色器的名字和一组数，核心原样交给宿主，由宿主决定怎么画。
 * mimus_mesh_material 返回材质序号，-1 = 这个网格用普通的画法。 */
MIMUS_API int32_t      mimus_mesh_material(const mimus_model* m, uint32_t mesh);
MIMUS_API uint32_t     mimus_material_count(const mimus_model* m);
MIMUS_API const char*  mimus_material_name(const mimus_model* m, uint32_t i);
MIMUS_API const char*  mimus_material_shader(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t     mimus_material_param_count(const mimus_model* m, uint32_t i);
MIMUS_API const float* mimus_material_params(const mimus_model* m, uint32_t i);

/* 点击区域：模型里给某些网格起了名字。mimus_hit_test 返回盖住 (x, y) 的最上面那个区域的序号，-1 = 没点中。
 * x、y 是画布像素，和网格顶点同一坐标系；按 mimus_update 之后的形状判断，完全透明的网格不算。 */
MIMUS_API uint32_t    mimus_hit_count(const mimus_model* m);
MIMUS_API const char* mimus_hit_name(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t    mimus_hit_mesh(const mimus_model* m, uint32_t i);
MIMUS_API int32_t     mimus_hit_test(const mimus_model* m, float x, float y);

/* 自定义数据：挂在模型或某个对象上的 键 → 值。核心不解释内容，原样交给宿主。 */
enum { MIMUS_USER_MODEL = 0, MIMUS_USER_PARAM = 1, MIMUS_USER_GROUP = 2, MIMUS_USER_MESH = 3,
       MIMUS_USER_DEFORMER = 4, MIMUS_USER_MOTION = 5, MIMUS_USER_EXPRESSION = 6 };
MIMUS_API const char* mimus_user_data(const mimus_model* m, uint32_t kind, uint32_t target, const char* key); /* 没有 = NULL */
MIMUS_API uint32_t    mimus_user_count(const mimus_model* m);
MIMUS_API uint32_t    mimus_user_kind(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t    mimus_user_target(const mimus_model* m, uint32_t i);
MIMUS_API const char* mimus_user_key(const mimus_model* m, uint32_t i);
MIMUS_API const char* mimus_user_value(const mimus_model* m, uint32_t i);

/* 网格（不变的部分） */
MIMUS_API uint32_t        mimus_mesh_count(const mimus_model* m);
MIMUS_API const char*     mimus_mesh_name(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_vertex_count(const mimus_model* m, uint32_t i);
MIMUS_API const float*    mimus_mesh_uvs(const mimus_model* m, uint32_t i);       /* u,v 交替 */
MIMUS_API uint32_t        mimus_mesh_index_count(const mimus_model* m, uint32_t i);
MIMUS_API const uint16_t* mimus_mesh_indices(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_texture(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_blend(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_flags(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_mask_count(const mimus_model* m, uint32_t i);
MIMUS_API const uint32_t* mimus_mesh_masks(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_multiply_color(const mimus_model* m, uint32_t i); /* RGBA */
MIMUS_API uint32_t        mimus_mesh_screen_color(const mimus_model* m, uint32_t i);

/* 网格（mimus_update 之后的结果） */
MIMUS_API const float*    mimus_mesh_positions(const mimus_model* m, uint32_t i); /* x,y 交替，画布像素 */
MIMUS_API float           mimus_mesh_opacity(const mimus_model* m, uint32_t i);
/* 这一帧的颜色，6 个数（0..1）：乘色 r g b、屏幕色 r g b。已经包含上面两个固定的颜色，
 * 模型里给了“颜色随参数变化”的数据时会跟着变。画的时候：结果 = 贴图 × 乘色，再和屏幕色做滤色。 */
MIMUS_API const float*    mimus_mesh_color(const mimus_model* m, uint32_t i);
MIMUS_API uint32_t        mimus_mesh_changed(const mimus_model* m, uint32_t i);   /* 本帧顶点是否变过 */
/* 长度 = 网格个数；从后往前画的顺序 */
MIMUS_API const uint32_t* mimus_render_order(const mimus_model* m);

#ifdef __cplusplus
}
#endif
#endif
