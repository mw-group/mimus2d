// Mimus2D 网页框架层：加载 WASM 核心和模型，用 WebGL 绘制。
// 核心只算不画；这里负责贴图、遮罩、混合模式、乘色和屏幕色。

type Ptr = number;

interface CoreExports {
  memory: WebAssembly.Memory;
  mimus_wasm_alloc(size: number): Ptr;
  mimus_wasm_reset(): void;
  mimus_wasm_mark(): number;
  mimus_wasm_release(mark: number): void;
  mimus_unseal(data: Ptr, size: number, kind: number): number;
  mimus_sealed_only(): number;
  mimus_version(): number;
  mimus_validate(data: Ptr, size: number): number;
  mimus_model_memory_size(data: Ptr, size: number): number;
  mimus_model_init(data: Ptr, size: number, mem: Ptr, memSize: number): Ptr;
  mimus_canvas_width(m: Ptr): number;
  mimus_canvas_height(m: Ptr): number;
  mimus_texture_count(m: Ptr): number;
  mimus_param_count(m: Ptr): number;
  mimus_param_name(m: Ptr, i: number): Ptr;
  mimus_param_min(m: Ptr, i: number): number;
  mimus_param_max(m: Ptr, i: number): number;
  mimus_param_default(m: Ptr, i: number): number;
  mimus_param_values(m: Ptr): Ptr;
  mimus_group_count(m: Ptr): number;
  mimus_group_name(m: Ptr, i: number): Ptr;
  mimus_group_opacities(m: Ptr): Ptr;
  mimus_update(m: Ptr): void;
  mimus_advance(m: Ptr, dt: number): void;
  mimus_set_auto(m: Ptr, flags: number): void;
  mimus_set_look(m: Ptr, x: number, y: number): void;
  mimus_set_talking(m: Ptr, on: number): void;
  mimus_set_mouth(m: Ptr, level: number): void;
  mimus_set_wind(m: Ptr, x: number): void;
  mimus_seed(m: Ptr, seed: number): void;
  mimus_param_final(m: Ptr): Ptr;
  mimus_mesh_count(m: Ptr): number;
  mimus_mesh_name(m: Ptr, i: number): Ptr;
  mimus_mesh_vertex_count(m: Ptr, i: number): number;
  mimus_mesh_uvs(m: Ptr, i: number): Ptr;
  mimus_mesh_index_count(m: Ptr, i: number): number;
  mimus_mesh_indices(m: Ptr, i: number): Ptr;
  mimus_mesh_texture(m: Ptr, i: number): number;
  mimus_mesh_blend(m: Ptr, i: number): number;
  mimus_mesh_flags(m: Ptr, i: number): number;
  mimus_mesh_mask_count(m: Ptr, i: number): number;
  mimus_mesh_masks(m: Ptr, i: number): Ptr;
  mimus_mesh_multiply_color(m: Ptr, i: number): number;
  mimus_mesh_screen_color(m: Ptr, i: number): number;
  mimus_mesh_color(m: Ptr, i: number): Ptr;
  mimus_pose_count(m: Ptr): number;
  mimus_pose_name(m: Ptr, i: number): Ptr;
  mimus_pose_option_count(m: Ptr, i: number): number;
  mimus_pose_option_name(m: Ptr, i: number, k: number): Ptr;
  mimus_pose_current(m: Ptr, i: number): number;
  mimus_pose_set(m: Ptr, i: number, choice: number, fade: number): void;
  mimus_set_vowel(m: Ptr, vowel: number, level: number): void;
  mimus_mesh_material(m: Ptr, mesh: number): number;
  mimus_material_count(m: Ptr): number;
  mimus_material_name(m: Ptr, i: number): Ptr;
  mimus_material_shader(m: Ptr, i: number): Ptr;
  mimus_material_param_count(m: Ptr, i: number): number;
  mimus_material_params(m: Ptr, i: number): Ptr;
  mimus_pack_count(data: Ptr, size: number): number;
  mimus_pack_kind(data: Ptr, size: number, i: number): number;
  mimus_pack_name(data: Ptr, size: number, i: number): Ptr;
  mimus_pack_data(data: Ptr, size: number, i: number): Ptr;
  mimus_pack_size(data: Ptr, size: number, i: number): number;
  mimus_hit_count(m: Ptr): number;
  mimus_hit_name(m: Ptr, i: number): Ptr;
  mimus_hit_mesh(m: Ptr, i: number): number;
  mimus_hit_test(m: Ptr, x: number, y: number): number;
  mimus_user_count(m: Ptr): number;
  mimus_user_kind(m: Ptr, i: number): number;
  mimus_user_target(m: Ptr, i: number): number;
  mimus_user_key(m: Ptr, i: number): Ptr;
  mimus_user_value(m: Ptr, i: number): Ptr;
  mimus_mesh_positions(m: Ptr, i: number): Ptr;
  mimus_mesh_opacity(m: Ptr, i: number): number;
  mimus_mesh_changed(m: Ptr, i: number): number;
  mimus_render_order(m: Ptr): Ptr;
  mimus_motion_count(m: Ptr): number;
  mimus_motion_name(m: Ptr, i: number): Ptr;
  mimus_motion_duration(m: Ptr, i: number): number;
  mimus_motion_loops(m: Ptr, i: number): number;
  mimus_motion_play(m: Ptr, layer: number, motion: number, priority: number): number;
  mimus_motion_queue(m: Ptr, layer: number, motion: number, priority: number): number;
  mimus_motion_set_idle(m: Ptr, layer: number, motion: number): void;
  mimus_motion_stop(m: Ptr, layer: number, fade: number): void;
  mimus_motion_set_weight(m: Ptr, layer: number, weight: number): void;
  mimus_motion_set_speed(m: Ptr, layer: number, speed: number): void;
  mimus_motion_current(m: Ptr, layer: number): number;
  mimus_motion_time(m: Ptr, layer: number): number;
  mimus_event_count(m: Ptr): number;
  mimus_event_name(m: Ptr, i: number): Ptr;
  mimus_event_motion(m: Ptr, i: number): number;
  mimus_event_layer(m: Ptr, i: number): number;
  mimus_model_opacity(m: Ptr): number;
  mimus_expression_count(m: Ptr): number;
  mimus_expression_name(m: Ptr, i: number): Ptr;
  mimus_expression_set(m: Ptr, expr: number, fade: number): void;
  mimus_expression_current(m: Ptr): number;
}

