// 动作（曲线、循环、淡入淡出、分层混合、优先级和排队、事件）和表情。
//
// 生活里的例子：把每个动作想成一段录音，每一层是一台播放机。
// 同一台播放机换歌时，旧歌的音量慢慢拧小、新歌慢慢拧大（交叉淡化）；
// 几台播放机可以同时放，各有各的总音量（层的权重）。
// “音量”在这里就是权重 w：参数 = 原来的值 + (动作给的值 − 原来的值) × w。
#include "../../include/mimus2d.h"
#include "model.h"

namespace mimus {
namespace {

float clamp01(float u) { return !(u > 0) ? 0 : (u > 1 ? 1 : u); }
float ease(float u) { u = clamp01(u); return u * u * (3 - 2 * u); }
float bez(float a, float b, float c, float d, float s) {
    float r = 1 - s;
    return r * r * r * a + 3 * r * r * s * b + 3 * r * s * s * c + s * s * s * d;
}
bool finite_small(float v) { return v > -1e9f && v < 1e9f; }

void clear(MotionEntry* e) { e->motion = -1; e->time = e->age = 0; e->out_age = -1; e->out_dur = 0; e->priority = 0; e->quiet = 0; }

// 把当前动作挪到“正在淡出”的位置，腾出当前位
void retire(MotionLayer* L) {
    L->slot[2] = L->slot[1];
    L->slot[1] = L->slot[0];
    clear(&L->slot[0]);
}

// 开始播一个动作。旧的动作（刚被顶掉的，或刚进入收尾、排在 slot[1] 的）改成
// “在新动作淡入的这段时间里退出”，两者正好交叉。
void start(mimus_model* m, MotionLayer* L, i32 motion, u32 priority, bool interrupt) {
    MotionEntry* cur = &L->slot[0];
    if (cur->motion >= 0) retire(L);
    MotionEntry* old = &L->slot[1];
    if (old->motion >= 0 && old->out_age < 0) {
        old->out_age = 0;
        old->out_dur = m->motions[(u32)motion].fade_in;
        old->quiet = interrupt ? 1 : 0;
    }
    cur->motion = motion;
    cur->time = 0;
    cur->age = 0;
    cur->out_age = -1;
    cur->out_dur = 0;
    cur->priority = priority;
    cur->quiet = 0;
}

void fire(mimus_model* m, u32 layer, const MotionEntry& e, float from, float to, bool include_from) {
    const MotionRec& r = m->motions[(u32)e.motion];
    for (u32 k = 0; k < r.event_count; k++) {
        const EventRec& ev = m->events[r.event_first + k];
        bool after = include_from ? ev.time >= from : ev.time > from;
        if (!after || ev.time > to) continue;
        if (m->fired_count >= kMaxFired) return;
        FiredEvent& f = m->fired[m->fired_count++];
        f.name = ev.name;
        f.motion = (u32)e.motion;
        f.layer = layer;
    }
}

// 往前走 h 秒。返回 false = 这个动作播完了（或淡出完了），可以清掉。
bool step_entry(mimus_model* m, u32 layer, MotionEntry* e, float h, float speed) {
    const MotionRec& r = m->motions[(u32)e->motion];
    float from = e->time, to = from + h * speed;
    bool leaving = e->out_age >= 0, interrupted = e->quiet != 0;
    e->age += h;
    if (leaving) {
        e->out_age += h;
        if (e->out_age >= e->out_dur) {
            // 退出的时间到了。自然播完的动作要把剩下的事件发完再走
            if (!interrupted && !(r.flags & kMotionLoop)) fire(m, layer, *e, from, r.duration, false);
            return false;
        }
    }
    if (r.flags & kMotionLoop) {
        if (to >= r.duration) {
            if (!interrupted) fire(m, layer, *e, from, r.duration, from == 0 && e->age <= h);
            to -= r.duration * (float)(u32)(to / r.duration);
            if (!interrupted) fire(m, layer, *e, 0, to, true);
        } else if (!interrupted) {
            fire(m, layer, *e, from, to, from == 0 && e->age <= h);
        }
        e->time = to;
        return true;
    }
    if (to > r.duration) to = r.duration;
    if (!interrupted) fire(m, layer, *e, from, to, from == 0 && e->age <= h);
    e->time = to;
    return leaving || to < r.duration;    // 正在退出的由上面的计时决定什么时候走
}

// 同一层里更新的动作有没有控制同一个目标
bool covered(const mimus_model* m, const MotionLayer& L, u32 slot, const CurveRec& c) {
    for (u32 s = 0; s < slot; s++) {
        if (L.slot[s].motion < 0) continue;
        const MotionRec& r = m->motions[(u32)L.slot[s].motion];
        for (u32 k = 0; k < r.curve_count; k++) {
            const CurveRec& o = m->curves[r.curve_first + k];
            if (o.target_kind == c.target_kind && o.target == c.target) return true;
        }
    }
    return false;
}

// 这个动作里的一条曲线现在该用多大的权重
float curve_weight(const mimus_model* m, const MotionLayer& L, u32 slot, const MotionRec& r, const CurveRec& c) {
    const MotionEntry& e = L.slot[slot];
    float fi = c.fade_in < 0 ? r.fade_in : c.fade_in;
    float fo = c.fade_out < 0 ? r.fade_out : c.fade_out;
    float w = fi > 0 ? ease(e.age / fi) : 1;
    // 正在退出、而且接替它的动作也控制这个目标：保持不变，由新动作的淡入盖过去。
    // 要是在这里也淡出，两边加起来中途会朝“没有动作时的值”塌一下。
    if (e.out_age >= 0 && covered(m, L, slot, c)) return w;
    if (!(r.flags & kMotionLoop) && fo > 0) w *= ease((r.duration - e.time) / fo);   // 快播完时自己淡出
    if (e.out_age >= 0) w *= e.out_dur > 0 ? 1 - ease(e.out_age / e.out_dur) : 0;      // 退出时的淡出
    return w;
}

}  // namespace

bool curve_ok(const mimus_model& m, const CurveRec& c) {
    if (c.target_kind == kTargetParam) { if (c.target >= m.params.count) return false; }
    else if (c.target_kind == kTargetGroup) { if (c.target >= m.groups.count) return false; }
    else if (c.target_kind != kTargetModel) return false;
    if (c.key_count < 1 || c.key_count > 1u << 20) return false;
    if ((u64)c.key_first > m.f32.count || (u64)c.key_count * kCurveStride > m.f32.count - c.key_first) return false;
    if (!(c.fade_in <= 1e4f) || !(c.fade_out <= 1e4f)) return false;   // 负数 = 沿用动作的；NaN 过不了这一行
    const float* k = m.f32.ptr + c.key_first;
    for (u32 i = 0; i < c.key_count; i++, k += kCurveStride) {
        if (!finite_small(k[0]) || !finite_small(k[1])) return false;
        if (i > 0 && !(k[0] > k[-(i32)kCurveStride])) return false;   // 时间必须严格递增
        if (k[2] != (float)kSegLinear && k[2] != (float)kSegStep && k[2] != (float)kSegBezier) return false;
        for (u32 j = 3; j < kCurveStride; j++)
            if (!finite_small(k[j])) return false;
    }
    return true;
}

float curve_eval(const float* keys, u32 count, float t) {
    const u32 S = kCurveStride;
    if (!(t > keys[0])) return keys[1];
    const float* last = keys + (count - 1) * S;
    if (t >= last[0]) return last[1];
    u32 lo = 0, hi = count - 1;          // keys[lo].时间 <= t < keys[hi].时间
    while (hi - lo > 1) {
        u32 mid = (lo + hi) / 2;
        if (keys[mid * S] <= t) lo = mid; else hi = mid;
    }
    const float* a = keys + lo * S;
    const float* b = a + S;
    if (a[2] == (float)kSegStep) return a[1];
    float span = b[0] - a[0];
    if (a[2] == (float)kSegLinear) return a[1] + (b[1] - a[1]) * ((t - a[0]) / span);
    // 贝塞尔：先找到曲线上“时间等于 t”的那一点，再取它的值。
    // 控制点的时间夹在这一段以内，时间就一定是单调的，对半查找不会出错。
    float c1 = a[3], c2 = a[5];
    if (!(c1 >= a[0])) c1 = a[0];
    if (c1 > b[0]) c1 = b[0];
    if (!(c2 >= a[0])) c2 = a[0];
    if (c2 > b[0]) c2 = b[0];
    float s0 = 0, s1 = 1;
    for (u32 i = 0; i < 24; i++) {
        float s = (s0 + s1) * 0.5f;
        if (bez(a[0], c1, c2, b[0], s) < t) s0 = s; else s1 = s;
    }
    return bez(a[1], a[4], a[6], b[1], (s0 + s1) * 0.5f);
}

void motion_init(mimus_model* m) {
    for (u32 l = 0; l < kMotionLayers; l++) {
        MotionLayer& L = m->layers[l];
        for (u32 s = 0; s < kLayerSlots; s++) clear(&L.slot[s]);
        L.queued = -1;
        L.queued_priority = 0;
        L.idle = -1;
        L.weight = 1;
        L.speed = 1;
    }
    for (u32 i = 0; i < kExprSlots; i++) m->expr_slots[i].expr = -1;
    for (u32 i = 0; i < m->poses.count; i++) {       // 姿势：一开始直接是默认的那个，不做淡入
        const PoseRec& p = m->poses[i];
        m->pose_choice[i] = p.default_choice;
        m->pose_rate[i] = p.fade > 1e-4f ? 1 / p.fade : 1e4f;
        for (u32 k = 0; k < p.group_count; k++) m->pose_w[m->pose_w_first[i] + k] = (i32)k == p.default_choice ? 1.0f : 0.0f;
    }
    m->fired_count = 0;
    m->model_opacity = 1;
    for (u32 i = 0; i < m->groups.count; i++) m->group_final[i] = m->group_opacity[i];
}

void motion_tick(mimus_model* m, float h) {
    for (u32 l = 0; l < kMotionLayers && m->motions.count; l++) {
        MotionLayer& L = m->layers[l];
        for (u32 s = 1; s < kLayerSlots; s++)
            if (L.slot[s].motion >= 0 && !step_entry(m, l, &L.slot[s], h, L.speed)) clear(&L.slot[s]);
        MotionEntry* cur = &L.slot[0];
        bool free_now = cur->motion < 0;
        if (!free_now) {
            const MotionRec& r = m->motions[(u32)cur->motion];
            if (!step_entry(m, l, cur, h, L.speed)) {
                clear(cur);
                free_now = true;
            } else if (!(r.flags & kMotionLoop) && cur->time >= r.duration - r.fade_out) {
                // 进入收尾的淡出段：让出当前位，下一个动作可以同时淡入
                retire(&L);
                free_now = true;
            }
        }
        if (free_now) {
            if (L.queued >= 0) {
                start(m, &L, L.queued, L.queued_priority, false);
                L.queued = -1;
            } else if (L.idle >= 0) {
                start(m, &L, L.idle, MIMUS_PRIORITY_IDLE, false);
            }
        }
    }
    for (u32 i = 0; i < m->poses.count; i++) {
        float* w = m->pose_w + m->pose_w_first[i];
        float step = m->pose_rate[i] * h;
        for (u32 k = 0; k < m->poses[i].group_count; k++) {
            if ((i32)k == m->pose_choice[i]) { w[k] += step; if (w[k] > 1) w[k] = 1; }
            else { w[k] -= step; if (!(w[k] > 0)) w[k] = 0; }
        }
    }
    for (u32 i = 0; i < kExprSlots; i++) {
        ExprEntry& e = m->expr_slots[i];
        if (e.expr < 0) continue;
        if (e.leaving) {
            e.u -= e.rate * h;
            if (!(e.u > 0)) e.expr = -1;
        } else if (e.u < 1) {
            e.u += e.rate * h;
            if (e.u > 1) e.u = 1;
        }
    }
}

void motion_apply(mimus_model* m, float* f) {
    for (u32 i = 0; i < m->groups.count; i++) m->group_final[i] = m->group_opacity[i];
    float alpha = 1;
    for (u32 l = 0; l < kMotionLayers && m->motions.count; l++) {
        const MotionLayer& L = m->layers[l];
        float lw = clamp01(L.weight);
        if (lw <= 0) continue;
        for (u32 s = kLayerSlots; s-- > 0;) {      // 先叠正在淡出的，当前动作最后叠
            const MotionEntry& e = L.slot[s];
            if (e.motion < 0) continue;
            const MotionRec& r = m->motions[(u32)e.motion];
            for (u32 k = 0; k < r.curve_count; k++) {
                const CurveRec& c = m->curves[r.curve_first + k];
                float w = lw * curve_weight(m, L, s, r, c);
                if (!(w > 0)) continue;
                float v = curve_eval(m->f32.ptr + c.key_first, c.key_count, e.time);
                if (c.target_kind == kTargetParam) f[c.target] += (v - f[c.target]) * w;
                else if (c.target_kind == kTargetGroup) m->group_final[c.target] += (v - m->group_final[c.target]) * w;
                else alpha += (v - alpha) * w;
            }
        }
    }
    m->model_opacity = clamp01(alpha);
    // 姿势切换：每个选项的组再乘上它自己的淡入淡出进度
    for (u32 i = 0; i < m->poses.count; i++) {
        const PoseRec& p = m->poses[i];
        for (u32 k = 0; k < p.group_count; k++)
            m->group_final[m->u32s[p.group_first + k]] *= ease(m->pose_w[m->pose_w_first[i] + k]);
    }
    for (u32 i = 0; i < kExprSlots; i++) {
        const ExprEntry& e = m->expr_slots[i];
        if (e.expr < 0) continue;
        float w = ease(e.u);
        const ExprRec& x = m->exprs[(u32)e.expr];
        for (u32 k = 0; k < x.item_count; k++) {
            const ExprItemRec& it = m->expr_items[x.item_first + k];
            float& p = f[it.param];
            if (it.mode == kExprAdd) p += it.value * w;
            else if (it.mode == kExprMultiply) p *= 1 + (it.value - 1) * w;
            else p += (it.value - p) * w;
        }
    }
}

}  // namespace mimus

