// Morphe 接入测试页。资源由 web/build_morphe.py 内嵌。
import { AUTO_ALL, AUTO_PHYSICS, MimusCore, MimusRenderer } from '../src/mimus2d';
import { MorpheDriver } from './morphe_driver';
import { FpsMeter } from '../src/motion';

declare const MIMUS_WASM_B64: string;
declare const MIMUS_MODEL_B64: string;
declare const MIMUS_TEXTURE_B64: string;
declare const MORPHE_LABELS: Record<string, string>;
declare const MORPHE_LAYERS: Record<string, string>;

// 参数分组（按名字前缀或列表）
const GROUPS: [string, (n: string) => boolean][] = [
  ['身体', (n) => ['BodyX', 'BodyZ', 'Breath'].includes(n)],
  ['头', (n) => n.startsWith('Head')],
  ['眼睛、眉毛、嘴', (n) => /^(Eye|Brow|Mouth)/.test(n)],
  ['头发和耳机（会叠加物理）', (n) => /^(Hair|Fringe|Curl|Phones)/.test(n)],
  ['左臂（画面左）', (n) => /^(Arm|Elbow|Wrist)L$/.test(n)],
  ['右臂（画面右）', (n) => /^(Arm|Elbow|Wrist)R$/.test(n)],
  ['左腿（画面左）', (n) => /^(Thigh|Knee|Ankle|Foot|Lift)L$/.test(n)],
  ['右腿（画面右）', (n) => /^(Thigh|Knee|Ankle|Foot|Lift)R$/.test(n)],
];