export const PRIORITY_IDLE = 1, PRIORITY_NORMAL = 2, PRIORITY_FORCE = 3;
export const MOTION_LAYERS = 4;
export interface MotionInfo { name: string; duration: number; loop: boolean; }
export interface MotionEvent { name: string; motion: string; layer: number; }

const ERRORS: Record<number, string> = {
  1: '文件太短', 2: '不是 .mimus 文件', 3: '文件版本不支持', 4: '内存没有对齐',
  5: '块结构不合法', 6: '名字引用越界', 7: '参数不合法', 8: '组不合法',
  9: '绑定不合法', 10: '变形器不合法', 11: '网格不合法',
  12: '这个核心只接受封装过的模型，或者模型没有通过校验', 13: '动作或表情的数据不合法',
};

const SEAL_HEADER = 32;
const KIND_MODEL = 1;
const KIND_TEXTURE = 2;
const KIND_PACK = 3;
export const PACK_MODEL = 1, PACK_TEXTURE = 2, PACK_OTHER = 3;
export interface PackFile { kind: number; name: string; data: Uint8Array; }

function isSealed(b: Uint8Array): boolean {
  return b.length >= 4 && b[0] === 0x4d && b[1] === 0x49 && b[2] === 0x4d && b[3] === 0x58;   // "MIMX"
}

export const BLEND_NORMAL = 0;
export const BLEND_ADD = 1;
export const BLEND_MULTIPLY = 2;

/** 自动行为的开关，可以相加 */
export const AUTO_BLINK = 1;
export const AUTO_BREATH = 2;
export const AUTO_LOOK = 4;
export const AUTO_PHYSICS = 8;
export const AUTO_LIP = 16;
export const AUTO_ALL = 31;

/** WASM 核心。一个页面加载一次，可以创建多个模型。 */
export class MimusCore {
  private constructor(readonly x: CoreExports) {}

  /**
   * names：发布版核心的导出名对照表（构建时生成的 export_map.json）。
   * 开发版核心的导出名是可读的，不用传。
   */
  static async load(wasm: ArrayBuffer | Uint8Array, names?: Record<string, string>): Promise<MimusCore> {
    const { instance } = await WebAssembly.instantiate(wasm as BufferSource, {});
    if (!names) return new MimusCore(instance.exports as unknown as CoreExports);
    const raw = instance.exports as Record<string, unknown>;
    const x: Record<string, unknown> = {};
    for (const k in names) x[k] = raw[names[k]];
    return new MimusCore(x as unknown as CoreExports);
  }

  /** 这个核心是否只接受封装（加密）过的模型 */
  get sealedOnly(): boolean { return this.x.mimus_sealed_only() !== 0; }

  /**
   * 解开一个封装过的贴图（或其他数据），返回明文。解密用的内存用完就还回去。
   * 不是封装文件时原样返回。
   */
  unsealTexture(file: Uint8Array): Uint8Array {
    if (!isSealed(file)) return file;
    const x = this.x;
    const mark = x.mimus_wasm_mark();
    const p = x.mimus_wasm_alloc(file.length);
    if (!p) throw new Error('Mimus2D: 内存不足');
    new Uint8Array(x.memory.buffer, p, file.length).set(file);
    const n = x.mimus_unseal(p, file.length, KIND_TEXTURE);
    if (!n) { x.mimus_wasm_release(mark); throw new Error('Mimus2D: 贴图校验失败'); }
    const view = new Uint8Array(x.memory.buffer, p + SEAL_HEADER, n);
    const out = view.slice();
    view.fill(0);
    x.mimus_wasm_release(mark);
    return out;
  }

  get version(): string {
    const v = this.x.mimus_version();
    return `${v >> 16}.${(v >> 8) & 255}.${v & 255}`;
  }

  createModel(file: Uint8Array): MimusModel {
    return new MimusModel(this, file);
  }
}

export interface ParamInfo { name: string; min: number; max: number; def: number; }