using namespace mimus;

extern "C" {

uint32_t mimus_motion_play(mimus_model* m, uint32_t layer, int32_t motion, uint32_t priority) {
    if (layer >= kMotionLayers || motion < 0 || (u32)motion >= m->motions.count) return 0;
    if (priority < MIMUS_PRIORITY_IDLE) priority = MIMUS_PRIORITY_IDLE;
    if (priority > MIMUS_PRIORITY_FORCE) priority = MIMUS_PRIORITY_FORCE;
    MotionLayer& L = m->layers[layer];
    const MotionEntry& cur = L.slot[0];
    // 同级或更低的请求不能打断正在播的动作；“强制”总能打断
    if (cur.motion >= 0 && priority < MIMUS_PRIORITY_FORCE && priority <= cur.priority) return 0;
    start(m, &L, motion, priority, cur.motion >= 0);
    return 1;
}

uint32_t mimus_motion_queue(mimus_model* m, uint32_t layer, int32_t motion, uint32_t priority) {
    if (layer >= kMotionLayers || motion < 0 || (u32)motion >= m->motions.count) return 0;
    if (priority < MIMUS_PRIORITY_IDLE) priority = MIMUS_PRIORITY_IDLE;
    if (priority > MIMUS_PRIORITY_FORCE) priority = MIMUS_PRIORITY_FORCE;
    MotionLayer& L = m->layers[layer];
    const MotionEntry& cur = L.slot[0];
    if (cur.motion < 0 || cur.priority <= MIMUS_PRIORITY_IDLE) {   // 现在空着或只是在待机：直接播
        start(m, &L, motion, priority, cur.motion >= 0);
        return 1;
    }
    if (L.queued >= 0 && priority < L.queued_priority) return 0;   // 已经有更重要的在等
    L.queued = motion;
    L.queued_priority = priority;
    return 1;
}

void mimus_motion_set_idle(mimus_model* m, uint32_t layer, int32_t motion) {
    if (layer >= kMotionLayers) return;
    m->layers[layer].idle = (motion >= 0 && (u32)motion < m->motions.count) ? motion : -1;
}

void mimus_motion_stop(mimus_model* m, uint32_t layer, float fade) {
    if (layer >= kMotionLayers) return;
    MotionLayer& L = m->layers[layer];
    L.queued = -1;
    MotionEntry* cur = &L.slot[0];
    if (cur->motion < 0) return;
    if (cur->out_age < 0) {
        cur->out_age = 0;
        cur->out_dur = (fade >= 0 && fade <= 1e4f) ? fade : m->motions[(u32)cur->motion].fade_out;
        cur->quiet = 1;
    }
    retire(&L);
}

void mimus_motion_set_weight(mimus_model* m, uint32_t layer, float weight) {
    if (layer < kMotionLayers) m->layers[layer].weight = clamp01(weight);
}
void mimus_motion_set_speed(mimus_model* m, uint32_t layer, float speed) {
    if (layer < kMotionLayers) m->layers[layer].speed = !(speed >= 0) ? 0 : (speed > 100 ? 100 : speed);
}
int32_t mimus_motion_current(const mimus_model* m, uint32_t layer) {
    return layer < kMotionLayers ? m->layers[layer].slot[0].motion : -1;
}
float mimus_motion_time(const mimus_model* m, uint32_t layer) {
    return layer < kMotionLayers && m->layers[layer].slot[0].motion >= 0 ? m->layers[layer].slot[0].time : 0;
}

void mimus_expression_set(mimus_model* m, int32_t expr, float fade) {
    bool valid = expr >= 0 && (u32)expr < m->exprs.count;
    if (!(fade >= 0 && fade <= 1e4f)) fade = valid ? m->exprs[(u32)expr].fade : 0.25f;
    float rate = fade > 1e-4f ? 1 / fade : 1e4f;
    i32 spot = -1;
    for (u32 i = 0; i < kExprSlots; i++) {
        ExprEntry& e = m->expr_slots[i];
        if (e.expr < 0) { if (spot < 0) spot = (i32)i; continue; }
        if (valid && e.expr == expr) { e.leaving = 0; e.rate = rate; valid = false; continue; }   // 已经在了：让它回到满
        e.leaving = 1;
        e.rate = rate;
    }
    if (!valid) return;
    if (spot < 0) {     // 位置满了：换掉最淡的那个
        spot = 0;
        for (u32 i = 1; i < kExprSlots; i++)
            if (m->expr_slots[i].u < m->expr_slots[spot].u) spot = (i32)i;
    }
    ExprEntry& e = m->expr_slots[spot];
    e.expr = expr;
    e.u = 0;
    e.rate = rate;
    e.leaving = 0;
}

int32_t mimus_expression_current(const mimus_model* m) {
    for (u32 i = 0; i < kExprSlots; i++)
        if (m->expr_slots[i].expr >= 0 && !m->expr_slots[i].leaving) return m->expr_slots[i].expr;
    return -1;
}

}  // extern "C"
