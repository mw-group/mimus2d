// Morphe 的“演出”（v03 测试页用；v02 测试页仍用 morphe_driver.ts，方便对比）。
// 和旧版的区别：大部分时间头保持直立，只偶尔歪头或转头看一眼；身体换重心的幅度减小、间隔加长；
// 身体动的时候头晚一拍并略微反向回正，不再和身体整块同步摆。
// Morphe 的“演出”：这个角色待机时怎么站、什么时候歪头、踏步时手脚怎么配合。
// 通用的部分（眨眼、呼吸、视线和头部跟随、口型、头发物理）在核心里，这里不重复。
// 这个文件只产出“宿主写给核心的参数值”，核心再在上面叠加自动行为和物理。
//
// 方向约定：HeadX +：脸转向画面右；HeadY +：低头；Brow −：眉毛抬起；BodyX +：重心移向画面右。
import { Rng, Spring, clamp, noise } from '../src/motion';

export interface Modes {
  idle: boolean;
  follow: boolean;
  talk: boolean;
  move: boolean;
  /** 指针相对头部的位置，-1..1；x 右为正，y 下为正 */
  px: number;
  py: number;
  /** 上一帧核心算出的呼吸值 0..1（手臂随呼吸略微起伏用） */
  breath: number;
}

export interface Stage {
  /** 写给核心的参数值 */
  params: Record<string, number>;
  /** 让角色看向哪里 */
  lookX: number;
  lookY: number;
  /** 环境里的微风 */
  wind: number;
}

const STEP = 1 / 120;

export class MorpheDriver {
  private t = 0;
  private acc = 0;
  private rng = new Rng(20261220);

  private shiftTarget = 0;
  private shiftAt = 3;
  private tiltTarget = 0;
  private tiltFrom = 9;
  private tiltUntil = 0;
  private gazeX = 0;
  private gazeY = 0;
  private gazeAt = 1.5;
  private glanceAt = 6;
  private glanceUntil = 0;
  private headLag = new Spring(2.6, 0.75);

  private headZ = new Spring(3.6, 1);
  private bodyX = new Spring(2.0, 1);
  private brow = new Spring(9, 1);
  private limbs = new Map<string, Spring>();

  private out: Stage = { params: {}, lookX: 0, lookY: 0, wind: 0 };

  reset(): void {
    this.headZ.reset();
    this.bodyX.reset();
    this.brow.reset();
    this.headLag.reset();
    this.limbs.clear();
  }

  private limb(name: string, target: number, omega = 7, zeta = 0.85): number {
    let s = this.limbs.get(name);
    if (!s) { s = new Spring(omega, zeta, target); this.limbs.set(name, s); }
    return s.step(target, STEP);
  }

  /** 推进 dt 秒。内部按固定的 1/120 秒小步走，所以帧率高低不影响结果。 */
  update(dt: number, m: Modes): Stage {
    this.acc += Math.min(dt, 0.1);
    while (this.acc >= STEP) {
      this.acc -= STEP;
      this.t += STEP;
      this.tick(m);
    }
    return this.out;
  }

  private tick(m: Modes): void {
    const t = this.t, o = this.out.params, rng = this.rng;
    let bodyT = 0, headZT = 0, headX = 0, headY = 0;

    if (m.idle) {
      // 重心：隔几秒换一边站，平时只有很小的晃动
      if (t >= this.shiftAt) {
        const side = this.shiftTarget >= 0 ? -1 : 1;
        this.shiftTarget = side * rng.range(0.1, 0.3);
        this.shiftAt = t + rng.range(8, 14);
      }
      bodyT += this.shiftTarget + 0.05 * noise(t * 0.21, 2);

      // 头的细微晃动：不重复的平滑噪声，不是固定周期
      headX = 0.04 * noise(t * 0.17, 3);
      headY = 0.04 * noise(t * 0.19, 4) - 0.05 * (m.breath - 0.5);

      // 歪头：平时保持正直，隔一阵轻轻歪一下再回正
      if (t >= this.tiltFrom && this.tiltUntil < this.tiltFrom) {
        this.tiltTarget = (rng.next() < 0.5 ? -1 : 1) * rng.range(1.5, 2.8);
        this.tiltUntil = t + rng.range(1.3, 2.6);
      }
      if (this.tiltUntil >= this.tiltFrom) {
        if (t < this.tiltUntil) headZT += this.tiltTarget;
        else this.tiltFrom = t + rng.range(9, 16);
      }
      headZT += 0.12 * noise(t * 0.23, 5);

      // 视线：没有在跟随时，隔一两秒看向别处，有时看回正前方
      // 平时只是眼睛在正前方附近小范围游移（头几乎不动）；隔一阵才真的转头看一眼，看完回正
      if (!m.follow && t >= this.glanceAt) {
        this.gazeX = (rng.next() < 0.5 ? -1 : 1) * rng.range(0.4, 0.62);
        this.gazeY = rng.range(-0.22, 0.2);
        this.glanceUntil = t + rng.range(1.6, 2.8);
        this.glanceAt = this.glanceUntil + rng.range(7, 13);
        this.gazeAt = this.glanceUntil;
      }
      if (!m.follow && t >= this.gazeAt) {
        if (rng.next() < 0.5) { this.gazeX = 0; this.gazeY = 0; }
        else { this.gazeX = rng.range(-0.14, 0.14); this.gazeY = rng.range(-0.09, 0.09); }
        this.gazeAt = t + rng.range(1.6, 4.0);
      }
    }

    // 看向哪里：跟随时是指针；待机时是上面随机选的点（幅度小，头只会略微带一下）
    if (m.follow) {
      this.out.lookX = clamp(m.px, -1, 1);
      this.out.lookY = clamp(m.py, -1, 1);
      headZT += 0.6 * this.out.lookX * this.out.lookY;
    } else if (m.idle) {
      this.out.lookX = this.gazeX;
      this.out.lookY = this.gazeY;
    } else {
      this.out.lookX = 0;
      this.out.lookY = 0;
    }
    this.out.wind = m.idle || m.follow || m.talk || m.move ? 0.8 * noise(t * 0.3, 31) : 0;

    // 全身动作：原地踏步 + 摆臂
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
      headY += 0.1 * (liftL + liftR);
    }

