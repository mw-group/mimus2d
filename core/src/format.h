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
// key_count 的最高位 = 这根轴用平滑插值（1.5）：关键形状之间走曲线而不是折线
struct AxisRec { u32 param, key_first, key_count; };
constexpr u32 kAxisSmooth = 1u << 31;
inline u32 axis_keys(const AxisRec& a) { return a.key_count & ~kAxisSmooth; }
inline bool axis_smooth(const AxisRec& a) { return (a.key_count & kAxisSmooth) != 0 && axis_keys(a) >= 3; }
constexpr u32 kParamRepeat = 1;       // ParamRec.flags：超出范围时绕回来，而不是停在两端（1.5）
constexpr u32 kFlipX = 1, kFlipY = 2; // DeformerRec.flags：轴心变形器左右、上下翻转（1.5）
constexpr u32 kMeshCull = 2;          // MeshRec.flags：翻到背面时不画（1.5）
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
// 类型 5（1.6）：元音口型。a = 哪个元音（1 あ 2 い 3 う 4 え 5 お），b = 这个元音完全发出来时给参数加多少。
enum : u32 { kAutoBlink = 1, kAutoBreath = 2, kAutoLook = 3, kAutoLip = 4, kAutoVowel = 5 };
constexpr u32 kVowels = 5;
struct AutoRec { u32 type; u32 param; float a, b, c, d; };

// —— 动作与表情（1.3）——
// 动作：若干条曲线，每条控制一个目标（参数、组的透明度、模型整体透明度）随时间怎么变。
// 曲线由关键点组成，每个关键点占 kCurveStride 个 float：
//   时间, 值, 这一段的类型(0 直线 / 1 阶梯 / 2 贝塞尔), 控制点1 时间, 控制点1 值, 控制点2 时间, 控制点2 值
// “这一段”指从这个关键点到下一个关键点；最后一个关键点的类型和控制点不使用。
constexpr u32 kCurveStride = 7;
constexpr u32 kMotionLayers = 4;      // 同时混合的动作层数
constexpr u32 kLayerSlots = 3;        // 每层：1 个当前动作 + 2 个正在淡出的
constexpr u32 kMaxFired = 16;         // 一次 advance 里最多记多少个事件
constexpr u32 kExprSlots = 4;         // 同时在淡入淡出的表情个数
enum : u32 { kTargetParam = 0, kTargetGroup = 1, kTargetModel = 2 };
enum : u32 { kSegLinear = 0, kSegStep = 1, kSegBezier = 2 };
enum : u32 { kMotionLoop = 1 };
struct MotionRec {
    u32 name; float duration, fade_in, fade_out; u32 flags;
    u32 curve_first, curve_count, event_first, event_count;
};
// fade_in / fade_out 为负 = 用动作自己的；否则这条曲线单独用这个秒数
struct CurveRec { u32 target_kind, target, key_first, key_count; float fade_in, fade_out; };
struct EventRec { float time; u32 name; };
// 表情：一组“对参数做什么”。mode 0 相加、1 相乘、2 覆盖。
enum : u32 { kExprAdd = 0, kExprMultiply = 1, kExprOverride = 2 };
struct ExprRec { u32 name; float fade; u32 item_first, item_count; };
struct ExprItemRec { u32 param, mode; float value; };

// —— 粘合与颜色（1.4）——
// 粘合：让两个网格里成对的顶点保持贴在一起（或保持固定的间距），用来消掉关节处的裂口。
// 每一对：U16P 里两个顶点序号（a 的、b 的）；F32P 里三个数：w、间距x、间距y。
//   “间距”是默认姿势下 b 的顶点相对 a 的顶点的位置（两点本来重合就是 0, 0）。
//   两个顶点各自算完之后，把它们拉到满足这个间距的位置：w = 0 时 a 不动、b 迁就 a；w = 1 反过来；0.5 各让一半。
//   strength 是整体的力度，0 = 不粘，1 = 完全粘住。
struct GlueRec { u32 mesh_a, mesh_b, pair_first, pair_count, data_first; float strength; };
constexpr u32 kGlueData = 3;
// 颜色：网格的乘色、屏幕色随参数变化。每个关键形状 6 个数：乘色 r g b、屏幕色 r g b（0..1）。
// 一个网格可以有多条（各自的轴）：乘色相乘，屏幕色按“滤色”叠加，再叠到网格固定的颜色上。
// 记录按 mesh 从小到大排列。
struct ColorRec { u32 mesh, binding, keyform_first, reserved; };
constexpr u32 kColorStride = 6;

// —— 1.6 ——
// 姿势切换：一组互斥的部件（组），同一时间只显示其中一个，切换时交叉淡化。
// 比如“手臂放下”和“手臂举起”各画一套，或者正脸和侧脸。组的序号放在 U32P 里。
// default_choice：一开始显示第几个，-1 = 都不显示。
struct PoseRec { u32 name, group_first, group_count; i32 default_choice; float fade; };
constexpr u32 kMaxPoseOptions = 32;
// 材质：给网格指定一个着色器的名字和一组数。核心不解释，原样交给宿主去画（自定义着色器的入口）。
// 网格通过 MeshRec 最后一个字段引用：0 = 没有，否则是材质序号 + 1。
struct MaterialRec { u32 name, shader, param_first, param_count; };

// —— 1.5 ——
// 组的绘制顺序：有这条记录的组，它里面的网格作为一个整体参与排序（整体的位置 = 组的顺序值，可以随参数变），
// 组内部再按各自的顺序值排。用来让“整条手臂”一起移到身体前面或后面。
struct GordRec { u32 group, binding, keyform_first, reserved; };
// 点击区域：给一个网格起个名字，宿主可以问“这个点点中了哪个区域”。
struct HitRec { u32 name, mesh; };
// 自定义数据：挂在模型或某个对象上的 键 → 值（都是字符串）。
// kind：0 模型（target 填 0），1 参数，2 组，3 网格，4 变形器，5 动作，6 表情
struct UserRec { u32 kind, target, key, value; };

struct MeshRec {
    u32 name; i32 parent; i32 group; u32 binding; u32 keyform_first; u32 vertex_count;
    u32 uv_first; u32 index_first; u32 index_count; u32 texture; u32 blend; u32 flags;
    u32 mask_first; u32 mask_count; u32 multiply; u32 screen; u32 material;   // material：0 = 没有，否则材质序号 + 1（1.6）
};

static_assert(sizeof(FileHeader) == 32, "FileHeader");
static_assert(sizeof(MotionRec) == 36, "MotionRec");
static_assert(sizeof(GlueRec) == 24, "GlueRec");
static_assert(sizeof(GordRec) == 16, "GordRec");
static_assert(sizeof(PoseRec) == 20, "PoseRec");
static_assert(sizeof(MaterialRec) == 16, "MaterialRec");
static_assert(sizeof(HitRec) == 8, "HitRec");
static_assert(sizeof(UserRec) == 16, "UserRec");
static_assert(sizeof(ColorRec) == 16, "ColorRec");
static_assert(sizeof(CurveRec) == 24, "CurveRec");
static_assert(sizeof(EventRec) == 8, "EventRec");
static_assert(sizeof(ExprRec) == 16, "ExprRec");
static_assert(sizeof(ExprItemRec) == 12, "ExprItemRec");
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