export interface MeshInfo {
  name: string;
  vertexCount: number;
  indexCount: number;
  texture: number;
  blend: number;
  maskInverted: boolean;
  /** 翻到背面时不画 */
  cull: boolean;
  /** 材质序号，-1 = 普通画法 */
  material: number;
  masks: number[];
  multiply: [number, number, number, number];
  screen: [number, number, number, number];
  uvs: Float32Array;       // 拷贝出来的，不随内存变化
  indices: Uint16Array;
}

function rgba(v: number): [number, number, number, number] {
  return [(v & 255) / 255, ((v >>> 8) & 255) / 255, ((v >>> 16) & 255) / 255, ((v >>> 24) & 255) / 255];
}

/** 一个模型实例：设置参数 → update() → 读结果。 */
export class MimusModel {
  readonly width: number;
  readonly height: number;
  readonly textureCount: number;
  readonly params: ParamInfo[] = [];
  readonly groups: string[] = [];
  readonly meshes: MeshInfo[] = [];
  readonly motions: MotionInfo[] = [];
  readonly expressions: string[] = [];
  /** 点击区域的名字 */
  readonly hitAreas: string[] = [];
  /** 姿势切换：每一项是一组互斥的选项 */
  readonly poses: { name: string; options: string[] }[] = [];
  /** 材质：着色器的名字和一组数，由自定义着色器使用 */
  readonly materials: { name: string; shader: string; params: number[] }[] = [];
  /** 自定义数据。kind：0 模型，1 参数，2 组，3 网格，4 变形器，5 动作，6 表情 */
  readonly userData: { kind: number; target: number; key: string; value: string }[] = [];
  /** 上一次 update() 核心花的时间（毫秒） */
  lastUpdateMs = 0;

  private readonly x: CoreExports;
  private readonly m: Ptr;
  private readonly paramPtr: Ptr;
  private readonly dataPtr: Ptr;
  private readonly dataSize: number;
  private readonly groupPtr: Ptr;
  private readonly orderPtr: Ptr;
  private readonly posPtr: Ptr[] = [];
  private readonly paramIndex = new Map<string, number>();
  private readonly groupIndex = new Map<string, number>();
  /** 自上次绘制以来顶点变过的网格（给绘制层用） */
  readonly dirty: Uint8Array;

  constructor(core: MimusCore, file: Uint8Array) {
    const x = (this.x = core.x);
    const data = x.mimus_wasm_alloc(file.length);
    if (!data) throw new Error('Mimus2D: 内存不足');
    new Uint8Array(x.memory.buffer, data, file.length).set(file);
    // 封装文件头里写着类型：单独的模型，或者模型包（模型 + 贴图 + 附带文件）
    const sealedKind = isSealed(file) ? file[6] | (file[7] << 8) : 0;
    this.dataPtr = data;
    this.dataSize = file.length;
    if (sealedKind && !x.mimus_unseal(data, file.length, sealedKind === KIND_PACK ? KIND_PACK : KIND_MODEL))
      throw new Error('Mimus2D: 模型校验失败（文件被改过，或不是用这个项目的密钥封装的）');
    const err = x.mimus_validate(data, file.length);
    if (err) throw new Error('Mimus2D: 模型文件无效（' + (ERRORS[err] ?? err) + '）');
    const need = x.mimus_model_memory_size(data, file.length);
    const mem = x.mimus_wasm_alloc(need);
    const m = (this.m = need && mem ? x.mimus_model_init(data, file.length, mem, need) : 0);
    if (!m) throw new Error('Mimus2D: 模型初始化失败');

    this.width = x.mimus_canvas_width(m);
    this.height = x.mimus_canvas_height(m);
    this.textureCount = x.mimus_texture_count(m);
    this.paramPtr = x.mimus_param_values(m);
    this.groupPtr = x.mimus_group_opacities(m);
    this.orderPtr = x.mimus_render_order(m);

    for (let i = 0; i < x.mimus_param_count(m); i++) {
      const name = this.str(x.mimus_param_name(m, i));
      this.params.push({ name, min: x.mimus_param_min(m, i), max: x.mimus_param_max(m, i), def: x.mimus_param_default(m, i) });
      this.paramIndex.set(name, i);
    }
    for (let i = 0; i < x.mimus_group_count(m); i++) {
      const name = this.str(x.mimus_group_name(m, i));
      this.groups.push(name);
      this.groupIndex.set(name, i);
    }
    for (let i = 0; i < x.mimus_motion_count(m); i++)
      this.motions.push({ name: this.str(x.mimus_motion_name(m, i)), duration: x.mimus_motion_duration(m, i), loop: !!x.mimus_motion_loops(m, i) });
    for (let i = 0; i < x.mimus_expression_count(m); i++) this.expressions.push(this.str(x.mimus_expression_name(m, i)));
    for (let i = 0; i < x.mimus_hit_count(m); i++) this.hitAreas.push(this.str(x.mimus_hit_name(m, i)));
    for (let i = 0; i < x.mimus_pose_count(m); i++) {
      const options: string[] = [];
      for (let k = 0; k < x.mimus_pose_option_count(m, i); k++) options.push(this.str(x.mimus_pose_option_name(m, i, k)));
      this.poses.push({ name: this.str(x.mimus_pose_name(m, i)), options });
    }
    for (let i = 0; i < x.mimus_material_count(m); i++) {
      const n = x.mimus_material_param_count(m, i);
      this.materials.push({
        name: this.str(x.mimus_material_name(m, i)), shader: this.str(x.mimus_material_shader(m, i)),
        params: Array.from(new Float32Array(x.memory.buffer, x.mimus_material_params(m, i), n)),
      });
    }
    for (let i = 0; i < x.mimus_user_count(m); i++)
      this.userData.push({ kind: x.mimus_user_kind(m, i), target: x.mimus_user_target(m, i), key: this.str(x.mimus_user_key(m, i)), value: this.str(x.mimus_user_value(m, i)) });
    const buf = x.memory.buffer;
    for (let i = 0; i < x.mimus_mesh_count(m); i++) {
      const vc = x.mimus_mesh_vertex_count(m, i);
      const ic = x.mimus_mesh_index_count(m, i);
      const mc = x.mimus_mesh_mask_count(m, i);
      this.meshes.push({
        name: this.str(x.mimus_mesh_name(m, i)),
        vertexCount: vc,
        indexCount: ic,
        texture: x.mimus_mesh_texture(m, i),
        blend: x.mimus_mesh_blend(m, i),
        maskInverted: (x.mimus_mesh_flags(m, i) & 1) !== 0,
        cull: (x.mimus_mesh_flags(m, i) & 2) !== 0,
        material: x.mimus_mesh_material(m, i),
        masks: Array.from(new Uint32Array(buf, x.mimus_mesh_masks(m, i), mc)),
        multiply: rgba(x.mimus_mesh_multiply_color(m, i)),
        screen: rgba(x.mimus_mesh_screen_color(m, i)),
        uvs: new Float32Array(buf, x.mimus_mesh_uvs(m, i), vc * 2).slice(),
        indices: new Uint16Array(buf, x.mimus_mesh_indices(m, i), ic).slice(),
      });
      this.posPtr.push(x.mimus_mesh_positions(m, i));
    }
    this.dirty = new Uint8Array(this.meshes.length).fill(1);
  }

