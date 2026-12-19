// 自动行为（眨眼、呼吸、跟随、口型）和物理（摆锤链）。
// 它们不直接改宿主写的参数值，而是各自保存一份“要叠加的量”，由 compose 合成到 param_final。
#include "../../include/mimus2d.h"
#include "mmath.h"
#include "model.h"

namespace mimus {
namespace {

constexpr float kStep = 1.0f / 120.0f;
constexpr u32 kMaxSteps = 24;   // 一次最多补 0.2 秒，卡顿之后不会一口气算很久

float rnd(mimus_model* m) {   // 0..1
    u32 x = m->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    m->rng = x ? x : 1;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}
float rnd_range(mimus_model* m, float a, float b) { return a + (b - a) * rnd(m); }
float ease(float u) { u = u < 0 ? 0 : (u > 1 ? 1 : u); return u * u * (3 - 2 * u); }

// 弹簧：让 x 追着 target 走。omega 越大越快；zeta 小于 1 会冲过头再回来。
void spring(float* st, float target, float omega, float zeta) {
    float a = omega * omega * (target - st[0]) - 2 * zeta * omega * st[1];
    st[1] += a * kStep;
    st[0] += st[1] * kStep;
}

const AutoRec* first_auto(const mimus_model* m, u32 type) {
    for (u32 i = 0; i < m->autos.count; i++)
        if (m->autos[i].type == type) return &m->autos[i];
    return nullptr;
}

// 参数相对默认值走了多远：到头是 ±1
float normalized(const mimus_model* m, u32 p, float v) {
    const ParamRec& r = m->params[p];
    if (!(v >= r.min)) v = r.min;
    if (v > r.max) v = r.max;
    float half = (r.max - r.min) * 0.5f;
    return half > 0 ? (v - r.def) / half : 0;
}

void tick_blink(mimus_model* m) {
    const AutoRec* a = first_auto(m, kAutoBlink);
    if (!a) return;
    float t = m->clock;
    float lo = a->a > 0.2f ? a->a : 2.2f, hi = a->b > lo ? a->b : lo + 3.3f;
    if (m->blink_next <= 0) m->blink_next = t + rnd_range(m, lo * 0.5f, hi * 0.6f);
    if (m->blink_start < 0 && t >= m->blink_next) {
        m->blink_start = t;
        m->blink_again = rnd(m) < a->c ? 1 : 0;
    }
    if (m->blink_start < 0) { m->blink_value = 1; return; }
    const float close = 0.07f, hold = 0.045f, open = 0.14f;   // 闭、停、开
    float u = t - m->blink_start;
    if (u < close) m->blink_value = 1 - ease(u / close);
    else if (u < close + hold) m->blink_value = 0;
    else if (u < close + hold + open) m->blink_value = ease((u - close - hold) / open);
    else {
        m->blink_value = 1;
        m->blink_start = -1;
        m->blink_next = t + (m->blink_again ? rnd_range(m, 0.12f, 0.22f) : rnd_range(m, lo, hi));
    }
}

void tick_breath(mimus_model* m) {
    const AutoRec* a = first_auto(m, kAutoBreath);
    if (!a) return;
    float period = a->b > 0.5f ? a->b : 3.7f;
    m->breath_phase += kStep / period;
    if (m->breath_phase >= 1) m->breath_phase -= 1;
    float u = m->breath_phase;   // 吸气占四成，比呼气快
    m->breath_value = u < 0.42f ? ease(u / 0.42f) : 1 - ease((u - 0.42f) / 0.58f);
}

// 没有语音时的口型：一句话由若干音节组成，音节之间嘴的开合大小不同，句子之间有停顿
void tick_talk(mimus_model* m) {
    float t = m->clock;
    if (m->mouth_level >= 0) { m->mouth_target = m->mouth_level; return; }
    if (!m->talking) { m->mouth_target = 0; m->phrase_until = 0; m->pause_until = 0; m->vowel_auto = 0; return; }
    if (t >= m->pause_until && t >= m->phrase_until) {
        if (m->phrase_until > 0 && m->pause_until < m->phrase_until) {
            m->pause_until = t + rnd_range(m, 0.35f, 1.1f);
            m->mouth_target = 0;
        } else {
            m->phrase_until = t + rnd_range(m, 1.1f, 2.8f);
            m->syllable_until = 0;
        }
    }
    if (t < m->phrase_until && t >= m->pause_until && t >= m->syllable_until) {
        m->mouth_target = rnd(m) < 0.22f ? rnd_range(m, 0, 0.12f) : rnd_range(m, 0.4f, 1.0f);
        m->vowel_auto = 1 + (u32)(rnd(m) * 4.999f);      // 每个音节随机换一个元音
        m->syllable_until = t + rnd_range(m, 0.09f, 0.19f);
    }
}

void tick_springs(mimus_model* m) {
    for (u32 i = 0; i < m->autos.count; i++) {
        const AutoRec& a = m->autos[i];
        float* st = m->auto_state + i * 2;
        if (a.type == kAutoLook) {
            float target = (m->auto_flags & MIMUS_AUTO_LOOK) ? a.a * m->look_x + a.b * m->look_y : 0;
            spring(st, target, a.c > 0.1f ? a.c : 8.0f, a.d > 0.05f ? a.d : 1.0f);
        } else if (a.type == kAutoLip) {
            float target = (m->auto_flags & MIMUS_AUTO_LIP) ? m->mouth_target : 0;
            // 模型有元音口型、而且正在按元音说话时，开合由元音口型负责，这里不再重复张嘴
            if (m->has_vowel && (m->vowel_host || m->vowel_auto)) target = 0;
            spring(st, target, a.b > 0.1f ? a.b : 46.0f, 0.85f);
            if (st[0] < 0) st[0] = 0;
        }
    }
}

// 元音口型：正在发的那个元音的弹簧朝它的强度走，其余的回到 0
void tick_vowels(mimus_model* m) {
    if (!m->has_vowel) return;
    u32 cur = m->vowel_host ? m->vowel_host : m->vowel_auto;
    float level = m->vowel_host ? m->vowel_level : m->mouth_target;
    if (!(m->auto_flags & MIMUS_AUTO_LIP)) cur = 0;
    for (u32 v = 0; v < kVowels; v++)
        spring(m->vowel_state + v * 2, cur == v + 1 ? level : 0, 38.0f, 0.9f);
}

float anchor_of(const mimus_model* m, const PhysRec& r) {
    float x = 0;
    for (u32 k = 0; k < r.in_count; k++) {
        const PhysIoRec& io = m->phys_io[r.in_first + k];
        x += io.weight * normalized(m, io.param, m->param_final[io.param]);
    }
    return x;
}

void rest(mimus_model* m, u32 ri, float anchor) {
    const PhysRec& r = m->phys[ri];
    float* p = m->phys_part + m->phys_part_first[ri];
    for (u32 i = 0; i < r.link_count; i++) {
        p[i * 4] = p[i * 4 + 2] = anchor;
        p[i * 4 + 1] = p[i * 4 + 3] = r.link_length * (float)(i + 1);
    }
    m->phys_anchor[ri * 2] = m->phys_anchor[ri * 2 + 1] = anchor;
}

// 一小步：质点按上一步的速度继续走（惯性），加上重力和风，再拉回到“和上一节保持固定距离”
void step_chain(mimus_model* m, u32 ri, float anchor) {
    const PhysRec& r = m->phys[ri];
    float* p = m->phys_part + m->phys_part_first[ri];
    float dh = r.damping * kStep;
    float keep = 1.0f / (1.0f + dh + 0.5f * dh * dh);      // 每一步保留多少速度
    float ax = m->wind * r.wind * kStep * kStep, ay = r.gravity * kStep * kStep;
    float px = anchor, py = 0;
    for (u32 i = 0; i < r.link_count; i++) {
        float* q = p + i * 4;
        float nx = q[0] + (q[0] - q[2]) * keep + ax;
        float ny = q[1] + (q[1] - q[3]) * keep + ay;
        q[2] = q[0];
        q[3] = q[1];
        float dx = nx - px, dy = ny - py;
        float len = msqrt(dx * dx + dy * dy);
        if (len > 1e-6f) {
            float k = r.link_length / len;
            nx = px + dx * k;
            ny = py + dy * k;
        } else {
            nx = px;
            ny = py + r.link_length;
        }
        q[0] = nx;
        q[1] = ny;
        px = nx;
        py = ny;
    }
}

void read_outputs(mimus_model* m, u32 ri) {
    const PhysRec& r = m->phys[ri];
    const float* p = m->phys_part + m->phys_part_first[ri];
    float anchor = m->phys_anchor[ri * 2 + 1];
    for (u32 k = 0; k < r.out_count; k++) {
        const PhysIoRec& io = m->phys_io[r.out_first + k];
        u32 i = io.link;
        float prev = i == 0 ? anchor : p[(i - 1) * 4];
        float off;
        if ((io.flags & 1) && i > 0) {
            float before = i == 1 ? anchor : p[(i - 2) * 4];
            off = ((p[i * 4] - prev) - (prev - before)) / r.link_length;      // 比上一节多弯了多少
        } else {
            off = (p[i * 4] - anchor) / (r.link_length * (float)(i + 1));    // 相对锚点甩出去多少
        }
        m->io_value[r.out_first + k] = io.weight * off;
    }
}

}  // namespace

void behave_init(mimus_model* m) {
    m->auto_flags = MIMUS_AUTO_ALL;
    m->rng = 0x2F6E2B1u;
    m->blink_value = 1;
    m->blink_start = -1;
    m->mouth_level = -1;
    for (u32 i = 0; i < m->autos.count; i++)
        if (m->autos[i].type == kAutoVowel) m->has_vowel = 1;
}

void compose(mimus_model* m, bool with_physics) {
    float* f = m->param_final;
    for (u32 i = 0; i < m->params.count; i++) f[i] = m->param_values[i];
    motion_apply(m, f);      // 动作 → 表情，然后才是下面的自动行为
    u32 flags = m->auto_flags;
    for (u32 i = 0; i < m->autos.count; i++) {
        const AutoRec& a = m->autos[i];
        if (a.type == kAutoBlink && (flags & MIMUS_AUTO_BLINK)) f[a.param] *= m->blink_value;
    }
    for (u32 i = 0; i < m->autos.count; i++) {
        const AutoRec& a = m->autos[i];
        if (a.type == kAutoBreath && (flags & MIMUS_AUTO_BREATH)) f[a.param] += m->breath_value * a.a;
        else if (a.type == kAutoLook) f[a.param] += m->auto_state[i * 2];
    }
    if (!with_physics) return;
    if (flags & MIMUS_AUTO_PHYSICS) {
        for (u32 ri = 0; ri < m->phys.count; ri++) {
            const PhysRec& r = m->phys[ri];
            for (u32 k = 0; k < r.out_count; k++) f[m->phys_io[r.out_first + k].param] += m->io_value[r.out_first + k];
        }
    }
    for (u32 i = 0; i < m->autos.count; i++) {
        const AutoRec& a = m->autos[i];
        if (a.type == kAutoLip) f[a.param] += a.a * m->auto_state[i * 2];
        else if (a.type == kAutoVowel) f[a.param] += a.b * m->vowel_state[((u32)a.a - 1) * 2];
    }
}

void advance(mimus_model* m, float dt) {
    m->fired_count = 0;      // 事件只保留到下一次 advance
    if (!(dt > 0)) return;
    if (dt > 0.2f) dt = 0.2f;
    m->step_acc += dt;
    u32 steps = (u32)(m->step_acc / kStep);
    if (steps > kMaxSteps) steps = kMaxSteps;
    if (steps == 0) return;
    m->step_acc -= (float)steps * kStep;
    if (m->step_acc > kStep) m->step_acc = 0;

    for (u32 s = 0; s < steps; s++) {
        m->clock += kStep;
        motion_tick(m, kStep);
        tick_blink(m);
        tick_breath(m);
        tick_talk(m);
        tick_springs(m);
        tick_vowels(m);
    }

    // 物理的输入取“眨眼、呼吸、跟随都算完之后”的参数值
    compose(m, false);
    for (u32 ri = 0; ri < m->phys.count; ri++) {
        float target = anchor_of(m, m->phys[ri]);
        if (!m->phys_ready) rest(m, ri, target);          // 第一次：从静止垂下的状态开始，不会乱甩
        float from = m->phys_anchor[ri * 2 + 1];
        m->phys_anchor[ri * 2] = from;
        if (m->auto_flags & MIMUS_AUTO_PHYSICS) {
            // 锚点在这几小步里匀速移到新位置，低帧率时也不会一顿一顿
            for (u32 s = 0; s < steps; s++)
                step_chain(m, ri, from + (target - from) * ((float)(s + 1) / (float)steps));
        } else {
            rest(m, ri, target);
        }
        m->phys_anchor[ri * 2 + 1] = target;
        read_outputs(m, ri);
    }
    m->phys_ready = 1;
}

}  // namespace mimus
