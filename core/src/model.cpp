// 读取、校验 .mimus，建立运行时模型，以及各个只读查询接口。
#include "../../include/mimus2d.h"
#include "model.h"
#include "pack.h"
#include "seal.h"

using namespace mimus;

namespace {

template <typename T>
bool get_chunk(const u8* data, const FileHeader* h, u32 id, mimus_view<T>* out) {
    const ChunkEntry* dir = (const ChunkEntry*)(data + sizeof(FileHeader));
    out->ptr = nullptr;
    out->count = 0;
    for (u32 i = 0; i < h->chunk_count; i++) {
        if (dir[i].id != id) continue;
        if (dir[i].size % sizeof(T)) return false;
        out->ptr = (const T*)(data + dir[i].offset);
        out->count = dir[i].size / (u32)sizeof(T);
        return true;
    }
    return true;  // 没有这个块 = 0 条
}

bool name_ok(const mimus_model& m, u32 off) { return off < m.strs.count; }

// 绑定的关键形状个数；不合法返回 0
u64 keyform_count(const mimus_model& m, u32 bind) {
    const BindRec& b = m.binds[bind];
    u64 n = 1;
    for (u32 a = 0; a < b.axis_count; a++) n *= axis_keys(m.axes[b.axis_first + a]);
    return n;
}

bool range_ok(u64 first, u64 count, u64 total) { return first <= total && count <= total - first; }

// 解析并校验。成功后 m 里的只读视图都可以放心使用。
int32_t parse(const void* vdata, u32 size, mimus_model* m) {
    const u8* data = (const u8*)vdata;
    // 先把整个结构清零：调用方给的是栈上没初始化的内存，后面只填“文件里有什么”，
    // 运行状态（眨眼的时刻、口型、物理……）不清零的话，初始值就是栈上碰巧留下的东西。
    {
        volatile u8* z = (volatile u8*)m;
        for (u64 i = 0; i < sizeof(*m); i++) z[i] = 0;
    }
    if (!data) return MIMUS_ERR_TOO_SMALL;
    if ((uintptr_t)data & 3) return MIMUS_ERR_ALIGN;
    if (is_sealed(data, size)) {
        // 封装文件：必须先用 mimus_unseal 解封过，这里取出里面的明文。
        // 可以是单独封装的模型，也可以是封装的模型包（取包里的第一个模型）。
        if (!sealed_payload(data, size, MIMUS_KIND_MODEL, &data, &size) &&
            !pack_model(vdata, size, &data, &size)) return MIMUS_ERR_SEAL;
    } else {
#ifdef MIMUS_SEALED_ONLY
        return MIMUS_ERR_SEAL;   // 这个构建只接受封装过的模型
#endif
        if (is_pack(data, size) && !pack_model(vdata, size, &data, &size)) return MIMUS_ERR_CHUNK;   // 明文的模型包
    }
    if (size < sizeof(FileHeader)) return MIMUS_ERR_TOO_SMALL;
    const FileHeader* h = (const FileHeader*)data;
    if (h->magic != kMagic) return MIMUS_ERR_MAGIC;
    if (h->major != kFormatMajor) return MIMUS_ERR_VERSION;
    if (h->file_size > size || h->file_size < sizeof(FileHeader)) return MIMUS_ERR_TOO_SMALL;

    // 块目录
    u64 dir_end = sizeof(FileHeader) + (u64)h->chunk_count * sizeof(ChunkEntry);
    if (dir_end > h->file_size) return MIMUS_ERR_CHUNK;
    const ChunkEntry* dir = (const ChunkEntry*)(data + sizeof(FileHeader));
    for (u32 i = 0; i < h->chunk_count; i++) {
        if (dir[i].offset & 3) return MIMUS_ERR_CHUNK;
        if (dir[i].offset < dir_end) return MIMUS_ERR_CHUNK;
        if (!range_ok(dir[i].offset, dir[i].size, h->file_size)) return MIMUS_ERR_CHUNK;
    }

    mimus_view<InfoRec> info;
    if (!get_chunk(data, h, fourcc('I', 'N', 'F', 'O'), &info) || info.count != 1) return MIMUS_ERR_CHUNK;
    m->info = info.ptr;
    if (!get_chunk(data, h, fourcc('S', 'T', 'R', 'S'), &m->strs) ||
        !get_chunk(data, h, fourcc('P', 'A', 'R', 'M'), &m->params) ||
        !get_chunk(data, h, fourcc('G', 'R', 'U', 'P'), &m->groups) ||
        !get_chunk(data, h, fourcc('A', 'X', 'I', 'S'), &m->axes) ||
        !get_chunk(data, h, fourcc('B', 'I', 'N', 'D'), &m->binds) ||
        !get_chunk(data, h, fourcc('D', 'E', 'F', 'M'), &m->deformers) ||
        !get_chunk(data, h, fourcc('M', 'E', 'S', 'H'), &m->meshes) ||
        !get_chunk(data, h, fourcc('A', 'D', 'D', 'K'), &m->adds) ||
        !get_chunk(data, h, fourcc('P', 'H', 'Y', 'S'), &m->phys) ||
        !get_chunk(data, h, fourcc('P', 'H', 'I', 'O'), &m->phys_io) ||
        !get_chunk(data, h, fourcc('A', 'U', 'T', 'O'), &m->autos) ||
        !get_chunk(data, h, fourcc('M', 'O', 'T', 'N'), &m->motions) ||
        !get_chunk(data, h, fourcc('M', 'C', 'R', 'V'), &m->curves) ||
        !get_chunk(data, h, fourcc('M', 'E', 'V', 'T'), &m->events) ||
        !get_chunk(data, h, fourcc('E', 'X', 'P', 'R'), &m->exprs) ||
        !get_chunk(data, h, fourcc('E', 'X', 'P', 'I'), &m->expr_items) ||
        !get_chunk(data, h, fourcc('G', 'L', 'U', 'E'), &m->glues) ||
        !get_chunk(data, h, fourcc('C', 'O', 'L', 'R'), &m->colors) ||
        !get_chunk(data, h, fourcc('G', 'O', 'R', 'D'), &m->gords) ||
        !get_chunk(data, h, fourcc('H', 'I', 'T', 'A'), &m->hits) ||
        !get_chunk(data, h, fourcc('U', 'S', 'E', 'R'), &m->users) ||
        !get_chunk(data, h, fourcc('P', 'O', 'S', 'E'), &m->poses) ||
        !get_chunk(data, h, fourcc('M', 'A', 'T', 'L'), &m->materials) ||
        !get_chunk(data, h, fourcc('F', '3', '2', 'P'), &m->f32) ||
        !get_chunk(data, h, fourcc('U', '1', '6', 'P'), &m->u16s) ||
        !get_chunk(data, h, fourcc('U', '3', '2', 'P'), &m->u32s))
        return MIMUS_ERR_CHUNK;

    if (m->strs.count && m->strs[m->strs.count - 1] != 0) return MIMUS_ERR_STRING;

    for (u32 i = 0; i < m->params.count; i++) {
        const ParamRec& p = m->params[i];
        if (!name_ok(*m, p.name)) return MIMUS_ERR_STRING;
        if (!(p.min <= p.max)) return MIMUS_ERR_PARAM;   // 同时挡住 NaN
    }
    for (u32 i = 0; i < m->groups.count; i++) {
        const GroupRec& g = m->groups[i];
        if (!name_ok(*m, g.name)) return MIMUS_ERR_STRING;
        if (g.parent < -1 || g.parent >= (i32)i) return MIMUS_ERR_GROUP;
    }
    for (u32 i = 0; i < m->axes.count; i++) {
        const AxisRec& a = m->axes[i];
        u32 kc = axis_keys(a);
        if (a.param >= m->params.count || kc < 1) return MIMUS_ERR_BINDING;
        if (!range_ok(a.key_first, kc, m->f32.count)) return MIMUS_ERR_BINDING;
        for (u32 k = 1; k < kc; k++)
            if (!(m->f32[a.key_first + k - 1] < m->f32[a.key_first + k])) return MIMUS_ERR_BINDING;
    }
    for (u32 i = 0; i < m->binds.count; i++) {
        const BindRec& b = m->binds[i];
        if (b.axis_count > kMaxAxes || !range_ok(b.axis_first, b.axis_count, m->axes.count))
            return MIMUS_ERR_BINDING;
        if (keyform_count(*m, i) > kMaxKeyforms) return MIMUS_ERR_BINDING;
        // 一次最多混合多少个关键形状：折线的轴取 2 个，平滑的轴取 4 个，乘起来不能超过上限
        u64 mix = 1;
        for (u32 a = 0; a < b.axis_count; a++) mix *= axis_smooth(m->axes[b.axis_first + a]) ? 4 : 2;
        if (mix > kMaxCorners) return MIMUS_ERR_BINDING;
    }
    for (u32 i = 0; i < m->deformers.count; i++) {
        const DeformerRec& d = m->deformers[i];
        if (!name_ok(*m, d.name)) return MIMUS_ERR_STRING;
        if (d.parent < -1 || d.parent >= (i32)i) return MIMUS_ERR_DEFORMER;
        if (d.group < -1 || d.group >= (i32)m->groups.count) return MIMUS_ERR_DEFORMER;
        if (d.binding >= m->binds.count) return MIMUS_ERR_DEFORMER;
        u64 stride;
        if (d.type == kLattice) {
            if (d.cols < 1 || d.cols > kMaxLattice || d.rows < 1 || d.rows > kMaxLattice)
                return MIMUS_ERR_DEFORMER;
            stride = kLatticeHeader + (u64)(d.cols + 1) * (d.rows + 1) * 2;
        } else if (d.type == kPivot) {
            stride = kPivotStride;
        } else {
            return MIMUS_ERR_DEFORMER;
        }
        if (!range_ok(d.keyform_first, keyform_count(*m, d.binding) * stride, m->f32.count))
            return MIMUS_ERR_DEFORMER;
    }
    for (u32 i = 0; i < m->meshes.count; i++) {
        const MeshRec& s = m->meshes[i];
        if (!name_ok(*m, s.name)) return MIMUS_ERR_STRING;
        if (s.parent < -1 || s.parent >= (i32)m->deformers.count) return MIMUS_ERR_MESH;
        if (s.group < -1 || s.group >= (i32)m->groups.count) return MIMUS_ERR_MESH;
        if (s.binding >= m->binds.count) return MIMUS_ERR_MESH;
        if (s.vertex_count < 1 || s.vertex_count > 65535) return MIMUS_ERR_MESH;
        u64 stride = kMeshHeader + (u64)s.vertex_count * 2;
        if (!range_ok(s.keyform_first, keyform_count(*m, s.binding) * stride, m->f32.count))
            return MIMUS_ERR_MESH;
        if (!range_ok(s.uv_first, (u64)s.vertex_count * 2, m->f32.count)) return MIMUS_ERR_MESH;
        if (s.index_count % 3 || !range_ok(s.index_first, s.index_count, m->u16s.count))
            return MIMUS_ERR_MESH;
        for (u32 k = 0; k < s.index_count; k++)
            if (m->u16s[s.index_first + k] >= s.vertex_count) return MIMUS_ERR_MESH;
        if (!range_ok(s.mask_first, s.mask_count, m->u32s.count)) return MIMUS_ERR_MESH;
        for (u32 k = 0; k < s.mask_count; k++)
            if (m->u32s[s.mask_first + k] >= m->meshes.count) return MIMUS_ERR_MESH;
        if (s.blend > MIMUS_BLEND_MULTIPLY) return MIMUS_ERR_MESH;
        if (s.texture >= m->info->texture_count) return MIMUS_ERR_MESH;
        if (s.material > m->materials.count) return MIMUS_ERR_MESH;
    }
    for (u32 i = 0; i < m->adds.count; i++) {
        const AddRec& a = m->adds[i];
        if (a.binding >= m->binds.count) return MIMUS_ERR_BINDING;
        u64 stride;
        if (a.kind == 0) {
            if (a.target >= m->meshes.count) return MIMUS_ERR_MESH;
            stride = (u64)m->meshes[a.target].vertex_count * 2;
        } else if (a.kind == 1) {
            if (a.target >= m->deformers.count) return MIMUS_ERR_DEFORMER;
            const DeformerRec& d = m->deformers[a.target];
            stride = d.type == kLattice ? (u64)(d.cols + 1) * (d.rows + 1) * 2 : kPivotAdd;
        } else {
            return MIMUS_ERR_BINDING;
        }
        if (!range_ok(a.keyform_first, keyform_count(*m, a.binding) * stride, m->f32.count))
            return MIMUS_ERR_BINDING;
        if (i > 0) {   // 必须按 (kind, target) 排好序，核心靠这个顺序找到每个对象的范围
            const AddRec& b = m->adds[i - 1];
            if (b.kind > a.kind || (b.kind == a.kind && b.target > a.target)) return MIMUS_ERR_BINDING;
        }
    }
    for (u32 i = 0; i < m->phys_io.count; i++)
        if (m->phys_io[i].param >= m->params.count) return MIMUS_ERR_PARAM;
    for (u32 i = 0; i < m->phys.count; i++) {
        const PhysRec& r = m->phys[i];
        if (!name_ok(*m, r.name)) return MIMUS_ERR_STRING;
        if (r.link_count < 1 || r.link_count > kMaxLinks) return MIMUS_ERR_PARAM;
        // 用“落在范围内”的写法同时挡住 NaN 和无穷大
        if (!(r.link_length > 1e-3f && r.link_length < 1e6f)) return MIMUS_ERR_PARAM;
        if (!(r.gravity >= 0 && r.gravity < 1e9f) || !(r.damping >= 0 && r.damping < 1e3f)) return MIMUS_ERR_PARAM;
        if (!(r.wind > -1e6f && r.wind < 1e6f)) return MIMUS_ERR_PARAM;
        if (!range_ok(r.in_first, r.in_count, m->phys_io.count) ||
            !range_ok(r.out_first, r.out_count, m->phys_io.count)) return MIMUS_ERR_PARAM;
        for (u32 k = 0; k < r.out_count; k++)
            if (m->phys_io[r.out_first + k].link >= r.link_count) return MIMUS_ERR_PARAM;
    }
    for (u32 i = 0; i < m->autos.count; i++) {
        const AutoRec& a = m->autos[i];
        if (a.type < kAutoBlink || a.type > kAutoVowel || a.param >= m->params.count) return MIMUS_ERR_PARAM;
        if (a.type == kAutoVowel && (!(a.a >= 1 && a.a <= (float)kVowels) || a.a != (float)(u32)a.a || !(a.b > -1e6f && a.b < 1e6f)))
            return MIMUS_ERR_PARAM;
    }
    for (u32 i = 0; i < m->poses.count; i++) {
        const PoseRec& p = m->poses[i];
        if (!name_ok(*m, p.name)) return MIMUS_ERR_STRING;
        if (p.group_count < 1 || p.group_count > kMaxPoseOptions) return MIMUS_ERR_GROUP;
        if (!range_ok(p.group_first, p.group_count, m->u32s.count)) return MIMUS_ERR_GROUP;
        for (u32 k = 0; k < p.group_count; k++)
            if (m->u32s[p.group_first + k] >= m->groups.count) return MIMUS_ERR_GROUP;
        if (p.default_choice < -1 || p.default_choice >= (i32)p.group_count) return MIMUS_ERR_GROUP;
        if (!(p.fade >= 0 && p.fade <= 1e4f)) return MIMUS_ERR_GROUP;
    }
    for (u32 i = 0; i < m->materials.count; i++) {
        const MaterialRec& r = m->materials[i];
        if (!name_ok(*m, r.name) || !name_ok(*m, r.shader)) return MIMUS_ERR_STRING;
        if (r.param_count > 64 || !range_ok(r.param_first, r.param_count, m->f32.count)) return MIMUS_ERR_MESH;
    }
    for (u32 i = 0; i < m->gords.count; i++) {
        const GordRec& g = m->gords[i];
        if (g.group >= m->groups.count || g.binding >= m->binds.count) return MIMUS_ERR_GROUP;
        if (!range_ok(g.keyform_first, keyform_count(*m, g.binding), m->f32.count)) return MIMUS_ERR_GROUP;
        if (i > 0 && m->gords[i - 1].group >= g.group) return MIMUS_ERR_GROUP;   // 每个组最多一条，按组排好序
    }
    for (u32 i = 0; i < m->hits.count; i++)
        if (!name_ok(*m, m->hits[i].name) || m->hits[i].mesh >= m->meshes.count) return MIMUS_ERR_MESH;
    for (u32 i = 0; i < m->users.count; i++) {
        const UserRec& u = m->users[i];
        if (!name_ok(*m, u.key) || !name_ok(*m, u.value)) return MIMUS_ERR_STRING;
        const u32 limit[] = {1, m->params.count, m->groups.count, m->meshes.count, m->deformers.count,
                             m->motions.count, m->exprs.count};
        if (u.kind > 6 || u.target >= limit[u.kind]) return MIMUS_ERR_CHUNK;
    }
    for (u32 i = 0; i < m->glues.count; i++) {
        const GlueRec& g = m->glues[i];
        if (g.mesh_a >= m->meshes.count || g.mesh_b >= m->meshes.count || g.mesh_a == g.mesh_b) return MIMUS_ERR_MESH;
        if (!(g.strength >= 0 && g.strength <= 1)) return MIMUS_ERR_MESH;
        if (!range_ok(g.pair_first, (u64)g.pair_count * 2, m->u16s.count) ||
            !range_ok(g.data_first, (u64)g.pair_count * kGlueData, m->f32.count)) return MIMUS_ERR_MESH;
        u32 va = m->meshes[g.mesh_a].vertex_count, vb = m->meshes[g.mesh_b].vertex_count;
        for (u32 k = 0; k < g.pair_count; k++) {
            if (m->u16s[g.pair_first + k * 2] >= va || m->u16s[g.pair_first + k * 2 + 1] >= vb) return MIMUS_ERR_MESH;
            const float* d = m->f32.ptr + g.data_first + k * kGlueData;
            if (!(d[0] >= 0 && d[0] <= 1)) return MIMUS_ERR_MESH;
            if (!(d[1] > -1e7f && d[1] < 1e7f) || !(d[2] > -1e7f && d[2] < 1e7f)) return MIMUS_ERR_MESH;
        }
    }
    for (u32 i = 0; i < m->colors.count; i++) {
        const ColorRec& c = m->colors[i];
        if (c.mesh >= m->meshes.count || c.binding >= m->binds.count) return MIMUS_ERR_MESH;
        if (!range_ok(c.keyform_first, keyform_count(*m, c.binding) * kColorStride, m->f32.count)) return MIMUS_ERR_MESH;
        if (i > 0 && m->colors[i - 1].mesh > c.mesh) return MIMUS_ERR_MESH;   // 必须按网格排好序
    }
    // 动作：所有时间、数值都必须是有限的数，范围写成“落在区间内”来同时挡住 NaN
    for (u32 i = 0; i < m->curves.count; i++)
        if (!curve_ok(*m, m->curves[i])) return MIMUS_ERR_MOTION;
    for (u32 i = 0; i < m->events.count; i++)
        if (!name_ok(*m, m->events[i].name)) return MIMUS_ERR_STRING;
    for (u32 i = 0; i < m->motions.count; i++) {
        const MotionRec& r = m->motions[i];
        if (!name_ok(*m, r.name)) return MIMUS_ERR_STRING;
        if (!(r.duration >= 1e-3f && r.duration <= 1e5f)) return MIMUS_ERR_MOTION;
        if (!(r.fade_in >= 0 && r.fade_in <= 1e4f) || !(r.fade_out >= 0 && r.fade_out <= 1e4f)) return MIMUS_ERR_MOTION;
        if (!range_ok(r.curve_first, r.curve_count, m->curves.count) ||
            !range_ok(r.event_first, r.event_count, m->events.count)) return MIMUS_ERR_MOTION;
        for (u32 k = 0; k < r.event_count; k++) {
            float t = m->events[r.event_first + k].time;
            if (!(t >= 0 && t <= r.duration)) return MIMUS_ERR_MOTION;
            if (k > 0 && !(m->events[r.event_first + k - 1].time <= t)) return MIMUS_ERR_MOTION;
        }
    }
    for (u32 i = 0; i < m->expr_items.count; i++) {
        const ExprItemRec& e = m->expr_items[i];
        if (e.param >= m->params.count || e.mode > kExprOverride) return MIMUS_ERR_MOTION;
        if (!(e.value > -1e9f && e.value < 1e9f)) return MIMUS_ERR_MOTION;
    }
    for (u32 i = 0; i < m->exprs.count; i++) {
        const ExprRec& e = m->exprs[i];
        if (!name_ok(*m, e.name)) return MIMUS_ERR_STRING;
        if (!(e.fade >= 0 && e.fade <= 1e4f)) return MIMUS_ERR_MOTION;
        if (!range_ok(e.item_first, e.item_count, m->expr_items.count)) return MIMUS_ERR_MOTION;
    }
    return MIMUS_OK;
}

// 从宿主给的内存里依次切出各个数组。base 为空时只统计大小。
struct Arena {
    u8* base;
    u64 used;
    template <typename T>
    T* take(u64 count) {
        u64 a = alignof(T);
        used = (used + a - 1) & ~(a - 1);
        T* p = base ? (T*)(base + used) : nullptr;
        used += count * sizeof(T);
        return p;
    }
};

u64 layout(mimus_model* m, void* memory) {
    Arena ar = {(u8*)memory, 0};
    ar.take<mimus_model>(1);

    m->param_values = ar.take<float>(m->params.count);
    m->param_prev = ar.take<float>(m->params.count);
    m->param_final = ar.take<float>(m->params.count);
    m->group_opacity = ar.take<float>(m->groups.count);
    m->group_final = ar.take<float>(m->groups.count);
    m->group_effective = ar.take<float>(m->groups.count);

    u64 corners = 0;
    m->bind_corner_first = ar.take<u32>(m->binds.count);
    for (u32 i = 0; i < m->binds.count; i++) {
        if (memory) m->bind_corner_first[i] = (u32)corners;
        u64 mix = 1;
        for (u32 a = 0; a < m->binds[i].axis_count; a++) mix *= axis_smooth(m->axes[m->binds[i].axis_first + a]) ? 4 : 2;
        corners += mix;
    }
    m->corner_keyform = ar.take<u32>(corners);
    m->corner_weight = ar.take<float>(corners);
    m->bind_corner_count = ar.take<u8>(m->binds.count);
    m->bind_dirty = ar.take<u8>(m->binds.count);

    u64 state = 0;
    m->def_state_first = ar.take<u32>(m->deformers.count);
    for (u32 i = 0; i < m->deformers.count; i++) {
        const DeformerRec& d = m->deformers[i];
        if (memory) m->def_state_first[i] = (u32)state;
        state += d.type == kLattice ? (u64)(d.cols + 1) * (d.rows + 1) * 2 : kPivotState;
    }
    m->def_state = ar.take<float>(state);
    m->def_opacity = ar.take<float>(m->deformers.count);
    m->def_dirty = ar.take<u8>(m->deformers.count);

    u64 floats = 0;
    m->mesh_pos_first = ar.take<u32>(m->meshes.count);
    for (u32 i = 0; i < m->meshes.count; i++) {
        if (memory) m->mesh_pos_first[i] = (u32)floats;
        floats += (u64)m->meshes[i].vertex_count * 2;
    }
    m->positions = ar.take<float>(floats);
    m->mesh_own_opacity = ar.take<float>(m->meshes.count);
    m->mesh_opacity = ar.take<float>(m->meshes.count);
    m->mesh_order = ar.take<float>(m->meshes.count);
    m->mesh_dirty = ar.take<u8>(m->meshes.count);
    m->render_order = ar.take<u32>(m->meshes.count);
    m->pose_choice = ar.take<i32>(m->poses.count);
    m->pose_rate = ar.take<float>(m->poses.count);
    m->pose_w_first = ar.take<u32>(m->poses.count);
    u64 pose_options = 0;
    for (u32 i = 0; i < m->poses.count; i++) {
        if (memory) m->pose_w_first[i] = (u32)pose_options;
        pose_options += m->poses[i].group_count;
    }
    m->pose_w = ar.take<float>(pose_options);
    m->group_order = ar.take<float>(m->gords.count);
    m->mesh_block = ar.take<u32>(m->meshes.count);
    if (memory) {
        // 每个网格往上找最近的一个“有绘制顺序”的组
        for (u32 i = 0; i < m->meshes.count; i++) {
            for (i32 g = m->meshes[i].group; g >= 0 && !m->mesh_block[i]; g = m->groups[g].parent)
                for (u32 k = 0; k < m->gords.count; k++)
                    if (m->gords[k].group == (u32)g) { m->mesh_block[i] = k + 1; break; }
        }
    }
    m->mesh_glued = ar.take<u8>(m->meshes.count);
    m->mesh_color = ar.take<float>((u64)m->meshes.count * kColorStride);
    m->mesh_color_first = ar.take<u32>((u64)m->meshes.count + 1);
    if (memory) {
        for (u32 i = 0; i < m->glues.count; i++) m->mesh_glued[m->glues[i].mesh_a] = m->mesh_glued[m->glues[i].mesh_b] = 1;
        u32 k = 0;
        for (u32 i = 0; i < m->meshes.count; i++) {
            m->mesh_color_first[i] = k;
            while (k < m->colors.count && m->colors[k].mesh == i) k++;
        }
        m->mesh_color_first[m->meshes.count] = k;
    }
    m->mesh_add_first = ar.take<u32>((u64)m->meshes.count + 1);
    m->def_add_first = ar.take<u32>((u64)m->deformers.count + 1);
    if (memory) {
        // adds 已按 (kind, target) 排序：先是所有网格的，再是所有变形器的
        u32 k = 0;
        for (u32 i = 0; i < m->meshes.count; i++) {
            m->mesh_add_first[i] = k;
            while (k < m->adds.count && m->adds[k].kind == 0 && m->adds[k].target == i) k++;
        }
        m->mesh_add_first[m->meshes.count] = k;
        for (u32 i = 0; i < m->deformers.count; i++) {
            m->def_add_first[i] = k;
            while (k < m->adds.count && m->adds[k].kind == 1 && m->adds[k].target == i) k++;
        }
        m->def_add_first[m->deformers.count] = k;
    }

    m->auto_state = ar.take<float>((u64)m->autos.count * 2);
    m->io_value = ar.take<float>(m->phys_io.count);
    m->phys_part_first = ar.take<u32>(m->phys.count);
    u64 parts = 0;
    for (u32 i = 0; i < m->phys.count; i++) {
        if (memory) m->phys_part_first[i] = (u32)parts;
        parts += (u64)m->phys[i].link_count * 4;
    }
    m->phys_part = ar.take<float>(parts);
    m->phys_anchor = ar.take<float>((u64)m->phys.count * 2);

    // 起点用 u32 存，超过就不支持
    if (corners > 0xFFFFFFFFull || state > 0xFFFFFFFFull || floats > 0xFFFFFFFFull) return 0;
    return (ar.used + 7) & ~7ull;
}

const char* str_at(const mimus_model* m, u32 off) { return m->strs.ptr + off; }

bool str_eq(const char* a, const char* b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

}  // namespace

extern "C" {

uint32_t mimus_version(void) {
    return MIMUS_VERSION_MAJOR << 16 | MIMUS_VERSION_MINOR << 8 | MIMUS_VERSION_PATCH;
}

int32_t mimus_validate(const void* data, uint32_t size) {
    mimus_model tmp;
    return parse(data, size, &tmp);
}

uint32_t mimus_model_memory_size(const void* data, uint32_t size) {
    mimus_model tmp;
    if (parse(data, size, &tmp) != MIMUS_OK) return 0;
    u64 n = layout(&tmp, nullptr);
    return n > 0xFFFFFFFFull ? 0 : (u32)n;
}

mimus_model* mimus_model_init(const void* data, uint32_t size, void* memory, uint32_t memory_size) {
    mimus_model tmp;
    if (!memory || ((uintptr_t)memory & 7)) return nullptr;
    if (parse(data, size, &tmp) != MIMUS_OK) return nullptr;
    u64 need = layout(&tmp, nullptr);
    if (need == 0 || need > memory_size) return nullptr;

    u8* bytes = (u8*)memory;
    for (u64 i = 0; i < need; i++) bytes[i] = 0;
    layout(&tmp, memory);
    tmp.first_update = 1;
    mimus_model* m = (mimus_model*)memory;
    *m = tmp;

    for (u32 i = 0; i < m->params.count; i++) m->param_values[i] = m->params[i].def;
    for (u32 i = 0; i < m->groups.count; i++) m->group_opacity[i] = m->groups[i].opacity;
    for (u32 i = 0; i < m->meshes.count; i++) m->render_order[i] = i;
    mimus::behave_init(m);
    mimus::motion_init(m);
    mimus::update(m);
    return m;
}

float mimus_canvas_width(const mimus_model* m) { return m->info->width; }
float mimus_canvas_height(const mimus_model* m) { return m->info->height; }
uint32_t mimus_texture_count(const mimus_model* m) { return m->info->texture_count; }

uint32_t mimus_param_count(const mimus_model* m) { return m->params.count; }
const char* mimus_param_name(const mimus_model* m, uint32_t i) {
    return i < m->params.count ? str_at(m, m->params[i].name) : nullptr;
}
float mimus_param_min(const mimus_model* m, uint32_t i) { return i < m->params.count ? m->params[i].min : 0; }
float mimus_param_max(const mimus_model* m, uint32_t i) { return i < m->params.count ? m->params[i].max : 0; }
float mimus_param_default(const mimus_model* m, uint32_t i) { return i < m->params.count ? m->params[i].def : 0; }
int32_t mimus_param_find(const mimus_model* m, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < m->params.count; i++)
        if (str_eq(str_at(m, m->params[i].name), name)) return (i32)i;
    return -1;
}
float* mimus_param_values(mimus_model* m) { return m->param_values; }

uint32_t mimus_group_count(const mimus_model* m) { return m->groups.count; }
const char* mimus_group_name(const mimus_model* m, uint32_t i) {
    return i < m->groups.count ? str_at(m, m->groups[i].name) : nullptr;
}
int32_t mimus_group_find(const mimus_model* m, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < m->groups.count; i++)
        if (str_eq(str_at(m, m->groups[i].name), name)) return (i32)i;
    return -1;
}
float* mimus_group_opacities(mimus_model* m) { return m->group_opacity; }