  private str(p: Ptr): string {
    const bytes = new Uint8Array(this.x.memory.buffer);
    let e = p;
    while (bytes[e]) e++;
    return new TextDecoder().decode(bytes.subarray(p, e));
  }

  findParam(name: string): number { return this.paramIndex.get(name) ?? -1; }
  findGroup(name: string): number { return this.groupIndex.get(name) ?? -1; }

  getParam(i: number): number {
    return new Float32Array(this.x.memory.buffer, this.paramPtr, this.params.length)[i];
  }

  /** 按序号或名字设置参数；名字不存在时什么都不做。 */
  setParam(which: number | string, value: number): void {
    const i = typeof which === 'number' ? which : this.findParam(which);
    if (i < 0 || i >= this.params.length) return;
    new Float32Array(this.x.memory.buffer, this.paramPtr, this.params.length)[i] = value;
  }

  setGroupOpacity(which: number | string, value: number): void {
    const i = typeof which === 'number' ? which : this.findGroup(which);
    if (i < 0 || i >= this.groups.length) return;
    new Float32Array(this.x.memory.buffer, this.groupPtr, this.groups.length)[i] = value;
  }

  /**
   * 推进自动行为和物理（眨眼、呼吸、跟随、口型、头发）。dt：距上一帧的秒数。
   * 每帧的顺序： setParam… → advance(dt) → update() → 绘制。
   */
  advance(dt: number): void { this.x.mimus_advance(this.m, dt); }
  /** 开关各项自动行为，例如 AUTO_PHYSICS | AUTO_BLINK */
  setAuto(flags: number): void { this.x.mimus_set_auto(this.m, flags); }
  /** 看向哪里：-1..1，x 右为正，y 下为正 */
  setLook(x: number, y: number): void { this.x.mimus_set_look(this.m, x, y); }
  /** 没有语音时，按说话的节奏自动开合嘴 */
  setTalking(on: boolean): void { this.x.mimus_set_talking(this.m, on ? 1 : 0); }
  /** 有语音时直接给音量 0..1；传负数表示不用音量 */
  setMouth(level: number): void { this.x.mimus_set_mouth(this.m, level); }
  /** 横向的风，正 = 吹向画面右 */
  setWind(x: number): void { this.x.mimus_set_wind(this.m, x); }
  seed(n: number): void { this.x.mimus_seed(this.m, n >>> 0); }