// 视角：缩放倍数 + 画面中心对准模型上的哪一点
const VIEWS: Record<string, { scale: number; x: number; y: number }> = {
  full: { scale: 1.08, x: 1024, y: 1030 },
  half: { scale: 2.5, x: 1024, y: 560 },
  face: { scale: 4.8, x: 1024, y: 395 },
};
const HEAD = { x: 1024, y: 400 };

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

  const core = await MimusCore.load(bytes(MIMUS_WASM_B64));
  const model = core.createModel(bytes(MIMUS_MODEL_B64));
  // 贴图也是封装过的：由核心解开后再交给浏览器解码
  const png = new Blob([core.unsealTexture(bytes(MIMUS_TEXTURE_B64)) as BlobPart], { type: 'image/png' });
  const url = URL.createObjectURL(png);
  const img = new Image();
  img.src = url;
  await img.decode();
  URL.revokeObjectURL(url);
  const renderer = new MimusRenderer(gl, model, [img]);
  const driver = new MorpheDriver();

  const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;
  const mode = {
    idle: $<HTMLInputElement>('idle'), follow: $<HTMLInputElement>('follow'),
    talk: $<HTMLInputElement>('talk'), move: $<HTMLInputElement>('move'),
  };
  const wire = $<HTMLInputElement>('wire');
  const viewSel = $<HTMLSelectElement>('view');
  const layerSel = $<HTMLSelectElement>('layer');
  const stats = $('stats');

  // —— 参数滑块 ——
  const sliders: HTMLInputElement[] = [];
  const readouts: HTMLElement[] = [];
  const panel = $('params');
  const stopAuto = () => { for (const k of Object.values(mode)) k.checked = false; };
  GROUPS.forEach(([title, test], gi) => {
    const box = document.createElement('details');
    box.open = gi < 3;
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

  // —— 图层下拉 ——
  model.meshes.forEach((mesh, i) => {
    const opt = document.createElement('option');
    opt.value = String(i);
    opt.textContent = `${mesh.name}.png　${MORPHE_LAYERS[mesh.name] ?? ''}`;
    layerSel.append(opt);
  });

  const setDefaults = () => model.params.forEach((p, i) => (sliders[i].value = String(p.def)));
  $('reset').addEventListener('click', () => {
    stopAuto();
    driver.reset();
    setDefaults();
    layerSel.value = '-1';
  });
  layerSel.addEventListener('change', () => {
    if (layerSel.value !== '-1') { stopAuto(); driver.reset(); setDefaults(); }
  });

  // —— 指针位置（换算成相对头部的 -1..1）——
  let view = VIEWS.full;
  let px = 0, py = 0;
  const toModel = (cx: number, cy: number) => {
    const r = canvas.getBoundingClientRect();
    const fit = Math.min(r.width / model.width, r.height / model.height) * view.scale;
    return { x: view.x + (cx - r.left - r.width / 2) / fit, y: view.y + (cy - r.top - r.height / 2) / fit };
  };
  window.addEventListener('pointermove', (e) => {
    const p = toModel(e.clientX, e.clientY);
    const reach = 520 / Math.sqrt(view.scale);   // 拉近时，指针不用移那么远
    px = (p.x - HEAD.x) / reach;
    py = (p.y - HEAD.y) / reach;
  });

  let smoothMs = 0;
  const meter = new FpsMeter();
  const fpsBox = $('fps');
  function frame(dt: number): void {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }

    const solo = Number(layerSel.value);
    const auto = solo < 0 && (mode.idle.checked || mode.follow.checked || mode.talk.checked || mode.move.checked);
    const breathIndex = model.findParam('Breath');
    if (auto) {
      // 演出部分算出“写给核心的值”；眨眼、呼吸、跟随、口型、头发由核心叠加
      const stage = driver.update(dt, {
        idle: mode.idle.checked, follow: mode.follow.checked, talk: mode.talk.checked, move: mode.move.checked,
        px, py, breath: breathIndex >= 0 ? model.finalParam(breathIndex) : 0,
      });
      model.params.forEach((p, i) => model.setParam(i, p.name in stage.params ? stage.params[p.name] : p.def));
      model.setAuto(AUTO_ALL);
      model.setLook(stage.lookX, stage.lookY);
      model.setTalking(mode.talk.checked);
      model.setWind(stage.wind);
    } else {
      // 手动：完全按滑块的值，只保留头发物理（拖头部的滑块时头发会跟着甩）
      model.params.forEach((_, i) => model.setParam(i, Number(sliders[i].value)));
      model.setAuto(solo < 0 ? AUTO_PHYSICS : 0);
      model.setLook(0, 0);
      model.setTalking(false);
      model.setWind(0);
    }
    model.advance(dt);
    model.update();
    model.params.forEach((p, i) => {
      // 自动时滑块显示核心最终用的值；手动时滑块就是输入，不去改它
      const v = auto ? model.finalParam(i) : Number(sliders[i].value);
      if (auto) sliders[i].value = String(v);
      readouts[i].textContent = v.toFixed(p.max - p.min > 5 ? 1 : 2);
    });

    gl!.clearColor(0, 0, 0, 0);
    gl!.clear(gl!.COLOR_BUFFER_BIT);
    if (solo >= 0) {
      // 单层检查：把这一层放大到占满舞台
      const pos = model.positions(solo);
      let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
      for (let k = 0; k < pos.length; k += 2) {
        x0 = Math.min(x0, pos[k]); x1 = Math.max(x1, pos[k]);
        y0 = Math.min(y0, pos[k + 1]); y1 = Math.max(y1, pos[k + 1]);
      }
      const aspect = canvas.width / canvas.height;
      const need = Math.max((x1 - x0) / Math.min(1, aspect), (y1 - y0) * Math.max(1, aspect) / aspect, 40) * 1.25;
      view = { scale: Math.min(model.height / need, 14), x: (x0 + x1) / 2, y: (y0 + y1) / 2 };
    } else {
      view = VIEWS[viewSel.value] ?? VIEWS.full;
    }
    renderer.draw({
      scale: view.scale, offsetX: model.width / 2 - view.x, offsetY: model.height / 2 - view.y,
      wireframe: wire.checked, solo: solo >= 0 ? solo : undefined,
    });

    smoothMs += (model.lastUpdateMs - smoothMs) * 0.05;
    if (meter.tick(dt)) {
      fpsBox.innerHTML = `<b>${meter.fps.toFixed(0)}</b> FPS\n最慢一帧 ${meter.worstMs.toFixed(1)} 毫秒`;
      const verts = model.meshes.reduce((n, m) => n + m.vertexCount, 0);
      stats.textContent =
        `Mimus2D 核心 ${core.version} · ${model.meshes.length} 个网格 · ${verts} 个顶点 · ${model.params.length} 个参数\n` +
        `核心每帧 ${smoothMs.toFixed(3)} 毫秒 · 绘制 ${renderer.drawCalls} 次`;
    }
  }

  if (testMode) {
    // 自动化检查用：不跑实时循环，由外部一步步推进
    (window as unknown as Record<string, unknown>).mimusTest = {
      step: (n: number, dt: number) => { for (let i = 0; i < n; i++) frame(dt); },
      pointer: (x: number, y: number) => { px = x; py = y; },
      values: () => Object.fromEntries(model.params.map((p, i) => [p.name, model.finalParam(i)])),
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