void mimus_update(mimus_model* m) { mimus::update(m); }

void mimus_advance(mimus_model* m, float dt) { mimus::advance(m, dt); }
void mimus_set_auto(mimus_model* m, uint32_t flags) { m->auto_flags = flags; }
void mimus_set_look(mimus_model* m, float x, float y) {
    m->look_x = !(x >= -1) ? -1 : (x > 1 ? 1 : x);
    m->look_y = !(y >= -1) ? -1 : (y > 1 ? 1 : y);
}
void mimus_set_talking(mimus_model* m, uint32_t on) { m->talking = on ? 1 : 0; }
void mimus_set_mouth(mimus_model* m, float level) { m->mouth_level = !(level >= 0) ? -1 : (level > 1 ? 1 : level); }
void mimus_set_wind(mimus_model* m, float x) { m->wind = !(x > -1e3f && x < 1e3f) ? 0 : x; }
void mimus_seed(mimus_model* m, uint32_t seed) { m->rng = seed ? seed : 1; }
const float* mimus_param_final(const mimus_model* m) { return m->param_final; }

uint32_t mimus_mesh_count(const mimus_model* m) { return m->meshes.count; }

#define MESH_GET(expr, fallback) return i < m->meshes.count ? (expr) : (fallback)
const char* mimus_mesh_name(const mimus_model* m, uint32_t i) { MESH_GET(str_at(m, m->meshes[i].name), nullptr); }
uint32_t mimus_mesh_vertex_count(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].vertex_count, 0); }
const float* mimus_mesh_uvs(const mimus_model* m, uint32_t i) { MESH_GET(m->f32.ptr + m->meshes[i].uv_first, nullptr); }
uint32_t mimus_mesh_index_count(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].index_count, 0); }
const uint16_t* mimus_mesh_indices(const mimus_model* m, uint32_t i) { MESH_GET(m->u16s.ptr + m->meshes[i].index_first, nullptr); }
uint32_t mimus_mesh_texture(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].texture, 0); }
uint32_t mimus_mesh_blend(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].blend, 0); }
uint32_t mimus_mesh_flags(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].flags, 0); }
uint32_t mimus_mesh_mask_count(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].mask_count, 0); }
const uint32_t* mimus_mesh_masks(const mimus_model* m, uint32_t i) { MESH_GET(m->u32s.ptr + m->meshes[i].mask_first, nullptr); }
uint32_t mimus_mesh_multiply_color(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].multiply, 0xFFFFFFFFu); }
uint32_t mimus_mesh_screen_color(const mimus_model* m, uint32_t i) { MESH_GET(m->meshes[i].screen, 0); }
const float* mimus_mesh_positions(const mimus_model* m, uint32_t i) { MESH_GET(m->positions + m->mesh_pos_first[i], nullptr); }
float mimus_mesh_opacity(const mimus_model* m, uint32_t i) { MESH_GET(m->mesh_opacity[i], 0); }
const float* mimus_mesh_color(const mimus_model* m, uint32_t i) { MESH_GET(m->mesh_color + (u64)i * kColorStride, nullptr); }
uint32_t mimus_mesh_changed(const mimus_model* m, uint32_t i) { MESH_GET(m->mesh_dirty[i], 0); }
#undef MESH_GET

