#!/usr/bin/env python3
"""跑性能基准并打印一张表：原生、WASM、WASM（SIMD）各算一帧要多久。

用法： python3 tests/bench_report.py 模型.mimus [模型.mimus ...]
需要先由 build.sh 生成 build/bench、build/mimus2d_core.wasm、build/mimus2d_core_simd.wasm。
结果同时写到 build/bench.json。时间单位是微秒（1 毫秒 = 1000 微秒；60 帧时一帧有 16667 微秒）。
每种情形跑三遍取中间那一遍，减少别的程序抢处理器造成的抖动。
"""
import json
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
FRAMES = "6000"
BUILDS = [("原生", lambda m: [str(root / "build/bench"), m, FRAMES]),
          ("WASM", lambda m: ["node", str(root / "tests/wasm_bench.mjs"), str(root / "build/mimus2d_core.wasm"), m, FRAMES]),
          ("WASM+SIMD", lambda m: ["node", str(root / "tests/wasm_bench.mjs"), str(root / "build/mimus2d_core_simd.wasm"), m, FRAMES])]
SCENES = [("idle", "待机"), ("all", "全在动"), ("still", "不动")]


def run(cmd):
    runs = [json.loads(subprocess.run(cmd, check=True, capture_output=True, text=True).stdout) for _ in range(3)]
    runs.sort(key=lambda r: r["idle"]["mean"])
    return runs[1]


report = {}
for model in sys.argv[1:]:
    name = pathlib.Path(model).stem
    report[name] = {}
    first = True
    for label, cmd in BUILDS:
        r = report[name][label] = run(cmd(model))
        if first:
            print(f"{name}：{r['meshes']} 个网格，{r['vertices']} 个顶点，{r['params']} 个参数，文件之外另占内存 {r['memory'] / 1024:.0f} KB")
            print(f"  {'':<10}" + "".join(f"{t + '（平均 / 最慢 1%）':<22}" for _, t in SCENES))
            first = False
        print(f"  {label:<10}" + "".join(f"{r[k]['mean']:>7.1f} / {r[k]['p99']:<7.1f} 微秒  " for k, _ in SCENES))
    slow = report[name]["WASM"]["idle"]["mean"]
    print(f"  待机时 WASM 一帧占 60 帧预算的 {slow / 16667 * 100:.2f}%；SIMD 版是普通版的 {report[name]['WASM+SIMD']['idle']['mean'] / slow * 100:.0f}%")
    # 只防明显的退步：正常是几十微秒，超过 2 毫秒说明哪里出了大问题。不拿它当精确的门槛（机器忙的时候数字会抖）
    if slow > 2000:
        sys.exit(f"{name}：WASM 待机一帧 {slow:.0f} 微秒，远超正常值")
(root / "build/bench.json").write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
