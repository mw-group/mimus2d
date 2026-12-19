// 按文字的显示节奏驱动口型（没有语音时用）：一个字一个字往前走，每个字对应一个元音。
// 日语假名按它本身的元音；拉丁字母里的 a i u e o 按字母；标点和空格闭嘴；其余的字（汉字等）没有读音信息，
// 按字的编码固定地分配一个元音——同一句话每次的口型都一样，只是不保证和真实读音一致。
import type { MimusModel } from './mimus2d';

const ROWS: [string, number][] = [
  ['あかさたなはまやらわがざだばぱぁゃアカサタナハマヤラワガザダバパァャ', 1],
  ['いきしちにひみりぎじぢびぴぃイキシチニヒミリギジヂビピィ', 2],
  ['うくすつぬふむゆるぐずづぶぷぅゅっウクスツヌフムユルグズヅブプゥュッヴ', 3],
  ['えけせてねへめれげぜでべぺぇエケセテネヘメレゲゼデベペェ', 4],
  ['おこそとのほもよろをごぞどぼぽぉょオコソトノホモヨロヲゴゾドボポォョ', 5],
];
const KANA = new Map<string, number>();
for (const [chars, v] of ROWS) for (const c of chars) KANA.set(c, v);
const LATIN: Record<string, number> = { a: 1, i: 2, u: 3, e: 4, o: 5, y: 2, w: 3 };
const PAUSE = /[\s、。，．,.!?！？…・「」『』（）()\-—:：;；"'“”]/;

/** 一个字对应哪个元音：0 = 闭嘴，-1 = 保持上一个（长音、辅音字母） */
export function vowelOf(ch: string): number {
  if (PAUSE.test(ch)) return 0;
  if (ch === 'ー' || ch === '〜' || ch === '～') return -1;
  if (ch === 'ん' || ch === 'ン') return 0;
  const k = KANA.get(ch);
  if (k) return k;
  const lower = ch.toLowerCase();
  if (lower >= 'a' && lower <= 'z') return LATIN[lower] ?? -1;
  if (lower >= '0' && lower <= '9') return 1 + (lower.charCodeAt(0) % 5);
  return 1 + ((ch.codePointAt(0) ?? 0) % 5);     // 汉字等：固定分配
}

export class TextLipSync {
  private chars: string[] = [];
  private pos = 0;
  private acc = 0;
  private last = 0;
  /** 每秒几个字 */
  speed = 9;

  get speaking(): boolean { return this.pos < this.chars.length; }
  /** 已经“说”到第几个字（给宿主同步显示文字用） */
  get index(): number { return this.pos; }

  start(text: string, charsPerSecond = 9): void {
    this.chars = Array.from(text);
    this.pos = 0;
    this.acc = 0;
    this.last = 0;
    this.speed = charsPerSecond;
  }
  stop(model: MimusModel): void { this.chars = []; this.pos = 0; model.setVowel(0, 0); }

  /** 每帧调用，在 model.advance 之前 */
  update(dt: number, model: MimusModel): void {
    if (!this.speaking) return;
    this.acc += dt * this.speed;
    while (this.acc >= 1 && this.pos < this.chars.length) {
      this.acc -= 1;
      const v = vowelOf(this.chars[this.pos++]);
      if (v >= 0) this.last = v;
    }
    if (this.pos >= this.chars.length) { model.setVowel(0, 0); return; }
    model.setVowel(this.last, this.last ? 0.9 : 0);
  }
}
