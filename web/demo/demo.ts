// 演示页：参数滑块 + 实时预览。资源（WASM、模型、贴图）由构建脚本内嵌到页面里。
import { MimusCore, MimusRenderer } from '../src/mimus2d';
import { FpsMeter } from '../src/motion';

declare const MIMUS_WASM_B64: string;
declare const MIMUS_MODEL_B64: string;
declare const MIMUS_TEXTURE_B64: string;

const LABELS: Record<string, string> = {
  AngleX: '头 左右', AngleY: '头 上下', AngleZ: '头 歪斜', EyeOpen: '眼睛 开合',
  EyeBallX: '眼珠 左右', EyeBallY: '眼珠 上下', MouthOpen: '嘴 开合', Breath: '呼吸',
};

function bytes(b64: string): Uint8Array {
  const s = atob(b64);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

function loadImage(url: string): Promise<HTMLImageElement> {
  return new Promise((ok, fail) => {
    const img = new Image();
    img.onload = () => ok(img);
    img.onerror = () => fail(new Error('贴图加载失败'));
    img.src = url;
  });
}

async function main(): Promise<void> {
  const canvas = document.getElementById('stage') as HTMLCanvasElement;
  const gl = canvas.getContext('webgl', { premultipliedAlpha: true, alpha: true, antialias: true });
  if (!gl) throw new Error('这个浏览器不支持 WebGL');

  const core = await MimusCore.load(bytes(MIMUS_WASM_B64));
  const model = core.createModel(bytes(MIMUS_MODEL_B64));
  // 贴图也是封装过的：由核心解开后再交给浏览器解码
  const png = new Blob([core.unsealTexture(bytes(MIMUS_TEXTURE_B64)) as BlobPart], { type: 'image/png' });
  const url = URL.createObjectURL(png);
  const renderer = new MimusRenderer(gl, model, [await loadImage(url)]);
  URL.revokeObjectURL(url);

  const $ = (id: string) => document.getElementById(id)!;
  const auto = $('auto') as HTMLInputElement;
  const follow = $('follow') as HTMLInputElement;
  const wire = $('wire') as HTMLInputElement;
  const panel = $('params');
  const sliders: HTMLInputElement[] = [];
  const readouts: HTMLElement[] = [];

  model.params.forEach((p, i) => {
    const row = document.createElement('label');
    row.className = 'row';
    const name = document.createElement('span');
    name.className = 'name';
    name.textContent = LABELS[p.name] ?? p.name;
    const input = document.createElement('input');
    input.type = 'range';
    input.min = String(p.min);
    input.max = String(p.max);
    input.step = String((p.max - p.min) / 200);
    input.value = String(p.def);
    const val = document.createElement('span');
    val.className = 'val';
    input.addEventListener('input', () => { auto.checked = false; follow.checked = false; });
    row.append(name, input, val);
    panel.append(row);
    sliders[i] = input;
    readouts[i] = val;
  });

  $('reset').addEventListener('click', () => {
    auto.checked = false;
    follow.checked = false;
    model.params.forEach((p, i) => (sliders[i].value = String(p.def)));
  });

  // 鼠标或手指在舞台上的位置，-1..1
  let px = 0, py = 0;
  canvas.addEventListener('pointermove', (e) => {
    const r = canvas.getBoundingClientRect();
    px = ((e.clientX - r.left) / r.width) * 2 - 1;
    py = ((e.clientY - r.top) / r.height) * 2 - 1;
  });

  const set = (name: string, v: number) => {
    const i = model.findParam(name);
    if (i >= 0) sliders[i].value = String(v);
  };
  const range = (name: string) => {
    const p = model.params[model.findParam(name)];
    return p ? Math.max(Math.abs(p.min), Math.abs(p.max)) : 0;
  };

  // 演示用的自动动作，只是在页面里用正弦波推滑块；
  // 正式的自动眨眼、呼吸、口型属于核心的后续功能（FEATURES.md 的 C9–C12）。
  function autoMotion(t: number): void {
    set('AngleX', Math.sin(t * 0.7) * range('AngleX') * 0.9);
    set('AngleY', Math.sin(t * 0.53 + 1) * range('AngleY') * 0.7);
    set('AngleZ', Math.sin(t * 0.4 + 2) * range('AngleZ') * 0.35);
    set('EyeBallX', Math.sin(t * 0.9) * 0.6);
    set('EyeBallY', Math.sin(t * 0.6 + 1) * 0.4);
    set('Breath', Math.sin(t * 1.6) * 0.5 + 0.5);
    const blink = t % 3.2;
    set('EyeOpen', blink < 0.16 ? Math.abs(blink - 0.08) / 0.08 : 1);
    const talk = Math.sin(t * 0.35) > 0.2;
    set('MouthOpen', talk ? Math.abs(Math.sin(t * 9)) * 0.8 : 0);
  }

  let smoothMs = 0, last = performance.now();
  const meter = new FpsMeter();
  const fpsBox = $('fps');
  const stats = $('stats');
  const reduced = window.matchMedia('(prefers-reduced-motion: reduce)');
  if (reduced.matches) auto.checked = false;

  function frame(now: number): void {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * dpr), h = Math.round(canvas.clientHeight * dpr);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }

    if (auto.checked) autoMotion(now / 1000);
    if (follow.checked) {
      set('AngleX', px * range('AngleX'));
      set('AngleY', -py * range('AngleY'));
      set('EyeBallX', px);
      set('EyeBallY', py);
    }
    model.params.forEach((p, i) => {
      const v = Number(sliders[i].value);
      model.setParam(i, v);
      readouts[i].textContent = v.toFixed(Math.abs(p.max - p.min) > 5 ? 0 : 2);
    });
    model.update();
    gl!.clearColor(0, 0, 0, 0);
    gl!.clear(gl!.COLOR_BUFFER_BIT);
    renderer.draw({ wireframe: wire.checked });

    smoothMs += (model.lastUpdateMs - smoothMs) * 0.05;
    if (meter.tick((now - last) / 1000)) {
      fpsBox.innerHTML = `<b>${meter.fps.toFixed(0)}</b> FPS\n最慢一帧 ${meter.worstMs.toFixed(1)} 毫秒`;
      const verts = model.meshes.reduce((n, m) => n + m.vertexCount, 0);
      stats.textContent =
        `核心 ${core.version} · ${model.meshes.length} 个网格 · ${verts} 个顶点\n` +
        `核心每帧 ${smoothMs.toFixed(3)} 毫秒 · 绘制 ${renderer.drawCalls} 次`;
    }
    last = now;
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}

main().catch((e) => {
  const el = document.getElementById('error')!;
  el.textContent = String(e && e.message ? e.message : e);
  el.hidden = false;
});
