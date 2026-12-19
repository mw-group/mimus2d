// 和 tests/dump.cpp 做同样的事，但通过 WASM 核心。用法： node wasm_dump.mjs core.wasm model.mimus
import { readFileSync } from 'node:fs';

const [wasmPath, modelPath] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(readFileSync(wasmPath), {});
const x = instance.exports;
const file = readFileSync(modelPath);

const dataPtr = x.mimus_wasm_alloc(file.length);
new Uint8Array(x.memory.buffer, dataPtr, file.length).set(file);
const need = x.mimus_model_memory_size(dataPtr, file.length);
if (!need) process.exit(1);
const memPtr = x.mimus_wasm_alloc(need);
const m = x.mimus_model_init(dataPtr, file.length, memPtr, need);
if (!m) process.exit(1);

const f32 = () => new Float32Array(x.memory.buffer);
const u32 = () => new Uint32Array(x.memory.buffer);
const nParam = x.mimus_param_count(m);
const nMesh = x.mimus_mesh_count(m);
const P = x.mimus_param_values(m) >> 2;
let out = '';
for (let step = 0; step < 8; step++) {
  for (let i = 0; i < nParam; i++) {
    let v = step * 0.37 + i * 0.11;
    v -= Math.trunc(v);
    const lo = x.mimus_param_min(m, i), hi = x.mimus_param_max(m, i);
    f32()[P + i] = lo + (hi - lo) * v;
  }
  x.mimus_update(m);
  out += `step ${step}\n`;
  const order = x.mimus_render_order(m) >> 2;
  for (let i = 0; i < nMesh; i++) {
    let line = `${u32()[order + i]} ${x.mimus_mesh_opacity(m, i).toFixed(4)}`;
    const p = x.mimus_mesh_positions(m, i) >> 2;
    const n = x.mimus_mesh_vertex_count(m, i) * 2;
    for (let v = 0; v < n; v++) line += ' ' + f32()[p + v].toFixed(3);
    out += line + '\n';
  }
}
process.stdout.write(out);