const uint32_t* mimus_render_order(const mimus_model* m) { return m->render_order; }

uint32_t mimus_motion_count(const mimus_model* m) { return m->motions.count; }
const char* mimus_motion_name(const mimus_model* m, uint32_t i) {
    return i < m->motions.count ? str_at(m, m->motions[i].name) : nullptr;
}
float mimus_motion_duration(const mimus_model* m, uint32_t i) { return i < m->motions.count ? m->motions[i].duration : 0; }
uint32_t mimus_motion_loops(const mimus_model* m, uint32_t i) {
    return i < m->motions.count ? (m->motions[i].flags & kMotionLoop) : 0;
}
int32_t mimus_motion_find(const mimus_model* m, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < m->motions.count; i++)
        if (str_eq(str_at(m, m->motions[i].name), name)) return (i32)i;
    return -1;
}
uint32_t mimus_event_count(const mimus_model* m) { return m->fired_count; }
const char* mimus_event_name(const mimus_model* m, uint32_t i) {
    return i < m->fired_count ? str_at(m, m->fired[i].name) : nullptr;
}
uint32_t mimus_event_motion(const mimus_model* m, uint32_t i) { return i < m->fired_count ? m->fired[i].motion : 0; }
uint32_t mimus_event_layer(const mimus_model* m, uint32_t i) { return i < m->fired_count ? m->fired[i].layer : 0; }

