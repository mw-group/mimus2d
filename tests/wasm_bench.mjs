// 性能基准（WASM）：和 tests/bench.cpp 做同样的事。用法： node wasm_bench.mjs core.wasm model.mimus [帧数]
import { readFileSync } from 'node:fs';

const [wasmPath, modelPath, framesArg] = process.argv.slice(2);
const frames = Number(framesArg ?? 6000);
const { instance } = await WebAssembly.instantiate(readFileSync(wasmPath), {});
const x = instance.exports;
const file = readFileSync(modelPath);
const now = () => performance.now() * 1000;

const t0 = now();
const dataPtr = x.mimus_wasm_alloc(file.length);
new Uint8Array(x.memory.buffer, dataPtr, file.length).set(file);
const need = x.mimus_model_memory_size(dataPtr, file.length);
if (!need) process.exit(1);
const m = x.mimus_model_init(dataPtr, file.length, x.mimus_wasm_alloc(need), need);
if (!m) process.exit(1);
x.mimus_update(m);
const load = now() - t0;

const f32 = new Float32Array(x.memory.buffer);
const np = x.mimus_param_count(m), nm = x.mimus_mesh_count(m);
const P = x.mimus_param_values(m) >> 2;
const lo = [], hi = [], def = [], vc = [];
for (let i = 0; i < np; i++) { lo.push(x.mimus_param_min(m, i)); hi.push(x.mimus_param_max(m, i)); def.push(x.mimus_param_default(m, i)); }
let verts = 0;
for (let i = 0; i < nm; i++) { vc.push(x.mimus_mesh_vertex_count(m, i)); verts += vc[i]; }
const dt = Math.fround(1 / 60);
const out = { meshes: nm, vertices: verts, params: np, memory: need, load: Math.round(load), idle_changed: 0 };
const names = ['idle', 'all', 'still'];
for (let scene = 0; scene < 3; scene++) {
  for (let i = 0; i < np; i++) f32[P + i] = def[i];
  x.mimus_set_auto(m, scene === 0 ? 31 : 0);
  x.mimus_set_talking(m, scene === 0 ? 1 : 0);
  if (scene === 0 && x.mimus_motion_count(m)) x.mimus_motion_set_idle(m, 0, 0);
  if (scene !== 0) x.mimus_motion_stop(m, 0, 0);
  for (let w = 0; w < 300; w++) { x.mimus_advance(m, dt); x.mimus_update(m); }
  const t = new Float64Array(frames);
  let changed = 0;
  for (let k = 0; k < frames; k++) {
    const time = k / 60;
    if (scene === 0) x.mimus_set_look(m, Math.sin(time * 0.7), Math.sin(time * 0.45) * 0.5);
    if (scene === 1) for (let i = 0; i < np; i++) f32[P + i] = lo[i] + (hi[i] - lo[i]) * (0.5 + 0.5 * Math.sin(time * 3 + i));
    const a = now();
    if (scene === 0) x.mimus_advance(m, dt);
    x.mimus_update(m);
    t[k] = now() - a;
    if (scene === 0) for (let i = 0; i < nm; i++) if (x.mimus_mesh_changed(m, i)) changed += vc[i];
  }
  t.sort();
  const r = (v) => Math.round(v * 100) / 100;
  out[names[scene]] = { mean: r(t.reduce((s, v) => s + v, 0) / frames), p50: r(t[frames >> 1]), p99: r(t[Math.floor(frames * 0.99)]), worst: r(t[frames - 1]) };
  if (scene === 0) out.idle_changed = Math.round(changed / frames);
}
console.log(JSON.stringify(out));
