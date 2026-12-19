#!/usr/bin/env python3
"""把一个模型的网格复制成几份，做出“上百个网格、上万个顶点”的测试模型（只用于测试和测速，不是给人看的）。

用法： python3 tests/make_big.py 输入.json 输出.json 份数
复制出来的网格挂在同一批变形器和参数上，所以每一帧要算的量按份数成倍增加。
"""
import copy
import json
import sys

src, dst, times = sys.argv[1], sys.argv[2], int(sys.argv[3])
m = json.load(open(src, encoding="utf-8"))
base = m["meshes"]
out = list(base)
for k in range(1, times):
    for mesh in base:
        c = copy.deepcopy(mesh)
        c["id"] = f"{mesh['id']}__{k}"
        c.pop("hit", None)
        out.append(c)
m["meshes"] = out
json.dump(m, open(dst, "w", encoding="utf-8"))
print(f"{dst}: {len(out)} 个网格，{sum(len(x['uvs']) // 2 for x in out)} 个顶点")
