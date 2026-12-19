// 每帧的计算：绑定 → 变形器 → 网格 → 透明度 → 绘制顺序。
#include "mmath.h"
#include "model.h"

namespace mimus {
namespace {

// 参数值落在哪一段、走了几成，展开成“要混合的关键形状 + 权重”。
void eval_binding(mimus_model* m, u32 bi) {
    const BindRec& b = m->binds[bi];
    u32 seg[kMaxAxes];
    float frac[kMaxAxes];
    u32 stride[kMaxAxes];
    u32 s = 1;
    for (u32 a = 0; a < b.axis_count; a++) {
        const AxisRec& ax = m->axes[b.axis_first + a];
        const ParamRec& p = m->params[ax.param];
        const float* keys = m->f32.ptr + ax.key_first;
        float v = m->param_final[ax.param];
        if (!(v >= p.min)) v = p.min;   // NaN 也落到这里
        if (v > p.max) v = p.max;
        u32 i = 0;
        float t = 0;
        if (ax.key_count > 1) {
            u32 last = ax.key_count - 1;
            if (v <= keys[0]) {
                i = 0; t = 0;
            } else if (v >= keys[last]) {
                i = last - 1; t = 1;
            } else {
                while (i + 1 < last && v >= keys[i + 1]) i++;
                t = (v - keys[i]) / (keys[i + 1] - keys[i]);
            }
        }
        seg[a] = i;
        frac[a] = t;
        stride[a] = s;
        s *= ax.key_count;
    }

    u32 first = m->bind_corner_first[bi];
    u32 n = 0;
    u32 corners = 1u << b.axis_count;
    for (u32 c = 0; c < corners; c++) {
        float w = 1;
        u32 kf = 0;
        for (u32 a = 0; a < b.axis_count; a++) {
            u32 bit = (c >> a) & 1;
            w *= bit ? frac[a] : 1 - frac[a];
            kf += (seg[a] + bit) * stride[a];
        }
        if (w == 0) continue;   // 权重为 0 的角不参与（也保证 kf 不越界）
        m->corner_keyform[first + n] = kf;
        m->corner_weight[first + n] = w;
        n++;
    }
    m->bind_corner_count[bi] = (u8)n;
}

// out[j] = Σ 权重 × 关键形状[j]
void blend(const mimus_model* m, u32 bi, const float* keyforms, u32 stride, u32 offset,
           u32 count, float* out) {
    u32 first = m->bind_corner_first[bi];
    u32 n = m->bind_corner_count[bi];
    const float* src = keyforms + (u64)m->corner_keyform[first] * stride + offset;
    float w = m->corner_weight[first];
    if (n == 1) {
        for (u32 j = 0; j < count; j++) out[j] = src[j];
        return;
    }
    for (u32 j = 0; j < count; j++) out[j] = w * src[j];
    for (u32 c = 1; c < n; c++) {
        src = keyforms + (u64)m->corner_keyform[first + c] * stride + offset;
        w = m->corner_weight[first + c];
        for (u32 j = 0; j < count; j++) out[j] += w * src[j];
    }
}

// out[j] += Σ 权重 × 偏移[j]
void blend_add(const mimus_model* m, u32 bi, const float* keyforms, u32 stride, u32 count, float* out) {
    u32 first = m->bind_corner_first[bi];
    u32 n = m->bind_corner_count[bi];
    for (u32 c = 0; c < n; c++) {
        const float* src = keyforms + (u64)m->corner_keyform[first + c] * stride;
        float w = m->corner_weight[first + c];
        for (u32 j = 0; j < count; j++) out[j] += w * src[j];
    }
}

// 把父空间里的点变换到画布坐标
void transform_points(const mimus_model* m, i32 parent, float* pts, u32 count) {
    if (parent < 0) return;
    const DeformerRec& d = m->deformers[parent];
    const float* st = m->def_state + m->def_state_first[parent];
    if (d.type == kPivot) {
        float a = st[0], b = st[1], c = st[2], e = st[3], tx = st[4], ty = st[5];
        for (u32 i = 0; i < count; i++) {
            float x = pts[i * 2], y = pts[i * 2 + 1];
            pts[i * 2] = a * x + b * y + tx;
            pts[i * 2 + 1] = c * x + e * y + ty;
        }
        return;
    }
    // 格子：找到所在的小格，按四个角做双线性混合；出界时用边缘小格外推
    u32 cols = d.cols, rows = d.rows, w = cols + 1;
    for (u32 i = 0; i < count; i++) {
        float fu = pts[i * 2] * (float)cols, fv = pts[i * 2 + 1] * (float)rows;
        u32 cu = !(fu >= 0) ? 0 : (fu >= (float)cols ? cols - 1 : (u32)fu);
        u32 cv = !(fv >= 0) ? 0 : (fv >= (float)rows ? rows - 1 : (u32)fv);
        float tu = fu - (float)cu, tv = fv - (float)cv;
        const float* p00 = st + (cv * w + cu) * 2;
        const float* p10 = p00 + 2;
        const float* p01 = p00 + w * 2;
        const float* p11 = p01 + 2;
        float w00 = (1 - tu) * (1 - tv), w10 = tu * (1 - tv), w01 = (1 - tu) * tv, w11 = tu * tv;
        pts[i * 2] = w00 * p00[0] + w10 * p10[0] + w01 * p01[0] + w11 * p11[0];
        pts[i * 2 + 1] = w00 * p00[1] + w10 * p10[1] + w01 * p01[1] + w11 * p11[1];
    }
}

void eval_deformer(mimus_model* m, u32 di) {
    const DeformerRec& d = m->deformers[di];
    const float* kf = m->f32.ptr + d.keyform_first;
    float* st = m->def_state + m->def_state_first[di];
    float own_opacity;

    if (d.type == kLattice) {
        u32 n = (d.cols + 1) * (d.rows + 1);
        u32 stride = kLatticeHeader + n * 2;
        blend(m, d.binding, kf, stride, 0, 1, &own_opacity);
        blend(m, d.binding, kf, stride, kLatticeHeader, n * 2, st);
        for (u32 k = m->def_add_first[di]; k < m->def_add_first[di + 1]; k++)
            blend_add(m, m->adds[k].binding, m->f32.ptr + m->adds[k].keyform_first, n * 2, n * 2, st);
        transform_points(m, d.parent, st, n);
    } else {
        float v[kPivotStride];   // 透明度, 原点x, 原点y, 角度, 缩放
        blend(m, d.binding, kf, kPivotStride, 0, kPivotStride, v);
        own_opacity = v[0];
        for (u32 k = m->def_add_first[di]; k < m->def_add_first[di + 1]; k++)
            blend_add(m, m->adds[k].binding, m->f32.ptr + m->adds[k].keyform_first, kPivotAdd, kPivotAdd, v + 1);
        float s, c;
        sincos_deg(v[3], &s, &c);
        // 自己的变换：先缩放旋转，再移到原点
        float la = c * v[4], lb = -s * v[4], lc = s * v[4], le = c * v[4];
        float ox = v[1], oy = v[2];
        if (d.parent < 0) {
            st[0] = la; st[1] = lb; st[2] = lc; st[3] = le; st[4] = ox; st[5] = oy;
        } else if (m->deformers[d.parent].type == kPivot) {
            // 父也是轴心：两个仿射变换相乘
            const float* p = m->def_state + m->def_state_first[d.parent];
            st[0] = p[0] * la + p[1] * lc;
            st[1] = p[0] * lb + p[1] * le;
            st[2] = p[2] * la + p[3] * lc;
            st[3] = p[2] * lb + p[3] * le;
            st[4] = p[0] * ox + p[1] * oy + p[4];
            st[5] = p[2] * ox + p[3] * oy + p[5];
        } else {
            // 父是格子：原点跟着格子走；朝向取格子在原点处“向右”的方向
            const DeformerRec& pd = m->deformers[d.parent];
            float eps = 0.01f / (float)pd.cols;
            float q[4] = {ox, oy, ox + eps, oy};
            transform_points(m, d.parent, q, 2);
            float dx = q[2] - q[0], dy = q[3] - q[1];
            float len = msqrt(dx * dx + dy * dy);
            float rc = 1, rs = 0;
            if (len > 1e-12f) { rc = dx / len; rs = dy / len; }
            st[0] = rc * la - rs * lc;
            st[1] = rc * lb - rs * le;
            st[2] = rs * la + rc * lc;
            st[3] = rs * lb + rc * le;
            st[4] = q[0];
            st[5] = q[1];
        }
    }
    m->def_opacity[di] = d.parent < 0 ? own_opacity : own_opacity * m->def_opacity[d.parent];
}

void eval_mesh(mimus_model* m, u32 mi) {
    const MeshRec& s = m->meshes[mi];
    const float* kf = m->f32.ptr + s.keyform_first;
    u32 stride = kMeshHeader + s.vertex_count * 2;
    float head[kMeshHeader];
    blend(m, s.binding, kf, stride, 0, kMeshHeader, head);
    m->mesh_own_opacity[mi] = head[0];
    m->mesh_order[mi] = head[1];
    float* pos = m->positions + m->mesh_pos_first[mi];
    blend(m, s.binding, kf, stride, kMeshHeader, s.vertex_count * 2, pos);
    for (u32 k = m->mesh_add_first[mi]; k < m->mesh_add_first[mi + 1]; k++)
        blend_add(m, m->adds[k].binding, m->f32.ptr + m->adds[k].keyform_first,
                  s.vertex_count * 2, s.vertex_count * 2, pos);
    transform_points(m, s.parent, pos, s.vertex_count);
}

// 按绘制顺序值从小到大排；相同时保持网格原来的先后。网格数量不大，插入排序足够，
// 而且上一帧的结果通常已经基本有序。
void sort_render_order(mimus_model* m) {
    u32 n = m->meshes.count;
    u32* o = m->render_order;
    const float* key = m->mesh_order;
    for (u32 i = 1; i < n; i++) {
        u32 v = o[i];
        u32 j = i;
        while (j > 0 && (key[o[j - 1]] > key[v] || (key[o[j - 1]] == key[v] && o[j - 1] > v))) {
            o[j] = o[j - 1];
            j--;
        }
        o[j] = v;
    }
}

}  // namespace

void update(mimus_model* m) {
    bool all = m->first_update != 0;

    // 0. 宿主的参数值 + 自动行为 + 物理 → 这一帧真正使用的参数值
    compose(m, true);

    // 1. 哪些参数变了 → 哪些绑定要重算
    for (u32 i = 0; i < m->binds.count; i++) {
        const BindRec& b = m->binds[i];
        bool dirty = all;
        for (u32 a = 0; a < b.axis_count && !dirty; a++) {
            u32 p = m->axes[b.axis_first + a].param;
            // 用 != 比较：NaN 每帧都算“变了”，不会卡住
            dirty = m->param_final[p] != m->param_prev[p];
        }
        m->bind_dirty[i] = dirty;
        if (dirty) eval_binding(m, i);
    }
    for (u32 i = 0; i < m->params.count; i++) m->param_prev[i] = m->param_final[i];

    // 2. 变形器（父在前）
    for (u32 i = 0; i < m->deformers.count; i++) {
        const DeformerRec& d = m->deformers[i];
        bool dirty = m->bind_dirty[d.binding] || (d.parent >= 0 && m->def_dirty[d.parent]);
        for (u32 k = m->def_add_first[i]; k < m->def_add_first[i + 1] && !dirty; k++)
            dirty = m->bind_dirty[m->adds[k].binding];
        m->def_dirty[i] = dirty;
        if (dirty) eval_deformer(m, i);
    }

    // 3. 组的透明度（父在前）
    for (u32 i = 0; i < m->groups.count; i++) {
        float o = m->group_final[i];
        if (!(o >= 0)) o = 0;
        if (o > 1) o = 1;
        i32 p = m->groups[i].parent;
        m->group_effective[i] = p < 0 ? o : o * m->group_effective[p];
    }

    // 4. 网格
    bool order_changed = all;
    for (u32 i = 0; i < m->meshes.count; i++) {
        const MeshRec& s = m->meshes[i];
        bool dirty = m->bind_dirty[s.binding] || (s.parent >= 0 && m->def_dirty[s.parent]);
        for (u32 k = m->mesh_add_first[i]; k < m->mesh_add_first[i + 1] && !dirty; k++)
            dirty = m->bind_dirty[m->adds[k].binding];
        m->mesh_dirty[i] = dirty;
    }
    // 粘合会改动两边的顶点，所以只要一边要重算，另一边也得从头重算（否则会在已经粘过的结果上再粘一次）。
    // 粘合可以连成串（A 粘 B、B 粘 C），所以反复传到不再变化为止。
    for (bool again = m->glues.count != 0; again;) {
        again = false;
        for (u32 g = 0; g < m->glues.count; g++) {
            u8& a = m->mesh_dirty[m->glues[g].mesh_a];
            u8& b = m->mesh_dirty[m->glues[g].mesh_b];
            if (a != b) { a = b = 1; again = true; }
        }
    }
    for (u32 i = 0; i < m->meshes.count; i++) {
        const MeshRec& s = m->meshes[i];
        bool dirty = m->mesh_dirty[i] != 0;
        if (dirty) {
            float before = m->mesh_order[i];
            eval_mesh(m, i);
            if (m->mesh_order[i] != before) order_changed = true;
        }
        float o = m->mesh_own_opacity[i];
        // 变形器的组也算进去：沿变形器链往上乘
        for (i32 d = s.parent; d >= 0; d = m->deformers[d].parent) {
            i32 g = m->deformers[d].group;
            if (g >= 0) o *= m->group_effective[g];
        }
        if (s.parent >= 0) o *= m->def_opacity[s.parent];
        if (s.group >= 0) o *= m->group_effective[s.group];
        if (!(o >= 0)) o = 0;
        if (o > 1) o = 1;
        m->mesh_opacity[i] = o;
    }

    // 4b. 粘合：成对的顶点拉到一起
    for (u32 g = 0; g < m->glues.count; g++) {
        const GlueRec& r = m->glues[g];
        if (!m->mesh_dirty[r.mesh_a] || !(r.strength > 0)) continue;
        float* pa = m->positions + m->mesh_pos_first[r.mesh_a];
        float* pb = m->positions + m->mesh_pos_first[r.mesh_b];
        const u16* pair = m->u16s.ptr + r.pair_first;
        const float* d = m->f32.ptr + r.data_first;
        for (u32 k = 0; k < r.pair_count; k++, pair += 2, d += kGlueData) {
            float* a = pa + pair[0] * 2;
            float* b = pb + pair[1] * 2;
            // b 减去间距之后应该和 a 落在同一点；两边各往这个共同点走
            float mx = a[0] + (b[0] - d[1] - a[0]) * d[0];
            float my = a[1] + (b[1] - d[2] - a[1]) * d[0];
            a[0] += (mx - a[0]) * r.strength;
            a[1] += (my - a[1]) * r.strength;
            b[0] += (mx + d[1] - b[0]) * r.strength;
            b[1] += (my + d[2] - b[1]) * r.strength;
        }
    }

    // 4c. 颜色
    for (u32 i = 0; i < m->meshes.count; i++) {
        u32 c0 = m->mesh_color_first[i], c1 = m->mesh_color_first[i + 1];
        bool dirty = all;
        for (u32 k = c0; k < c1 && !dirty; k++) dirty = m->bind_dirty[m->colors[k].binding];
        if (!dirty) continue;
        const MeshRec& s = m->meshes[i];
        float* col = m->mesh_color + (u64)i * kColorStride;
        for (u32 j = 0; j < 3; j++) {
            col[j] = (float)((s.multiply >> (j * 8)) & 255) * (1.0f / 255);
            col[3 + j] = (float)((s.screen >> (j * 8)) & 255) * (1.0f / 255);
        }
        for (u32 k = c0; k < c1; k++) {
            float v[kColorStride];
            blend(m, m->colors[k].binding, m->f32.ptr + m->colors[k].keyform_first, kColorStride, 0, kColorStride, v);
            for (u32 j = 0; j < kColorStride; j++) {
                float x = !(v[j] > 0) ? 0 : (v[j] > 1 ? 1 : v[j]);
                if (j < 3) col[j] *= x;                              // 乘色：相乘
                else col[j] = 1 - (1 - col[j]) * (1 - x);            // 屏幕色：滤色
            }
        }
    }

    // 5. 绘制顺序
    if (order_changed) sort_render_order(m);
    m->first_update = 0;
}

}  // namespace mimus
