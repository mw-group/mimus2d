// Morphe 的动画驱动：每帧根据开着的模式算出一组参数值。
// 只负责“参数怎么随时间变”，不碰绘制。方向约定来自模型数据：
//   HeadX +：脸转向画面右；HeadY +：低头；EyeBallY +：向下看；Brow −：眉毛抬起；
//   BodyX +：重心移向画面右。
import { Blinker, Rng, Spring, clamp, ease, noise } from '../src/motion';

export interface Modes {
  idle: boolean;
  follow: boolean;
  talk: boolean;
  move: boolean;
  /** 指针相对头部的位置，-1..1；x 右为正，y 下为正 */
  px: number;
  py: number;
}

const STEP = 1 / 120;
const TAU = Math.PI * 2;

/** 一束头发：追着“被甩出去的目标”走的弹簧。omega 小 = 重、慢；zeta 小 = 弹得久。 */
interface Strand { param: string; spring: Spring; gainX: number; gainY: number; windSeed: number; wind: number; }

export class MorpheDriver {
  private t = 0;
  private acc = 0;
  private rng = new Rng(20261220);
  private blink = new Blinker(this.rng);

  private breathPhase = 0;
  private shiftTarget = 0;
  private shiftAt = 3;
  private tiltTarget = 0;
  private tiltFrom = 9;
  private tiltUntil = 0;
  private gazeX = 0;
  private gazeY = 0;
  private gazeAt = 1.5;

  private syllableUntil = 0;
  private phraseUntil = 0;
  private pauseUntil = 0.4;
  private mouthTarget = 0;
  private nod = 0;

  private eyeX = new Spring(24, 0.95);
  private eyeY = new Spring(24, 0.95);
  private headX = new Spring(6.5, 0.8);
  private headY = new Spring(6.5, 0.8);
  private headZ = new Spring(3.6, 1);
  private bodyX = new Spring(2.0, 1);
  private mouth = new Spring(46, 0.85);
  private browL = new Spring(11, 1);
  private browR = new Spring(11, 1);
  private limbs = new Map<string, Spring>();

  private strands: Strand[] = [
    { param: 'HairBack', spring: new Spring(5.2, 0.30), gainX: 0.014, gainY: 0, windSeed: 31, wind: 0.05 },
    { param: 'HairLongL', spring: new Spring(4.4, 0.24), gainX: 0.016, gainY: 0, windSeed: 32, wind: 0.07 },
    { param: 'HairLongR', spring: new Spring(4.9, 0.27), gainX: 0.015, gainY: 0, windSeed: 33, wind: 0.07 },
    { param: 'HairSideL', spring: new Spring(8.5, 0.34), gainX: 0.012, gainY: 0, windSeed: 34, wind: 0.05 },
    { param: 'Fringe', spring: new Spring(10.5, 0.38), gainX: 0.011, gainY: 0, windSeed: 35, wind: 0.04 },
    { param: 'Curl', spring: new Spring(12.5, 0.16), gainX: 0.015, gainY: 0.012, windSeed: 36, wind: 0.06 },
    { param: 'Phones', spring: new Spring(9, 0.6), gainX: 0.008, gainY: 0, windSeed: 37, wind: 0 },
  ];
  private prevX = 0;
  private prevY = 0;
  private velX = 0;
  private velY = 0;

  private out: Record<string, number> = {};

  /** 回到初始状态（恢复默认姿势时用） */
  reset(): void {
    for (const s of [this.eyeX, this.eyeY, this.headX, this.headY, this.headZ, this.bodyX, this.mouth, this.browL, this.browR]) s.reset();
    this.limbs.forEach((s) => s.reset());
    this.strands.forEach((s) => s.spring.reset());
    this.velX = this.velY = 0;
    this.prevX = this.prevY = 0;
    this.limbs.clear();
  }

  private limb(name: string, target: number, omega = 7, zeta = 0.85): number {
    let s = this.limbs.get(name);
    if (!s) { s = new Spring(omega, zeta, target); this.limbs.set(name, s); }
    return s.step(target, STEP);
  }

  /** 推进 dt 秒，返回各参数的值。内部按固定的 1/120 秒小步走，所以帧率高低不影响结果。 */
  update(dt: number, m: Modes): Record<string, number> {
    this.acc += Math.min(dt, 0.1);
    while (this.acc >= STEP) {
      this.acc -= STEP;
      this.t += STEP;
      this.tick(m);
    }
    return this.out;
  }

