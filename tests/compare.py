#!/usr/bin/env python3
"""比较两份 dump 输出，数值允许有很小的误差。"""
import sys

a = open(sys.argv[1]).read().split()
b = open(sys.argv[2]).read().split()
if len(a) != len(b):
    sys.exit(f"长度不同: {len(a)} / {len(b)}")
worst = 0.0
for x, y in zip(a, b):
    try:
        d = abs(float(x) - float(y))
    except ValueError:
        if x != y:
            sys.exit(f"不同: {x} / {y}")
        continue
    worst = max(worst, d)
if worst > 2e-3:
    sys.exit(f"最大误差 {worst} 超过允许范围")
print(f"原生与 WASM 输出一致（{len(a)} 个值，最大误差 {worst:.4f}）")