  // —— 动作 ——（时间由 advance 推进）
  findMotion(name: string): number { return this.motions.findIndex((mo) => mo.name === name); }
  private motionId(motion: number | string): number { return typeof motion === 'string' ? this.findMotion(motion) : motion; }
  /** 在某一层播放动作。当前动作的优先级更高或相同时会被拒绝，返回 false。 */
  playMotion(motion: number | string, layer = 0, priority = PRIORITY_NORMAL): boolean {
    return !!this.x.mimus_motion_play(this.m, layer, this.motionId(motion), priority);
  }
  /** 不打断当前动作，等它播完再接上 */
  queueMotion(motion: number | string, layer = 0, priority = PRIORITY_NORMAL): boolean {
    return !!this.x.mimus_motion_queue(this.m, layer, this.motionId(motion), priority);
  }
  /** 这一层空下来时自动循环的动作；传 -1 取消 */
  setIdleMotion(motion: number | string, layer = 0): void { this.x.mimus_motion_set_idle(this.m, layer, this.motionId(motion)); }
  /** 停掉这一层的当前动作；fade 秒内淡出，不传 = 用动作自己的 */
  stopMotion(layer = 0, fade = -1): void { this.x.mimus_motion_stop(this.m, layer, fade); }
  setLayerWeight(layer: number, weight: number): void { this.x.mimus_motion_set_weight(this.m, layer, weight); }
  setLayerSpeed(layer: number, speed: number): void { this.x.mimus_motion_set_speed(this.m, layer, speed); }
  /** 这一层的当前动作，-1 = 没有 */
  currentMotion(layer = 0): number { return this.x.mimus_motion_current(this.m, layer); }
  motionTime(layer = 0): number { return this.x.mimus_motion_time(this.m, layer); }
  /** 上一次 advance 期间动作里触发的事件 */
  events(): MotionEvent[] {
    const out: MotionEvent[] = [];
    for (let i = 0; i < this.x.mimus_event_count(this.m); i++)
      out.push({
        name: this.str(this.x.mimus_event_name(this.m, i)),
        motion: this.motions[this.x.mimus_event_motion(this.m, i)]?.name ?? '',
        layer: this.x.mimus_event_layer(this.m, i),
      });
    return out;
  }
  /** 动作里“模型整体透明度”曲线的结果，画的时候乘上去 */
  get motionOpacity(): number { return this.x.mimus_model_opacity(this.m); }

  /** 如果这个模型是从模型包加载的：包里的全部文件（贴图、附带文件）。不是包则返回空。数据是拷贝出来的。 */
  packFiles(): PackFile[] {
    const x = this.x, out: PackFile[] = [];
    for (let i = 0; i < x.mimus_pack_count(this.dataPtr, this.dataSize); i++) {
      const p = x.mimus_pack_data(this.dataPtr, this.dataSize, i), n = x.mimus_pack_size(this.dataPtr, this.dataSize, i);
      out.push({
        kind: x.mimus_pack_kind(this.dataPtr, this.dataSize, i),
        name: this.str(x.mimus_pack_name(this.dataPtr, this.dataSize, i)),
        data: new Uint8Array(x.memory.buffer, p, n).slice(),
      });
    }
    return out;
  }
  /** 模型包里的贴图（按顺序），PNG 等原始文件内容 */
  packTextures(): Uint8Array[] { return this.packFiles().filter((f) => f.kind === PACK_TEXTURE).map((f) => f.data); }

  /** 画布上的点 (x, y) 点中了哪个点击区域；没点中返回 null。要在 update() 之后调用。 */
  hitTest(x: number, y: number): string | null {
    const i = this.x.mimus_hit_test(this.m, x, y);
    return i >= 0 ? this.hitAreas[i] : null;
  }
  /** 取自定义数据；没有返回 undefined。target 是对象的序号（模型本身填 0）。 */
  user(kind: number, target: number, key: string): string | undefined {
    return this.userData.find((u) => u.kind === kind && u.target === target && u.key === key)?.value;
  }

  // —— 姿势切换、元音口型 ——
  /** 把某一组姿势换成指定的选项（名字或序号；-1 或 null = 都不显示）。fade 不传 = 用模型里写的秒数。 */
  setPose(pose: number | string, option: number | string | null, fade = -1): void {
    const p = typeof pose === 'string' ? this.poses.findIndex((x) => x.name === pose) : pose;
    if (p < 0 || p >= this.poses.length) return;
    const o = option === null ? -1 : typeof option === 'string' ? this.poses[p].options.indexOf(option) : option;
    this.x.mimus_pose_set(this.m, p, o, fade);
  }
  currentPose(pose: number): number { return this.x.mimus_pose_current(this.m, pose); }
  /** 元音口型：0 不发音，1 あ 2 い 3 う 4 え 5 お；level 是 0..1 的强度 */
  setVowel(vowel: number, level = 1): void { this.x.mimus_set_vowel(this.m, vowel, level); }

  // —— 表情 ——
  /** 换表情：传名字或序号，-1 或 null = 回到没有表情。fade 不传 = 用表情自带的秒数。 */
  setExpression(expr: number | string | null, fade = -1): void {
    const i = expr === null ? -1 : typeof expr === 'string' ? this.expressions.indexOf(expr) : expr;
    this.x.mimus_expression_set(this.m, i, fade);
  }
  currentExpression(): number { return this.x.mimus_expression_current(this.m); }
  /** 合成了自动行为和物理之后、真正用来算形状的参数值（update 之后有效） */
  finalParam(i: number): number {
    return new Float32Array(this.x.memory.buffer, this.x.mimus_param_final(this.m), this.params.length)[i];
  }

