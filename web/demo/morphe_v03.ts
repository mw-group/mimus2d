// Morphe v03 测试页：v03 和 v02 两个版本 × 半身 / 全身，共四个模型，可以随时切换对比。
// 资源由 web/build_morphe_v03.py 内嵌。
import { AUTO_ALL, AUTO_BLINK, AUTO_LIP, AUTO_PHYSICS, MimusCore, MimusModel, MimusRenderer, PRIORITY_FORCE, PRIORITY_NORMAL } from '../src/mimus2d';
import { FpsMeter, ease } from '../src/motion';
import { TextLipSync } from '../src/lipsync';
import { MorpheDriver } from './morphe_driver_v03';

interface Asset {
  key: string;        // bust / full
  version: string;    // v03 / v02
  title: string;
  pack?: string;      // 封装后的模型包（模型 + 图集），base64
  model?: string;     // 或者：封装后的模型，base64
  texture?: string;   //       封装后的图集，base64
  info: { faceWidth: number; head: [number, number]; layers: Record<string, string> };
}
declare const MIMUS_WASM_B64: string;
declare const MORPHE_ASSETS: Asset[];
declare const MORPHE_LABELS: Record<string, string>;

const GROUPS: [string, (n: string) => boolean][] = [
  ['身体', (n) => ['BodyX', 'BodyZ', 'Breath', 'Phones'].includes(n)],
  ['颜色（随参数变化）', (n) => ['Flush', 'Pale', 'Shade'].includes(n)],
  ['头', (n) => n.startsWith('Head')],
  ['眼睛、眉毛、嘴', (n) => /^(Eye|Brow|Mouth)/.test(n)],
  ['刘海、鬓发、呆毛（会叠加物理）', (n) => /^(Fringe|HairSide|Curl)/.test(n)],
  ['后发、长发（会叠加物理）', (n) => /^(HairBack|HairLong)/.test(n)],
  ['左臂（画面左）', (n) => /^(Arm|Elbow|Wrist)L$/.test(n)],
  ['右臂（画面右）', (n) => /^(Arm|Elbow|Wrist)R$/.test(n)],
  ['左腿（画面左）', (n) => /^(Thigh|Knee|Ankle|Foot|Lift)L$/.test(n)],
  ['右腿（画面右）', (n) => /^(Thigh|Knee|Ankle|Foot|Lift)R$/.test(n)],
];
const JOINTS = ['Arm', 'Elbow', 'Wrist', 'Thigh', 'Knee', 'Ankle', 'Foot'];

interface View { name: string; scale: number; x: number; y: number; /** 画到画布以外（默认只画 Codex 约定的取景范围） */ beyond?: boolean; }
interface Loaded {
  asset: Asset; model: MimusModel; renderer: MimusRenderer; driver: MorpheDriver; views: View[];
  sliders: HTMLInputElement[]; readouts: HTMLElement[]; panel: HTMLElement; hasLimbs: boolean;
}

