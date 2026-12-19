// 动画用的小工具：弹簧、平滑噪声、眨眼计时。
// 说明：这些目前放在框架层（TypeScript）。正式的物理和自动眨眼要进核心
// （docs/FEATURES.md 的 B、C 部分），到时这里只保留调用。

/** 可复现的随机数（0..1） */
export class Rng {
  private s: number;
  constructor(seed = 1) { this.s = seed >>> 0 || 1; }
  next(): number {
    let x = this.s;
    x ^= x << 13; x ^= x >>> 17; x ^= x << 5;
    this.s = x >>> 0;
    return this.s / 4294967296;
  }
  range(a: number, b: number): number { return a + (b - a) * this.next(); }
}

/**
 * 弹簧：让一个值追着目标走。omega 越大追得越快；
 * zeta 小于 1 会冲过头再弹回来（头发），等于 1 时刚好不过冲（头、身体）。
 */
export class Spring {
  x: number;
  v = 0;
  constructor(public omega: number, public zeta: number, x = 0) { this.x = x; }
  step(target: number, h: number): number {
    const a = this.omega * this.omega * (target - this.x) - 2 * this.zeta * this.omega * this.v;
    this.v += a * h;
    this.x += this.v * h;
    return this.x;
  }
  reset(x = 0): void { this.x = x; this.v = 0; }
}

function hash(i: number, seed: number): number {
  let x = Math.imul(i ^ (seed * 374761393), 668265263);
  x = Math.imul(x ^ (x >>> 13), 1274126177);
  return ((x ^ (x >>> 16)) >>> 0) / 4294967295;
}

/** 平滑噪声，-1..1。同样的输入永远得到同样的输出；不像正弦那样有固定周期。 */
export function noise(t: number, seed: number): number {
  const one = (u: number, s: number) => {
    const i = Math.floor(u), f = u - i;
    const w = f * f * (3 - 2 * f);
    return (hash(i, s) * (1 - w) + hash(i + 1, s) * w) * 2 - 1;
  };
  return one(t, seed) * 0.65 + one(t * 2.17 + 5.3, seed + 11) * 0.35;
}

/** 眨眼：随机间隔，偶尔连眨两下。value() 返回眼睛开合（1 睁，0 闭）。 */
export class Blinker {
  private next: number;
  private start = -1;
  private again = false;
  constructor(private rng: Rng) { this.next = rng.range(1.2, 3.5); }
  value(t: number): number {
    if (this.start < 0 && t >= this.next) {
      this.start = t;
      this.again = this.rng.next() < 0.18;
    }
    if (this.start < 0) return 1;
    const u = t - this.start;
    const close = 0.07, hold = 0.045, open = 0.14;
    if (u < close) return 1 - ease(u / close);
    if (u < close + hold) return 0;
    if (u < close + hold + open) return ease((u - close - hold) / open);
    this.start = -1;
    this.next = t + (this.again ? this.rng.range(0.12, 0.22) : this.rng.range(2.2, 5.5));
    return 1;
  }
}

export function ease(u: number): number {
  const c = Math.min(1, Math.max(0, u));
  return c * c * (3 - 2 * c);
}

export function clamp(v: number, a: number, b: number): number {
  return Math.min(b, Math.max(a, v));
}

/**
 * 帧率统计：每半秒给出一次平均帧率和这段时间里最慢的一帧。
 * 平均值高但最慢帧很长，说明有卡顿；只看平均值会漏掉。
 */
export class FpsMeter {
  fps = 0;
  worstMs = 0;
  private frames = 0;
  private span = 0;
  private worst = 0;
  /** dt：这一帧距上一帧的秒数。返回 true 表示数字刚更新。 */
  tick(dt: number): boolean {
    this.frames++;
    this.span += dt;
    if (dt > this.worst) this.worst = dt;
    if (this.span < 0.5) return false;
    this.fps = this.frames / this.span;
    this.worstMs = this.worst * 1000;
    this.frames = 0;
    this.span = 0;
    this.worst = 0;
    return true;
  }
}