  update(): void {
    const t = performance.now();
    this.x.mimus_update(this.m);
    this.lastUpdateMs = performance.now() - t;
    for (let i = 0; i < this.meshes.length; i++) {
      if (this.x.mimus_mesh_changed(this.m, i)) this.dirty[i] = 1;
    }
  }

  /** 直接指向 WASM 内存的视图，只在下一次内存增长前有效；用完即弃。 */
  positions(i: number): Float32Array {
    return new Float32Array(this.x.memory.buffer, this.posPtr[i], this.meshes[i].vertexCount * 2);
  }
  opacity(i: number): number { return this.x.mimus_mesh_opacity(this.m, i); }
  /** 这一帧的颜色，6 个数：乘色 r g b、屏幕色 r g b（会随参数变化）。视图用完即弃。 */
  color(i: number): Float32Array {
    return new Float32Array(this.x.memory.buffer, this.x.mimus_mesh_color(this.m, i), 6);
  }
  renderOrder(): Uint32Array {
    return new Uint32Array(this.x.memory.buffer, this.orderPtr, this.meshes.length);
  }
}

// —— WebGL 绘制 ——

const VS = `
attribute vec2 aPos;
attribute vec2 aUV;
uniform vec4 uXform;      // 画布像素 → 裁剪空间：xy 缩放，zw 平移
varying vec2 vUV;
varying vec2 vScreen;
void main() {
  vec2 p = aPos * uXform.xy + uXform.zw;
  vUV = aUV;
  vScreen = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}`;

// 贴图是预乘 alpha 的。乘色把颜色压暗，屏幕色把颜色提亮。
const FS = `
precision mediump float;
uniform sampler2D uTex;
uniform sampler2D uMask;
uniform vec4 uMultiply;
uniform vec4 uScreen;
uniform float uOpacity;
uniform float uMaskMode;   // 0 无遮罩，1 遮罩，2 反转遮罩
varying vec2 vUV;
varying vec2 vScreen;
void main() {
  vec4 c = texture2D(uTex, vUV);
  c.rgb *= uMultiply.rgb;
  c.rgb += uScreen.rgb * (c.a - c.rgb);
  c *= uOpacity;
  if (uMaskMode > 0.5) {
    float m = texture2D(uMask, vScreen).a;
    c *= uMaskMode > 1.5 ? 1.0 - m : m;
  }
  gl_FragColor = c;
}`;

// 自定义着色器：在取完贴图颜色之后、乘色之前插入一段宿主写的处理。
// 宿主提供函数体：vec4 mimusShade(vec4 c, vec2 uv, vec2 screen)，c 是预乘 alpha 的贴图颜色；
// 可以用 uParam[0..7]（材质里的那组数）和 uTime（秒）。
const customFS = (body: string) => FS
  .replace('varying vec2 vScreen;', 'varying vec2 vScreen;\nuniform float uParam[8];\nuniform float uTime;\n' + body)
  .replace('  c.rgb *= uMultiply.rgb;', '  c = mimusShade(c, vUV, vScreen);\n  c.rgb *= uMultiply.rgb;');

const FS_FLAT = `
precision mediump float;
uniform vec4 uColor;
void main() { gl_FragColor = uColor; }`;

interface MaskTarget { fbo: WebGLFramebuffer; tex: WebGLTexture; w: number; h: number; }

export interface DrawOptions {
  /** 模型在画布上的缩放（1 = 模型画布正好撑满较短的一边） */
  scale?: number;
  /** 偏移，单位是模型画布像素 */
  offsetX?: number;
  offsetY?: number;
  opacity?: number;
  wireframe?: boolean;
  /** 只画这一个网格（不透明、不带遮罩），用来单独检查图层 */
  solo?: number;
  /** 当前时间（秒），给自定义着色器的 uTime 用 */
  time?: number;
  /** 不画这些网格（按编号），用来检查被它们盖住的部分 */
  hidden?: ReadonlySet<number>;
}

export class MimusRenderer {
  /** 上一帧的绘制调用次数（含遮罩） */
  drawCalls = 0;

  private readonly gl: WebGLRenderingContext;
  private readonly prog: WebGLProgram;
  private readonly flat: WebGLProgram;
  private readonly u: Record<string, WebGLUniformLocation | null> = {};
  private readonly textures: WebGLTexture[] = [];
  private readonly posBuf: WebGLBuffer[] = [];
  private readonly uvBuf: WebGLBuffer[] = [];
  private readonly idxBuf: WebGLBuffer[] = [];
  private readonly lineBuf: WebGLBuffer[] = [];
  private readonly lineCount: number[] = [];
  private readonly maskKey: string[] = [];
  private readonly maskTargets = new Map<string, MaskTarget>();
  private readonly custom = new Map<string, { prog: WebGLProgram; u: Record<string, WebGLUniformLocation | null> }>();
  private xform: number[] = [1, 1, 0, 0];
  private time = 0;

  constructor(gl: WebGLRenderingContext, readonly model: MimusModel, images: TexImageSource[]) {
    this.gl = gl;
    this.prog = this.link(VS, FS);
    this.flat = this.link(VS, FS_FLAT);
    for (const n of ['uXform', 'uTex', 'uMask', 'uMultiply', 'uScreen', 'uOpacity', 'uMaskMode'])
      this.u[n] = gl.getUniformLocation(this.prog, n);
    this.u.fXform = gl.getUniformLocation(this.flat, 'uXform');
    this.u.fColor = gl.getUniformLocation(this.flat, 'uColor');

    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, 1);
    for (const img of images) {
      const t = gl.createTexture()!;
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      this.textures.push(t);
    }