    const bx = this.bodyX.step(clamp(bodyT, -1, 1), STEP);
    const bodyZ = (m.move ? 1.3 : 0.75) * bx + (m.idle ? 0.15 * noise(t * 0.15, 6) : 0);
    // 头比身体晚一拍：身体已经移过去了，头还留在原处一会儿，再跟上
    const lag = this.headLag.step(bx, STEP);
    headX += 0.35 * (lag - bx);
    o.BodyX = bx;
    o.BodyZ = bodyZ;
    o.HeadX = headX;
    o.HeadY = headY;
    o.HeadZ = this.headZ.step(clamp(headZT - 0.6 * bodyZ + 2.2 * (bx - lag), -5, 5), STEP);   // 身体倾斜时头回正，保持直立

    // 眉毛：说话时略微抬起，平时有很小的变化
    const browT = (m.talk ? -0.22 : 0) + (m.idle ? 0.08 * noise(t * 0.3, 7) : 0) + 0.2 * Math.min(0, this.out.lookY);
    const b = this.brow.step(clamp(browT, -1, 1), STEP);
    o.BrowL = b;
    o.BrowR = b * 0.85 + (m.idle ? 0.05 * noise(t * 0.27, 8) : 0);

    for (const side of ['L', 'R'] as const) {
      const z = side === 'L' ? 1 : -1;
      const lift = side === 'L' ? liftL : liftR;
      const other = side === 'L' ? liftR : liftL;
      let arm = 0, elbow = 0, wrist = 0;
      if (m.move) {
        arm = 2 + 9 * other;                 // 摆臂和对侧的腿同步
        elbow = 1 + 13 * other * other;
        wrist = 6 * Math.sin(t * 4.2 + (z > 0 ? 0 : Math.PI)) * (0.3 + other);
      } else if (m.idle) {
        arm = 0.6 + 0.35 * m.breath + 0.9 * z * bx;
        elbow = 1.6 + 1.1 * noise(t * 0.22, side === 'L' ? 9 : 10);
        wrist = 2.2 * noise(t * 0.31, side === 'L' ? 11 : 12);
      }
      // 手臂本身有一点惯性：欠阻尼的弹簧，停下时会轻轻晃一下
      o['Arm' + side] = this.limb('Arm' + side, arm, 6, 0.7);
      o['Elbow' + side] = this.limb('Elbow' + side, elbow, 7, 0.6);
      o['Wrist' + side] = this.limb('Wrist' + side, wrist, 9, 0.55);

      // 腿：重心移动时髋和踝反向补偿，脚才会留在原地
      const leg = 4.2 * lift;
      o['Thigh' + side] = this.limb('Thigh' + side, leg - 1.4 * bx * z, 14, 1);
      o['Knee' + side] = this.limb('Knee' + side, leg * 1.61, 14, 1);
      o['Ankle' + side] = this.limb('Ankle' + side, leg * 1.1 + 1.4 * bx * z, 14, 1);
      o['Foot' + side] = this.limb('Foot' + side, -6.5 * lift, 14, 1);
      o['Lift' + side] = this.limb('Lift' + side, lift, 16, 1);
    }
  }
}