uint32_t mimus_expression_count(const mimus_model* m) { return m->exprs.count; }
const char* mimus_expression_name(const mimus_model* m, uint32_t i) {
    return i < m->exprs.count ? str_at(m, m->exprs[i].name) : nullptr;
}
int32_t mimus_expression_find(const mimus_model* m, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < m->exprs.count; i++)
        if (str_eq(str_at(m, m->exprs[i].name), name)) return (i32)i;
    return -1;
}
float mimus_model_opacity(const mimus_model* m) { return m->model_opacity; }

uint32_t mimus_pose_count(const mimus_model* m) { return m->poses.count; }
const char* mimus_pose_name(const mimus_model* m, uint32_t i) { return i < m->poses.count ? str_at(m, m->poses[i].name) : nullptr; }
int32_t mimus_pose_find(const mimus_model* m, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < m->poses.count; i++)
        if (str_eq(str_at(m, m->poses[i].name), name)) return (i32)i;
    return -1;
}
uint32_t mimus_pose_option_count(const mimus_model* m, uint32_t i) { return i < m->poses.count ? m->poses[i].group_count : 0; }
const char* mimus_pose_option_name(const mimus_model* m, uint32_t i, uint32_t k) {
    if (i >= m->poses.count || k >= m->poses[i].group_count) return nullptr;
    return str_at(m, m->groups[m->u32s[m->poses[i].group_first + k]].name);
}
int32_t mimus_pose_current(const mimus_model* m, uint32_t i) { return i < m->poses.count ? m->pose_choice[i] : -1; }
void mimus_pose_set(mimus_model* m, uint32_t i, int32_t choice, float fade) {
    if (i >= m->poses.count) return;
    const PoseRec& p = m->poses[i];
    m->pose_choice[i] = (choice >= 0 && (u32)choice < p.group_count) ? choice : -1;
    if (!(fade >= 0 && fade <= 1e4f)) fade = p.fade;
    m->pose_rate[i] = fade > 1e-4f ? 1 / fade : 1e4f;
}