    model.meshes.forEach((mesh, i) => {
      this.posBuf[i] = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, this.posBuf[i]);
      gl.bufferData(gl.ARRAY_BUFFER, mesh.vertexCount * 8, gl.DYNAMIC_DRAW);
      this.uvBuf[i] = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, this.uvBuf[i]);
      gl.bufferData(gl.ARRAY_BUFFER, mesh.uvs, gl.STATIC_DRAW);
      this.idxBuf[i] = gl.createBuffer()!;
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.idxBuf[i]);
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, mesh.indices, gl.STATIC_DRAW);
      // 网格线：每个三角形三条边
      const lines = new Uint16Array(mesh.indexCount * 2);
      for (let t = 0; t < mesh.indexCount; t += 3) {
        const a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        lines.set([a, b, b, c, c, a], t * 2);
      }
      this.lineBuf[i] = gl.createBuffer()!;
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.lineBuf[i]);
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, lines, gl.STATIC_DRAW);
      this.lineCount[i] = lines.length;
      // 遮罩列表相同的网格共用一张遮罩图
      this.maskKey[i] = mesh.masks.length ? mesh.masks.slice().sort((p, q) => p - q).join(',') : '';
    });
    model.dirty.fill(1);
  }

  private link(vs: string, fs: string): WebGLProgram {
    const gl = this.gl;
    const compile = (type: number, src: string) => {
      const s = gl.createShader(type)!;
      gl.shaderSource(s, src);
      gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error('Mimus2D 着色器: ' + gl.getShaderInfoLog(s));
      return s;
    };
    const p = gl.createProgram()!;
    gl.attachShader(p, compile(gl.VERTEX_SHADER, vs));
    gl.attachShader(p, compile(gl.FRAGMENT_SHADER, fs));
    gl.bindAttribLocation(p, 0, 'aPos');
    gl.bindAttribLocation(p, 1, 'aUV');
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error('Mimus2D 着色器: ' + gl.getProgramInfoLog(p));
    return p;
  }

  private maskTarget(key: string, w: number, h: number): MaskTarget {
    const gl = this.gl;
    let t = this.maskTargets.get(key);
    if (t && (t.w !== w || t.h !== h)) {
      gl.deleteFramebuffer(t.fbo);
      gl.deleteTexture(t.tex);
      t = undefined;
    }
    if (!t) {
      const tex = gl.createTexture()!;
      gl.bindTexture(gl.TEXTURE_2D, tex);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      const fbo = gl.createFramebuffer()!;
      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
      gl.bindTexture(gl.TEXTURE_2D, null);   // 不能留在采样口上，否则画它的时候会形成读写回路
      t = { fbo, tex, w, h };
      this.maskTargets.set(key, t);
    }
    return t;
  }

  private bindMesh(i: number): void {
    const gl = this.gl;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.posBuf[i]);
    if (this.model.dirty[i]) {
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, this.model.positions(i));
      this.model.dirty[i] = 0;
    }
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.uvBuf[i]);
    gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 0, 0);
  }

  /**
   * 登记一个自定义着色器。name 对应模型材质里的着色器名；body 是一段 GLSL，必须定义
   * `vec4 mimusShade(vec4 c, vec2 uv, vec2 screen)`。没有登记的着色器名按普通画法画。
   */
  registerShader(name: string, body: string): void {
    const gl = this.gl;
    const prog = this.link(VS, customFS(body));
    const u: Record<string, WebGLUniformLocation | null> = {};
    for (const n of ['uXform', 'uTex', 'uMask', 'uMultiply', 'uScreen', 'uOpacity', 'uMaskMode', 'uParam', 'uTime'])
      u[n] = gl.getUniformLocation(prog, n);
    this.custom.set(name, { prog, u });
  }

  private drawMesh(i: number, opacity: number, maskMode: number): void {
    const gl = this.gl;
    const mesh = this.model.meshes[i];
    const mat = mesh.material >= 0 ? this.model.materials[mesh.material] : undefined;
    const cp = mat ? this.custom.get(mat.shader) : undefined;
    const u = cp ? cp.u : this.u;
    if (cp) {       // 这个网格用自定义着色器：临时换过去，画完换回来
      gl.useProgram(cp.prog);
      gl.uniform4fv(u.uXform, this.xform);
      gl.uniform1i(u.uTex, 0);
      gl.uniform1i(u.uMask, 1);
      const params = new Float32Array(8);
      params.set(mat!.params.slice(0, 8));
      gl.uniform1fv(u.uParam, params);
      gl.uniform1f(u.uTime, this.time);
    }
    this.bindMesh(i);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, this.textures[mesh.texture] ?? null);
    // 背面剔除：编译器把三角形整理成“在屏幕上（y 向下）顺时针”为正面，这里告诉 GL 顺时针是正面。
    // （用测试模型实际验证过：正常时显示，左右翻转后消失。）
    if (mesh.cull) { gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK); gl.frontFace(gl.CW); } else gl.disable(gl.CULL_FACE);
    const col = this.model.color(i);
    gl.uniform4f(u.uMultiply, col[0], col[1], col[2], 1);
    gl.uniform4f(u.uScreen, col[3], col[4], col[5], 0);
    gl.uniform1f(u.uOpacity, opacity);
    gl.uniform1f(u.uMaskMode, maskMode);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.idxBuf[i]);
    gl.drawElements(gl.TRIANGLES, mesh.indexCount, gl.UNSIGNED_SHORT, 0);
    this.drawCalls++;
    if (cp) gl.useProgram(this.prog);
  }

  /** 把模型画到当前的默认帧缓冲。调用前请先 model.update()。 */
  draw(opt: DrawOptions = {}): void {
    const gl = this.gl;
    const model = this.model;
    const W = gl.drawingBufferWidth, H = gl.drawingBufferHeight;
    const fit = Math.min(W / model.width, H / model.height) * (opt.scale ?? 1);
    // 画布像素（y 向下）→ 裁剪空间（y 向上），模型居中
    const sx = (2 * fit) / W, sy = (-2 * fit) / H;
    const cx = model.width / 2 - (opt.offsetX ?? 0), cy = model.height / 2 - (opt.offsetY ?? 0);
    const xform = [sx, sy, -cx * sx, -cy * sy];
    this.xform = xform;
    this.time = opt.time ?? 0;
    const globalOpacity = opt.opacity ?? 1;
    const solo = opt.solo ?? -1;
    const order = solo >= 0 ? new Uint32Array([solo]) : model.renderOrder();
    this.drawCalls = 0;

    gl.useProgram(this.prog);
    gl.enableVertexAttribArray(0);
    gl.enableVertexAttribArray(1);
    gl.uniform4fv(this.u.uXform, xform);
    gl.uniform1i(this.u.uTex, 0);
    gl.uniform1i(this.u.uMask, 1);
    gl.disable(gl.DEPTH_TEST);
    gl.disable(gl.CULL_FACE);
    gl.enable(gl.BLEND);

    // 第一遍：每组不同的遮罩列表画一张遮罩图（只取 alpha）
    // 先把遮罩采样口清空，避免“一边读一边写同一张图”
    gl.activeTexture(gl.TEXTURE1);
    gl.bindTexture(gl.TEXTURE_2D, null);
    const used = new Set<string>();
    for (let k = 0; k < order.length; k++) {
      const i = order[k];
      const key = this.maskKey[i];
      if (solo >= 0 || !key || used.has(key) || model.opacity(i) <= 0) continue;
      used.add(key);
      const t = this.maskTarget(key, W, H);
      gl.bindFramebuffer(gl.FRAMEBUFFER, t.fbo);
      gl.viewport(0, 0, W, H);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      for (const mi of model.meshes[i].masks) this.drawMesh(mi, model.opacity(mi) > 0 ? 1 : 0, 0);
    }

    // 第二遍：按顺序画到屏幕
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, W, H);
    for (let k = 0; k < order.length; k++) {
      const i = order[k];
      const o = solo >= 0 ? 1 : model.opacity(i) * globalOpacity;
      if (o <= 0 || (solo < 0 && opt.hidden?.has(i))) continue;
      const mesh = model.meshes[i];
      if (mesh.blend === BLEND_ADD) gl.blendFuncSeparate(gl.ONE, gl.ONE, gl.ZERO, gl.ONE);
      else if (mesh.blend === BLEND_MULTIPLY) gl.blendFuncSeparate(gl.DST_COLOR, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
      else gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      let maskMode = 0;
      const key = solo >= 0 ? '' : this.maskKey[i];
      if (key) {
        gl.activeTexture(gl.TEXTURE1);
        gl.bindTexture(gl.TEXTURE_2D, this.maskTargets.get(key)!.tex);
        maskMode = mesh.maskInverted ? 2 : 1;
      }
      this.drawMesh(i, o, maskMode);
    }

    if (opt.wireframe) {
      gl.useProgram(this.flat);
      gl.uniform4fv(this.u.fXform, xform);
      gl.uniform4f(this.u.fColor, 0.0, 0.55, 0.5, 0.55);
      gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
      for (let k = 0; k < order.length; k++) {
        const i = order[k];
        if (solo < 0 && model.opacity(i) <= 0) continue;
        this.bindMesh(i);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.lineBuf[i]);
        gl.drawElements(gl.LINES, this.lineCount[i], gl.UNSIGNED_SHORT, 0);
      }
    }
  }

  /** 释放所有显卡资源 */
  dispose(): void {
    const gl = this.gl;
    [...this.posBuf, ...this.uvBuf, ...this.idxBuf, ...this.lineBuf].forEach((b) => gl.deleteBuffer(b));
    this.textures.forEach((t) => gl.deleteTexture(t));
    this.maskTargets.forEach((t) => { gl.deleteFramebuffer(t.fbo); gl.deleteTexture(t.tex); });
    this.maskTargets.clear();
    gl.deleteProgram(this.prog);
    gl.deleteProgram(this.flat);
  }
}