  private tick(m: Modes): void {
    const t = this.t, o = this.out, rng = this.rng;
    let bodyT = 0, headXT = 0, headYT = 0, headZT = 0, browT = 0;
    let breath = 0;

    // —— 待机 ——
    if (m.idle) {
      // 呼吸：一口气约 3.7 秒，长短略有变化；吸气比呼气快
      this.breathPhase += (STEP * TAU) / (3.7 * (1 + 0.13 * noise(t * 0.13, 1)));
      const u = (this.breathPhase / TAU) % 1;
      breath = u < 0.42 ? ease(u / 0.42) : 1 - ease((u - 0.42) / 0.58);

      // 重心：隔几秒换一边站，平时只有很小的晃动
      if (t >= this.shiftAt) {
        const side = this.shiftTarget >= 0 ? -1 : 1;
        this.shiftTarget = side * rng.range(0.18, 0.5);
        this.shiftAt = t + rng.range(6, 11);
      }
      bodyT += this.shiftTarget + 0.1 * noise(t * 0.21, 2);

      headXT += 0.15 * noise(t * 0.17, 3);
      headYT += 0.13 * noise(t * 0.19, 4) - 0.05 * (breath - 0.5);

      // 歪头：平时保持正直，隔一阵轻轻歪一下再回正
      if (t >= this.tiltFrom && this.tiltUntil < this.tiltFrom) {
        this.tiltTarget = (rng.next() < 0.5 ? -1 : 1) * rng.range(1.8, 3.2);
        this.tiltUntil = t + rng.range(1.3, 2.6);
      }
      if (this.tiltUntil >= this.tiltFrom) {
        if (t < this.tiltUntil) headZT += this.tiltTarget;
        else this.tiltFrom = t + rng.range(9, 16);
      }
      headZT += 0.2 * noise(t * 0.23, 5);

      // 视线：没有在跟随时，隔一两秒看向别处，有时看回正前方
      if (!m.follow && t >= this.gazeAt) {
        if (rng.next() < 0.35) { this.gazeX = 0; this.gazeY = 0; }
        else { this.gazeX = rng.range(-0.42, 0.42); this.gazeY = rng.range(-0.2, 0.22); }
        this.gazeAt = t + rng.range(1.3, 3.6);
      }
    }

    // —— 跟随指针 ——
    let gx = this.gazeX, gy = this.gazeY;
    if (m.follow) {
      gx = clamp(m.px, -1, 1);
      gy = clamp(m.py, -1, 1);
      headXT += 0.72 * gx;
      headYT += 0.6 * gy;
      bodyT += 0.16 * gx;
      headZT += 0.6 * gx * gy;
    } else if (m.idle) {
      headXT += 0.26 * gx;
      headYT += 0.2 * gy;
    } else {
      gx = 0; gy = 0;
    }

    // —— 说话 ——
    if (m.talk) {
      if (t >= this.pauseUntil && t >= this.phraseUntil) {
        if (this.phraseUntil > 0 && this.pauseUntil < this.phraseUntil) {
          this.pauseUntil = t + rng.range(0.35, 1.1);   // 一句说完，停一下
          this.mouthTarget = 0;
        } else {
          this.phraseUntil = t + rng.range(1.1, 2.8);    // 开始新的一句
          this.syllableUntil = 0;
        }
      }
      if (t < this.phraseUntil && t >= this.pauseUntil && t >= this.syllableUntil) {
        const closed = rng.next() < 0.22;
        this.mouthTarget = closed ? rng.range(0, 0.12) : rng.range(0.4, 1);
        this.syllableUntil = t + rng.range(0.09, 0.19);
        if (!closed && rng.next() < 0.3) this.nod = 1;   // 重音时轻轻点一下头
      }
      this.nod *= 1 - 6 * STEP;
      headYT += 0.16 * this.nod;
      browT -= 0.35 * this.nod + (t < this.phraseUntil ? 0.12 : 0);
    } else {
      this.mouthTarget = 0;
      this.phraseUntil = 0;
      this.pauseUntil = 0;
      this.nod = 0;
    }

    // —— 全身动作：原地踏步 + 摆臂 ——
    let liftL = 0, liftR = 0;
    if (m.move) {
      const period = 2.6;
      const bump = (phase: number) => {
        const u = ((t / period + phase) % 1 + 1) % 1;
        return u < 0.42 ? Math.sin((u / 0.42) * Math.PI) ** 2 : 0;
      };
      liftL = bump(0);
      liftR = bump(0.5);
      bodyT += 0.5 * (liftL - liftR);          // 抬左脚时重心移到右脚
      headYT += 0.1 * (liftL + liftR);
    }

    // —— 身体和头 ——
    const bx = this.bodyX.step(clamp(bodyT, -1, 1), STEP);
    const bodyZ = 1.3 * bx + (m.idle ? 0.25 * noise(t * 0.15, 6) : 0);
    const hx = this.headX.step(clamp(headXT, -1, 1), STEP);
    const hy = this.headY.step(clamp(headYT, -1, 1), STEP);
    const hz = this.headZ.step(clamp(headZT - 0.25 * bodyZ, -5, 5), STEP);   // 身体倾斜时头略微回正
    o.BodyX = bx;
    o.BodyZ = bodyZ;
    o.Breath = breath;
    o.HeadX = hx;
    o.HeadY = hy;
    o.HeadZ = hz;

    // —— 眼睛、眉毛、嘴 ——
    // 头已经转过去的部分，眼珠就不用再转那么多
    o.EyeBallX = this.eyeX.step(clamp(gx - 0.35 * hx, -1, 1), STEP);
    o.EyeBallY = this.eyeY.step(clamp(gy - 0.3 * hy, -1, 1), STEP);
    const open = m.idle || m.talk || m.follow || m.move ? this.blink.value(t) : 1;
    o.EyeOpenL = open;
    o.EyeOpenR = open;
    // 向上看时眉毛跟着抬一点；眨眼睁开的瞬间也带一下
    const browBase = browT + 0.25 * Math.min(0, o.EyeBallY) + (m.idle ? 0.08 * noise(t * 0.3, 7) : 0);
    o.BrowL = this.browL.step(clamp(browBase, -1, 1), STEP);
    o.BrowR = this.browR.step(clamp(browBase * 0.85 + (m.idle ? 0.05 * noise(t * 0.27, 8) : 0), -1, 1), STEP);
    o.MouthOpen = clamp(this.mouth.step(this.mouthTarget, STEP), 0, 1);

    // —— 手臂 ——
    for (const side of ['L', 'R'] as const) {
      const z = side === 'L' ? 1 : -1;
      const lift = side === 'L' ? liftL : liftR;
      const other = side === 'L' ? liftR : liftL;
      let arm: number, elbow: number, wrist: number;
      if (m.move) {
        arm = 2 + 9 * other;                 // 摆臂和对侧的腿同步
        elbow = 1 + 13 * other * other;
        wrist = 6 * Math.sin(t * 4.2 + (z > 0 ? 0 : Math.PI)) * (0.3 + other);
      } else if (m.idle) {
        arm = 0.6 + 0.35 * breath + 0.9 * z * bx;
        elbow = 1.6 + 1.1 * noise(t * 0.22, side === 'L' ? 9 : 10);
        wrist = 2.2 * noise(t * 0.31, side === 'L' ? 11 : 12);
      } else {
        arm = 0; elbow = 0; wrist = 0;
      }
      // 手臂本身也有一点惯性：欠阻尼的弹簧，停下时会轻轻晃一下
      o['Arm' + side] = this.limb('Arm' + side, arm, 6, 0.7);
      o['Elbow' + side] = this.limb('Elbow' + side, elbow, 7, 0.6);
      o['Wrist' + side] = this.limb('Wrist' + side, wrist, 9, 0.55);

      // —— 腿：重心移动时髋和踝反向补偿，脚才会留在原地 ——
      const leg = 4.2 * lift;
      o['Thigh' + side] = this.limb('Thigh' + side, leg - 1.4 * bx * z, 14, 1);
      o['Knee' + side] = this.limb('Knee' + side, leg * 1.61, 14, 1);
      o['Ankle' + side] = this.limb('Ankle' + side, leg * 1.1 + 1.4 * bx * z, 14, 1);
      o['Foot' + side] = this.limb('Foot' + side, -6.5 * lift, 14, 1);
      o['Lift' + side] = this.limb('Lift' + side, lift, 16, 1);
    }

    // —— 头发：头和身体的移动速度把发束往反方向“甩”，弹簧再把它拉回来 ——
    // 位置的单位大致是画布像素，只用来算速度
    const posX = hx * 10 + hz * 3 + bx * 20 + bodyZ * 4;
    const posY = hy * 5 - breath * 6 - (liftL + liftR) * 12;
    const rawVX = (posX - this.prevX) / STEP, rawVY = (posY - this.prevY) / STEP;
    this.prevX = posX;
    this.prevY = posY;
    this.velX += (rawVX - this.velX) * 0.2;
    this.velY += (rawVY - this.velY) * 0.2;
    const active = m.idle || m.follow || m.talk || m.move;
    for (const s of this.strands) {
      const wind = active ? s.wind * noise(t * 0.35, s.windSeed) : 0;
      const target = clamp(-s.gainX * this.velX - s.gainY * this.velY, -1.3, 1.3) + wind;
      o[s.param] = clamp(s.spring.step(target, STEP), -1, 1);
    }
  }
}