int32_t mimus_mesh_material(const mimus_model* m, uint32_t i) { return i < m->meshes.count ? (i32)m->meshes[i].material - 1 : -1; }
uint32_t mimus_material_count(const mimus_model* m) { return m->materials.count; }
const char* mimus_material_name(const mimus_model* m, uint32_t i) { return i < m->materials.count ? str_at(m, m->materials[i].name) : nullptr; }
const char* mimus_material_shader(const mimus_model* m, uint32_t i) { return i < m->materials.count ? str_at(m, m->materials[i].shader) : nullptr; }
uint32_t mimus_material_param_count(const mimus_model* m, uint32_t i) { return i < m->materials.count ? m->materials[i].param_count : 0; }
const float* mimus_material_params(const mimus_model* m, uint32_t i) {
    return i < m->materials.count ? m->f32.ptr + m->materials[i].param_first : nullptr;
}

void mimus_set_vowel(mimus_model* m, uint32_t vowel, float level) {
    m->vowel_host = vowel <= kVowels ? vowel : 0;
    m->vowel_level = !(level >= 0) ? 0 : (level > 1 ? 1 : level);
}

uint32_t mimus_hit_count(const mimus_model* m) { return m->hits.count; }
const char* mimus_hit_name(const mimus_model* m, uint32_t i) { return i < m->hits.count ? str_at(m, m->hits[i].name) : nullptr; }
uint32_t mimus_hit_mesh(const mimus_model* m, uint32_t i) { return i < m->hits.count ? m->hits[i].mesh : 0; }
int32_t mimus_hit_test(const mimus_model* m, float x, float y) {
    if (!(x > -1e9f && x < 1e9f) || !(y > -1e9f && y < 1e9f)) return -1;
    // 从最上面的网格往下找：第一个盖住这个点的点击区域
    for (u32 k = m->meshes.count; k-- > 0;) {
        u32 mi = m->render_order[k];
        if (!(m->mesh_opacity[mi] > 0)) continue;
        i32 hit = -1;
        for (u32 h = 0; h < m->hits.count && hit < 0; h++)
            if (m->hits[h].mesh == mi) hit = (i32)h;
        if (hit < 0) continue;
        const MeshRec& s = m->meshes[mi];
        const float* p = m->positions + m->mesh_pos_first[mi];
        const u16* idx = m->u16s.ptr + s.index_first;
        for (u32 t = 0; t + 2 < s.index_count; t += 3) {
            const float* a = p + idx[t] * 2; const float* b = p + idx[t + 1] * 2; const float* c = p + idx[t + 2] * 2;
            float d1 = (x - b[0]) * (a[1] - b[1]) - (a[0] - b[0]) * (y - b[1]);
            float d2 = (x - c[0]) * (b[1] - c[1]) - (b[0] - c[0]) * (y - c[1]);
            float d3 = (x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1]);
            bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
            if (!(neg && pos)) return hit;
        }
    }
    return -1;
}

uint32_t mimus_user_count(const mimus_model* m) { return m->users.count; }
uint32_t mimus_user_kind(const mimus_model* m, uint32_t i) { return i < m->users.count ? m->users[i].kind : 0; }
uint32_t mimus_user_target(const mimus_model* m, uint32_t i) { return i < m->users.count ? m->users[i].target : 0; }
const char* mimus_user_key(const mimus_model* m, uint32_t i) { return i < m->users.count ? str_at(m, m->users[i].key) : nullptr; }
const char* mimus_user_value(const mimus_model* m, uint32_t i) { return i < m->users.count ? str_at(m, m->users[i].value) : nullptr; }
const char* mimus_user_data(const mimus_model* m, uint32_t kind, uint32_t target, const char* key) {
    if (!key) return nullptr;
    for (u32 i = 0; i < m->users.count; i++) {
        const UserRec& u = m->users[i];
        if (u.kind == kind && u.target == target && str_eq(str_at(m, u.key), key)) return str_at(m, u.value);
    }
    return nullptr;
}

}  // extern "C"
