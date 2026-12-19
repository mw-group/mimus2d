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
    MIMUS_ERR_SEAL = 12        /* 封装文件没有先解封、校验失败，或这个构建只接受封装文件 */
};

enum { MIMUS_KIND_MODEL = 1, MIMUS_KIND_TEXTURE = 2 };
#define MIMUS_SEAL_HEADER 32

enum { MIMUS_BLEND_NORMAL = 0, MIMUS_BLEND_ADD = 1, MIMUS_BLEND_MULTIPLY = 2 };
enum { MIMUS_MESH_MASK_INVERTED = 1 };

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
 *   宿主写的值 → 眨眼（相乘）→ 呼吸（相加）→ 跟随（相加）→ 物理（相加，输入取前面几步的结果）→ 口型（相加）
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
MIMUS_API void mimus_set_wind(mimus_model* m, float x);            /* 横向的风，正 = 吹向画面右 */
MIMUS_API void mimus_seed(mimus_model* m, uint32_t seed);          /* 眨眼等随机行为的种子 */
/* 合成之后、真正使用的参数值（只读，长度 = 参数个数），在 mimus_update 之后有效 */
MIMUS_API const float* mimus_param_final(const mimus_model* m);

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
MIMUS_API uint32_t        mimus_mesh_changed(const mimus_model* m, uint32_t i);   /* 本帧顶点是否变过 */
/* 长度 = 网格个数；从后往前画的顺序 */
MIMUS_API const uint32_t* mimus_render_order(const mimus_model* m);

#ifdef __cplusplus
}
#endif
#endif