function bytes(b64: string): Uint8Array {
  const s = atob(b64);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

async function main(): Promise<void> {
  const canvas = document.getElementById('stage') as HTMLCanvasElement;
  const testMode = new URLSearchParams(location.search).has('test');
  const gl = canvas.getContext('webgl', { premultipliedAlpha: true, alpha: true, antialias: true, preserveDrawingBuffer: testMode });
  if (!gl) throw new Error('这个浏览器不支持 WebGL');
  const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;
  const core = await MimusCore.load(bytes(MIMUS_WASM_B64));

  const modeIds = ['idle', 'follow', 'turn', 'blink', 'talk', 'hair', 'joints', 'move'] as const;
  type ModeId = typeof modeIds[number];
  const mode = Object.fromEntries(modeIds.map((id) => [id, $<HTMLInputElement>(id)])) as Record<ModeId, HTMLInputElement>;
  const stopAuto = () => { for (const id of modeIds) mode[id].checked = false; };
  const params = $('params');

  // —— 载入两个模型 ——
  const loaded: Loaded[] = [];
  for (const asset of MORPHE_ASSETS) {
    const model = core.createModel(bytes(asset.pack ?? asset.model!));
    $('stats').textContent = `正在加载 ${asset.version} ${asset.title}…`;
    await new Promise((r) => setTimeout(r, 0));
    const pngBytes = asset.pack ? model.packTextures()[0] : core.unsealTexture(bytes(asset.texture!));
    const png = new Blob([pngBytes as BlobPart], { type: 'image/png' });
    const url = URL.createObjectURL(png);
    const img = new Image();
    img.src = url;
    await img.decode();
    URL.revokeObjectURL(url);
    const renderer = new MimusRenderer(gl, model, [img]);
    // 自定义着色器的例子：一道斜着扫过去的高光。模型的材质里写了着色器名 sweep 和三个数（密度、速度、亮度）
    renderer.registerShader('sweep', `
      vec4 mimusShade(vec4 c, vec2 uv, vec2 screen) {
        float d = fract((screen.x + screen.y) * uParam[0] - uTime * uParam[1]);
        float band = smoothstep(0.0, 0.035, d) * smoothstep(0.07, 0.035, d);
        c.rgb += c.a * band * uParam[2];
        return c;
      }`);
    const [hx, hy] = asset.info.head, fw = asset.info.faceWidth;
    const hasLimbs = model.findParam('KneeL') >= 0;
    const fit = model.height / (fw * 2.3);          // 脸占画面高度的四成多
    const views: View[] = hasLimbs
      ? [{ name: '全身', scale: 1.08, x: model.width / 2, y: model.height / 2 },
         { name: '半身', scale: fit * 0.5, x: hx, y: hy + fw * 0.7 },
         { name: '脸部', scale: fit, x: hx, y: hy }]
      : [{ name: '半身', scale: 1.0, x: model.width / 2, y: model.height / 2 },
         { name: '脸部', scale: fit, x: hx, y: hy },
         { name: '头发根部', scale: fit * 1.15, x: hx, y: hy - fw * 0.42 },
         { name: '发梢（含画布以下）', scale: 0.8, x: model.width / 2, y: model.height / 2 + fw * 0.42, beyond: true }];

    const panel = document.createElement('div');
    const sliders: HTMLInputElement[] = [], readouts: HTMLElement[] = [];
    GROUPS.forEach(([title, test], gi) => {
      if (!model.params.some((p) => test(p.name))) return;
      const box = document.createElement('details');
      box.open = gi === 2 || gi === 3;
      const sum = document.createElement('summary');
      sum.textContent = title;
      box.append(sum);
      model.params.forEach((p, i) => {
        if (!test(p.name)) return;
        const row = document.createElement('label');
        row.className = 'row';
        const name = document.createElement('span');
        name.className = 'name';
        name.textContent = MORPHE_LABELS[p.name] ?? p.name;
        name.title = p.name;
        const input = document.createElement('input');
        input.type = 'range';
        input.min = String(p.min);
        input.max = String(p.max);
        input.step = String((p.max - p.min) / 400);
        input.value = String(p.def);
        input.addEventListener('input', stopAuto);
        const val = document.createElement('span');
        val.className = 'val';
        row.append(name, input, val);
        box.append(row);
        sliders[i] = input;
        readouts[i] = val;
      });
      panel.append(box);
    });
    // 同一种模型（半身或全身）的两个版本共用一个演出脚本：切换版本时动作接着走，方便对比
    const twin = loaded.find((l) => l.asset.key === asset.key);
    loaded.push({ asset, model, renderer, driver: twin ? twin.driver : new MorpheDriver(), views, sliders, readouts, panel, hasLimbs });
  }

  const modelSel = $<HTMLSelectElement>('model');
  const viewSel = $<HTMLSelectElement>('view');
  const layerSel = $<HTMLSelectElement>('layer');
  const wire = $<HTMLInputElement>('wire');
  const stats = $('stats'), fpsBox = $('fps'), note = $('testnote');
  const versionSel = $<HTMLSelectElement>('version');
  const hidePin = $<HTMLInputElement>('hidepin');
  const versions = [...new Set(loaded.map((l) => l.asset.version))];
  const kinds = [...new Set(loaded.map((l) => l.asset.key))];
  versions.forEach((v) => versionSel.append(new Option(v, v)));
  kinds.forEach((k) => modelSel.append(new Option(loaded.find((l) => l.asset.key === k)!.asset.title, k)));
  let cur = loaded[0];
  let testClock = 0;
  const motionBox = $('motionbox'), motionBtns = $('motions'), exprSel = $<HTMLSelectElement>('expr'), force = $<HTMLInputElement>('force');
  const GESTURE_LAYER = 1;      // 小动作放在第 1 层，第 0 层留给以后的待机动作
  let eventNote = '', eventUntil = 0, clock = 0;
  const lip = new TextLipSync();
  // 性能测试：按一下跑 10 秒，记下每一帧的间隔、核心计算和提交绘制各花了多久，结束后给出一段可以复制的结果
  const benchBtn = document.getElementById('bench') as HTMLButtonElement | null;
  const benchOut = document.getElementById('benchout');
  const BENCH_SECONDS = 10;
  let bench: { gap: number[]; core: number[]; draw: number[]; upload: number; time: number } | null = null;
  let tCore = 0, tDraw = 0, uploaded = 0;
  let skipDraw = false;       // 测试时快进用：只算不画
  const pct = (a: number[], q: number) => a.length ? [...a].sort((x, y) => x - y)[Math.min(a.length - 1, Math.floor(a.length * q))] : 0;
  const avg = (a: number[]) => a.reduce((x, y) => x + y, 0) / Math.max(a.length, 1);
  function benchReport(): string {
    const b = bench!;
    const verts = cur.model.meshes.reduce((n, m) => n + m.vertexCount, 0);
    const info = (gl!.getExtension('WEBGL_debug_renderer_info') as { UNMASKED_RENDERER_WEBGL: number } | null);
    return [
      `Mimus2D 性能测试 · ${cur.asset.version} ${cur.asset.title} · 核心 ${core.version}`,
      `模型：${cur.model.meshes.length} 个网格，${verts} 个顶点；画布 ${canvas.width}×${canvas.height}（像素比 ${(window.devicePixelRatio || 1).toFixed(2)}）`,
      `帧率：平均 ${(1000 / avg(b.gap)).toFixed(1)} FPS；最慢的 1% 帧 ${pct(b.gap, 0.99).toFixed(1)} 毫秒；最慢一帧 ${Math.max(...b.gap).toFixed(1)} 毫秒（共 ${b.gap.length} 帧）`,
      `核心计算：平均 ${avg(b.core).toFixed(3)} 毫秒；最慢的 1% ${pct(b.core, 0.99).toFixed(3)} 毫秒`,
      `提交绘制：平均 ${avg(b.draw).toFixed(3)} 毫秒；最慢的 1% ${pct(b.draw, 0.99).toFixed(3)} 毫秒；每帧 ${cur.renderer.drawCalls} 次绘制，上传 ${Math.round(b.upload / b.gap.length)} 个顶点`,
      `显卡：${info ? gl!.getParameter(info.UNMASKED_RENDERER_WEBGL) : '（浏览器不提供）'}`,
      `浏览器：${navigator.userAgent}`,
    ].join('\n');
  }
  benchBtn?.addEventListener('click', () => {
    if (bench) return;
    const idle = document.getElementById('idle') as HTMLInputElement | null;
    if (idle && !idle.checked) { idle.checked = true; idle.dispatchEvent(new Event('change')); }
    bench = { gap: [], core: [], draw: [], upload: 0, time: 0 };
    benchBtn.disabled = true;
    if (benchOut) benchOut.textContent = `正在测试，请保持这个页面在前台 ${BENCH_SECONDS} 秒…`;
  });
  const sayBox = $<HTMLInputElement>('saytext'), sayOut = $('sayout');
  $('say').addEventListener('click', () => { lip.start(sayBox.value, 8); });
  let testView: View | null = null;      // 自动检查时用来对准某一处放大

  function selectModel(): void {
    const prev = cur;
    const keepView = viewSel.value, keepLayer = layerSel.selectedOptions[0]?.dataset.id;
    cur = loaded.find((l) => l.asset.version === versionSel.value && l.asset.key === modelSel.value) ?? loaded[0];
    if (prev !== cur && prev.asset.key === cur.asset.key) {
      // 只换了版本：滑块的值、视角、单层检查的图层都带过去
      cur.model.params.forEach((p, i) => {
        const j = prev.model.findParam(p.name);
        if (j >= 0) cur.sliders[i].value = prev.sliders[j].value;
      });
    }
    $('title').textContent = `Morphe ${cur.asset.version}`;
    params.replaceChildren(cur.panel);
    viewSel.replaceChildren(...cur.views.map((v, k) => new Option(v.name, String(k))));
    if (prev.asset.key === cur.asset.key && keepView) viewSel.value = keepView;
    layerSel.replaceChildren(new Option('全部图层', '-1'),
      ...cur.model.meshes.map((m, k) => {
        const o = new Option(`${m.name}.png　${cur.asset.info.layers[m.name] ?? ''}`, String(k));
        o.dataset.id = m.name;
        if (m.name === keepLayer && prev.asset.key === cur.asset.key) o.selected = true;
        return o;
      }));
    // 动作按钮和表情列表
    motionBox.hidden = cur.model.motions.length === 0 && cur.model.expressions.length === 0;
    motionBtns.replaceChildren(...cur.model.motions.map((mo, k) => {
      const b = document.createElement('button');
      b.type = 'button';
      b.textContent = `${MORPHE_LABELS['motion:' + mo.name] ?? mo.name} ${mo.duration.toFixed(1)}s`;
      b.addEventListener('click', () => {
        const ok = cur.model.playMotion(k, GESTURE_LAYER, force.checked ? PRIORITY_FORCE : PRIORITY_NORMAL);
        if (!ok) { eventNote = '被拒绝：上一个动作还没播完'; eventUntil = clock + 1.2; }
      });
      return b;
    }));
    exprSel.replaceChildren(new Option('无', '-1'),
      ...cur.model.expressions.map((e, k) => new Option(MORPHE_LABELS['expr:' + e] ?? e, String(k))));
    exprSel.value = String(prev.asset.key === cur.asset.key ? prev.model.currentExpression() : -1);
    cur.model.setExpression(Number(exprSel.value));
    for (const id of ['joints', 'move'] as const) {
      mode[id].disabled = !cur.hasLimbs;
      if (!cur.hasLimbs) mode[id].checked = false;
      mode[id].parentElement!.classList.toggle('off', !cur.hasLimbs);
    }
    cur.model.dirty.fill(1);
  }
  modelSel.addEventListener('change', selectModel);
  versionSel.addEventListener('change', selectModel);
  exprSel.addEventListener('change', () => cur.model.setExpression(Number(exprSel.value)));
  // 按 V 键在两个版本之间来回切，动作不中断
  window.addEventListener('keydown', (e) => {
    if (e.key.toLowerCase() !== 'v' || e.metaKey || e.ctrlKey || e.altKey) return;
    versionSel.selectedIndex = (versionSel.selectedIndex + 1) % versionSel.options.length;
    selectModel();
  });
  selectModel();

  const setDefaults = () => cur.model.params.forEach((p, i) => (cur.sliders[i].value = String(p.def)));
  $('reset').addEventListener('click', () => { stopAuto(); cur.driver.reset(); setDefaults(); layerSel.value = '-1'; });
  layerSel.addEventListener('change', () => { if (layerSel.value !== '-1') { stopAuto(); cur.driver.reset(); setDefaults(); } });
  for (const id of modeIds) mode[id].addEventListener('change', () => { testClock = 0; });

  // —— 指针位置（相对头部，-1..1）——
  let view = cur.views[0];
  let px = 0, py = 0;
  window.addEventListener('pointermove', (e) => {
    const r = canvas.getBoundingClientRect();
    const m = cur.model;
    const fit = Math.min(r.width / m.width, r.height / m.height) * view.scale;
    const mx = view.x + (e.clientX - r.left - r.width / 2) / fit;
    const my = view.y + (e.clientY - r.top - r.height / 2) / fit;
    const reach = cur.asset.info.faceWidth * 1.6;
    px = (mx - cur.asset.info.head[0]) / reach;
    py = (my - cur.asset.info.head[1]) / reach;
  });

  // 点一下角色：问核心点中了哪个区域，并做出反应
  const REACT: Record<string, string> = { head: 'nod', body: 'startle', hairpin: 'tilt' };
  const AREA: Record<string, string> = { head: '头', body: '身体', hairpin: '发夹' };
  canvas.addEventListener('pointerdown', (e) => {
    const r = canvas.getBoundingClientRect();
    const m = cur.model;
    const fit = Math.min(r.width / m.width, r.height / m.height) * view.scale;
    const hit = m.hitTest(view.x + (e.clientX - r.left - r.width / 2) / fit, view.y + (e.clientY - r.top - r.height / 2) / fit);
    if (!hit) return;
    const played = REACT[hit] ? m.playMotion(REACT[hit], GESTURE_LAYER, PRIORITY_NORMAL) : false;
    eventNote = `点中：${AREA[hit] ?? hit}` + (played ? '' : '（上一个动作还没播完）');
    eventUntil = clock + 1.5;
  });

  // 一段“慢慢过去、停一下、慢慢回来”的曲线：u 在 0..1
  const there = (u: number) => (u < 0.3 ? ease(u / 0.3) : u < 0.7 ? 1 : 1 - ease((u - 0.7) / 0.3));

  let smoothMs = 0;
  const meter = new FpsMeter();
  function frame(dt: number): void {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    const { model, driver, sliders, readouts } = cur;
    const on = (id: ModeId) => mode[id].checked;
    const solo = Number(layerSel.value);
    const auto = solo < 0 && modeIds.some(on);
    testClock += dt;
    const t = testClock;
    let message = '';

    if (auto) {
      const bi = model.findParam('Breath');
      const stage = driver.update(dt, {
        idle: on('idle'), follow: on('follow'), talk: on('talk'), move: on('move'),
        px, py, breath: bi >= 0 ? model.finalParam(bi) : 0,
      });
      const v: Record<string, number> = { ...stage.params };
      let lookX = stage.lookX, lookY = stage.lookY;
      let flags = AUTO_ALL;

      if (on('turn')) {
        // 转头测试：右、左、上、下各停一下，然后慢慢画一个圈
        const u = (t % 14) / 14, seg = Math.floor(u * 7), f = (u * 7) % 1;
        const dirs: [number, number, string][] = [[1, 0, '向右'], [-1, 0, '向左'], [0, -1, '向上'], [0, 1, '向下'], [1, 1, '右下'], [-1, -1, '左上']];
        if (seg < 6) { lookX = dirs[seg][0] * there(f); lookY = dirs[seg][1] * there(f); message = '转头：' + dirs[seg][2]; }
        else { lookX = Math.sin(f * Math.PI * 2); lookY = -Math.cos(f * Math.PI * 2) * Math.sin(f * Math.PI); message = '转头：画圈'; }
      }
      if (on('blink')) {
        // 眨眼测试：关掉自动眨眼，按顺序做 双眼快眨、左眼、右眼、慢慢闭上再睁开
        flags &= ~AUTO_BLINK;
        const u = (t % 8) / 8, seg = Math.floor(u * 4), f = (u * 4) % 1;
        const quick = f < 0.5 ? 1 - there(f / 0.5 * 0.999) : 1;
        const slow = 1 - there(f);
        const names = ['双眼快眨', '左眼（画面左）', '右眼（画面右）', '慢慢闭上再睁开'];
        v.EyeOpenL = seg === 0 ? quick : seg === 1 ? quick : seg === 3 ? slow : 1;
        v.EyeOpenR = seg === 0 ? quick : seg === 2 ? quick : seg === 3 ? slow : 1;
        message = (message ? message + '；' : '') + '眨眼：' + names[seg];
      }
      if (on('hair')) {
        // 头发物理测试：快速左右甩 1.2 秒，然后完全不动 3 秒，看头发怎么停下来
        const u = t % 4.2;
        const shake = u < 1.2 ? Math.sin(u * Math.PI * 2 * 1.7) * Math.sin((u / 1.2) * Math.PI) ** 0.5 : 0;
        v.HeadX = (v.HeadX ?? 0) + 0.75 * shake;
        v.BodyX = (v.BodyX ?? 0) + 0.4 * shake;
        message = (message ? message + '；' : '') + (u < 1.2 ? '头发：正在甩动' : `头发：已停止 ${(u - 1.2).toFixed(1)} 秒`);
      }
      if (on('joints') && cur.hasLimbs) {
        // 关节测试：一个关节一个关节地从最小转到最大再回来
        const names = JOINTS.flatMap((j) => [j + 'L', j + 'R']);
        const k = Math.floor(t / 2.4) % names.length, f = (t / 2.4) % 1;
        const p = model.params[model.findParam(names[k])];
        if (p) {
          const s = Math.sin(f * Math.PI * 2);
          v[names[k]] = s > 0 ? p.def + (p.max - p.def) * s : p.def + (p.def - p.min) * s;
          message = (message ? message + '；' : '') + '关节：' + (MORPHE_LABELS[names[k]] ?? names[k]);
        }
      }

      model.params.forEach((p, i) => model.setParam(i, p.name in v ? v[p.name] : p.def));
      model.setAuto(flags);
      model.setLook(lookX, lookY);
      model.setTalking(on('talk'));
      model.setWind(stage.wind);
    } else {
      model.params.forEach((_, i) => model.setParam(i, Number(sliders[i].value)));
      model.setAuto(solo < 0 ? AUTO_PHYSICS | AUTO_LIP : 0);    // 手动调参时也保留口型，按文字说话才有效
      model.setLook(0, 0);
      model.setTalking(false);
      model.setWind(0);
    }
    clock += dt;
    // 按文字说话：一个字一个字往前走，每个字对应一个元音
    if (lip.speaking) {
      lip.update(dt, model);
      sayOut.textContent = Array.from(sayBox.value).slice(0, lip.index).join('');
      if (!lip.speaking) model.setVowel(0, 0);
    }
    // 发夹：有姿势切换数据的模型用它来戴上、摘下（淡入淡出）；没有的旧模型直接不画
    if (model.poses.length) model.setPose('hairpin', hidePin.checked ? null : 'hairpin');
    tCore = performance.now();
    model.advance(dt);
    tCore = performance.now() - tCore;
    for (const ev of model.events()) { eventNote = `事件：${ev.name}（动作 ${ev.motion}）`; eventUntil = clock + 1.5; }
    if (clock < eventUntil) message = (message ? message + '；' : '') + eventNote;
    const playing = model.currentMotion(GESTURE_LAYER);
    if (playing >= 0) message = (message ? message + '；' : '') + `动作：${model.motions[playing].name} ${model.motionTime(GESTURE_LAYER).toFixed(1)}s`;
    note.textContent = message;
    const tUpdate = performance.now();
    model.update();
    tCore += performance.now() - tUpdate;      // 只算核心的两次调用，不含页面自己更新文字的时间
    model.params.forEach((p, i) => {
      const val = auto ? model.finalParam(i) : Number(sliders[i].value);
      if (auto) sliders[i].value = String(val);
      readouts[i].textContent = val.toFixed(p.max - p.min > 5 ? 1 : 2);
    });

    gl!.clearColor(0, 0, 0, 0);
    gl!.clear(gl!.COLOR_BUFFER_BIT);
    if (solo >= 0) {
      const pos = model.positions(solo);
      let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
      for (let k = 0; k < pos.length; k += 2) {
        x0 = Math.min(x0, pos[k]); x1 = Math.max(x1, pos[k]);
        y0 = Math.min(y0, pos[k + 1]); y1 = Math.max(y1, pos[k + 1]);
      }
      const aspect = canvas.width / canvas.height;
      const need = Math.max((x1 - x0) / Math.min(1, aspect), (y1 - y0) * Math.max(1, aspect) / aspect, 40) * 1.2;
      view = { name: '', scale: Math.min(model.height / need, 14), x: (x0 + x1) / 2, y: (y0 + y1) / 2, beyond: true };
    } else {
      view = cur.views[Number(viewSel.value)] ?? cur.views[0];
    }
    if (testView) view = testView;
    // 只画模型画布以内：v03 半身的后发和长发发梢画到了画布以下，正式取景仍是原来的 2048×2048
    if (!view.beyond) {
      const fit = Math.min(canvas.width / model.width, canvas.height / model.height) * view.scale;
      const left = Math.round(canvas.width / 2 - view.x * fit), top = Math.round(canvas.height / 2 - view.y * fit);
      const sw = Math.round(model.width * fit), sh = Math.round(model.height * fit);
      gl!.enable(gl!.SCISSOR_TEST);
      gl!.scissor(left, canvas.height - top - sh, sw, sh);
    }
    uploaded = 0;
    if (bench) model.meshes.forEach((mm, k) => { if (model.dirty[k]) uploaded += mm.vertexCount; });
    tDraw = performance.now();
    if (!skipDraw) cur.renderer.draw({
      scale: view.scale, offsetX: model.width / 2 - view.x, offsetY: model.height / 2 - view.y,
      wireframe: wire.checked, solo: solo >= 0 ? solo : undefined,
      time: clock,
      hidden: hidePin.checked && !model.poses.length ? new Set(model.meshes.map((m, k) => (m.name === 'hairpin_star' ? k : -1)).filter((k) => k >= 0)) : undefined,
    });
    gl!.disable(gl!.SCISSOR_TEST);
    tDraw = performance.now() - tDraw;
    if (bench) {
      if (bench.time > 0.5) { bench.gap.push(dt * 1000); bench.core.push(tCore); bench.draw.push(tDraw); bench.upload += uploaded; }   // 头半秒不算
      bench.time += dt;
      if (bench.time >= BENCH_SECONDS + 0.5) {
        if (benchOut) benchOut.textContent = benchReport();
        bench = null;
        if (benchBtn) benchBtn.disabled = false;
      }
    }

    smoothMs += (model.lastUpdateMs - smoothMs) * 0.05;
    if (meter.tick(dt)) {
      fpsBox.innerHTML = `<b>${meter.fps.toFixed(0)}</b> FPS\n最慢一帧 ${meter.worstMs.toFixed(1)} 毫秒`;
      const verts = model.meshes.reduce((n, m) => n + m.vertexCount, 0);
      stats.textContent =
        `${cur.asset.version} ${cur.asset.title} · Mimus2D 核心 ${core.version} · ${model.meshes.length} 个网格 · ${verts} 个顶点 · ${model.params.length} 个参数\n` +
        `核心每帧 ${smoothMs.toFixed(3)} 毫秒 · 绘制 ${cur.renderer.drawCalls} 次`;
    }
  }

  if (testMode) {
    (window as unknown as Record<string, unknown>).mimusTest = {
      step: (n: number, dt: number) => { for (let i = 0; i < n; i++) frame(dt); },
      pointer: (x: number, y: number) => { px = x; py = y; },
      values: () => Object.fromEntries(cur.model.params.map((p, i) => [p.name, cur.model.finalParam(i)])),
      select: (version: string, kind: string) => { versionSel.value = version; modelSel.value = kind; selectModel(); },
      play: (name: string, forced = false) => cur.model.playMotion(name, GESTURE_LAYER, forced ? PRIORITY_FORCE : PRIORITY_NORMAL),
      expression: (name: string | null) => cur.model.setExpression(name),
      note: () => note.textContent,
      say: (text: string, cps = 8) => lip.start(text, cps),
      vowel: (v: number, level = 1) => cur.model.setVowel(v, level),
      hit: (x: number, y: number) => cur.model.hitTest(x, y),
      user: (key: string) => cur.model.user(0, 0, key),
      bench: () => { benchBtn?.click(); },
      // 快进：只算不画，最后补画一帧（等物理停稳时用，比一帧一帧画快得多）
      settle: (seconds: number) => { skipDraw = true; for (let t = 0; t < seconds; t += 0.1) frame(0.1); skipDraw = false; frame(1 / 60); },
      benchText: () => benchOut?.textContent ?? '',
      zoom: (x: number, y: number, scale: number) => { testView = scale > 0 ? { name: '', scale, x, y, beyond: true } : null; },
    };
    frame(1 / 60);
    return;
  }
  let last = performance.now();
  const loop = (now: number) => {
    frame((now - last) / 1000);
    last = now;
    requestAnimationFrame(loop);
  };
  requestAnimationFrame(loop);
}

main().catch((e) => {
  const el = document.getElementById('error')!;
  el.textContent = String(e && e.message ? e.message : e);
  el.hidden = false;
});
