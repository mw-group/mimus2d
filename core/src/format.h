// .mimus 文件里的记录布局（见 docs/FORMAT.md）。全部是 4 字节字段，小端。
#ifndef MIMUS_FORMAT_H
#define MIMUS_FORMAT_H

#include <stdint.h>

namespace mimus {

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t i32;
typedef uint64_t u64;

constexpr u32 fourcc(char a, char b, char c, char d) {
    return (u32)(u8)a | (u32)(u8)b << 8 | (u32)(u8)c << 16 | (u32)(u8)d << 24;
}

constexpr u32 kMagic = fourcc('M', 'I', 'M', '2');
constexpr u32 kFormatMajor = 1;
constexpr u32 kMaxAxes = 6;
constexpr u32 kMaxCorners = 1u << kMaxAxes;
constexpr u32 kMaxKeyforms = 1u << 16;
constexpr u32 kMaxLattice = 64;
constexpr u32 kMaxLinks = 8;

struct FileHeader {
    u32 magic;
    u16 major, minor;
    u32 file_size;
    u32 chunk_count;
    u32 flags;
    u32 reserved[3];
};
struct ChunkEntry { u32 id, offset, size; };

struct InfoRec { float width, height, origin_x, origin_y, ppu; u32 texture_count; };
struct ParamRec { u32 name; float min, max, def; u32 flags; };
struct GroupRec { u32 name; i32 parent; float opacity; u32 flags; };
struct AxisRec { u32 param, key_first, key_count; };
struct BindRec { u32 axis_first, axis_count; };

enum : u32 { kLattice = 0, kPivot = 1 };
struct DeformerRec {
    u32 name; i32 parent; i32 group; u32 type; u32 binding; u32 keyform_first;
    u32 cols, rows; u32 flags;
};
// 叠加式关键形状：在对象自己的形状混合完之后，再加上一份“偏移量”的混合结果。
// kind 0 = 网格（每个关键形状是 顶点数×2 个偏移），1 = 变形器
// （格子：点数×2 个偏移；轴心：原点x、原点y、角度、缩放 四个偏移）。
// 记录按 (kind, target) 从小到大排列。
struct AddRec { u32 kind, target, binding, keyform_first; };

// 物理：一条摆锤链。锚点被输入参数带着左右移动，链上的质点因为惯性落在后面，
// 再被重力拉回来；各节的偏移写回输出参数。
struct PhysRec {
    u32 name; u32 link_count; float link_length, gravity, damping, wind;
    u32 in_first, in_count, out_first, out_count;
};
// 输入：weight = 参数从默认值走到头时锚点移动多少（和 link_length 同一单位）。
// 输出：weight = 该节甩到水平时给参数加多少；link = 第几节（0 起）；
//       flags 位 0 = 取“相对上一节多弯了多少”而不是相对锚点的偏移。
struct PhysIoRec { u32 param; float weight; u32 link; u32 flags; };

// 自动行为：眨眼、呼吸、跟随、口型。各个数的含义见 docs/FORMAT.md。
enum : u32 { kAutoBlink = 1, kAutoBreath = 2, kAutoLook = 3, kAutoLip = 4 };
struct AutoRec { u32 type; u32 param; float a, b, c, d; };

struct MeshRec {
    u32 name; i32 parent; i32 group; u32 binding; u32 keyform_first; u32 vertex_count;
    u32 uv_first; u32 index_first; u32 index_count; u32 texture; u32 blend; u32 flags;
    u32 mask_first; u32 mask_count; u32 multiply; u32 screen; u32 reserved;
};

static_assert(sizeof(FileHeader) == 32, "FileHeader");
static_assert(sizeof(AddRec) == 16, "AddRec");
static_assert(sizeof(PhysRec) == 40, "PhysRec");
static_assert(sizeof(PhysIoRec) == 16, "PhysIoRec");
static_assert(sizeof(AutoRec) == 24, "AutoRec");
static_assert(sizeof(ChunkEntry) == 12, "ChunkEntry");
static_assert(sizeof(InfoRec) == 24, "InfoRec");
static_assert(sizeof(ParamRec) == 20, "ParamRec");
static_assert(sizeof(GroupRec) == 16, "GroupRec");
static_assert(sizeof(AxisRec) == 12, "AxisRec");
static_assert(sizeof(BindRec) == 8, "BindRec");
static_assert(sizeof(DeformerRec) == 36, "DeformerRec");
static_assert(sizeof(MeshRec) == 68, "MeshRec");

// 每个关键形状占多少个 float
constexpr u32 kPivotStride = 5;       // 透明度, 原点x, 原点y, 角度, 缩放
constexpr u32 kMeshHeader = 2;        // 透明度, 绘制顺序
constexpr u32 kLatticeHeader = 1;     // 透明度
// 变形器的运行时状态占多少个 float
constexpr u32 kPivotAdd = 4;          // 叠加到轴心上的偏移：原点x, 原点y, 角度, 缩放
constexpr u32 kPivotState = 6;        // 2x3 仿射矩阵 a b c d tx ty

}  // namespace mimus
#endif
