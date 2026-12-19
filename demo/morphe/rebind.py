#!/usr/bin/env python3
"""在 Codex 交付的 Morphe 模型基础上做绑定调整，输出一份派生的 model.json。
不改 Codex 的原始文件。

调整内容：
  把共用一个参数的头发拆成各自独立的参数，这样每束头发可以有自己的惯性和节奏。
    HairSwing → HairBack（后发）、HairLongL、HairLongR（两侧长发）
    Fringe    → 保留给刘海和刘海投影；左侧发改用 HairSideL
  刘海一组的摆幅放大 3 倍（原来最大只有约 3 像素）。
  右侧发 hair_side_R 仍然跟刘海共用 Fringe：星形发夹被切在 hair_front 和
  hair_side_R 两张图里，两层分开动会把发夹撕开（见 ASSET_REVIEW.md）。

用法： python3 demo/morphe/rebind.py <Codex 的 model.json> <输出.json>
"""
import json
import sys

RENAME = {
    "hair_back": ("HairSwing", "HairBack"),
    "hair_long_L": ("HairSwing", "HairLongL"),
    "hair_long_R": ("HairSwing", "HairLongR"),
    "hair_side_L": ("Fringe", "HairSideL"),
}

src = json.load(open(sys.argv[1], encoding="utf-8"))
for m in src["meshes"]:
    if m["id"] in RENAME:
        old, new = RENAME[m["id"]]
        hit = [a for a in m.get("axes", []) if a["param"] == old]
        if len(hit) != 1:
            sys.exit(f"{m['id']}: 没找到参数 {old}，Codex 的模型结构变了，需要更新这个脚本")
        hit[0]["param"] = new

# 刘海、侧发和刘海投影在 Codex 的绑定里摆幅很小（最大约 3 像素，几乎看不出来），放大 3 倍。
# 做法：同一个 HeadX 下，把“偏离中间形状的量”乘以 3。
FRINGE_GAIN = 3.0
for m in src["meshes"]:
    axes = m.get("axes", [])
    if not axes or axes[0]["param"] not in ("Fringe", "HairSideL"):
        continue
    n0 = len(axes[0]["keys"])
    mid = n0 // 2
    for row in range(len(m["keyforms"]) // n0):
        center = m["keyforms"][row * n0 + mid]["points"]
        for k in range(n0):
            pts = m["keyforms"][row * n0 + k]["points"]
            m["keyforms"][row * n0 + k]["points"] = [c + (v - c) * FRINGE_GAIN for v, c in zip(pts, center)]

params = []
for p in src["params"]:
    if p["id"] == "HairSwing":
        for n in ("HairBack", "HairLongL", "HairLongR"):
            params.append({"id": n, "min": p["min"], "max": p["max"], "default": p["default"]})
    else:
        params.append(p)
        if p["id"] == "Fringe":
            params.append({"id": "HairSideL", "min": p["min"], "max": p["max"], "default": p["default"]})
src["params"] = params
json.dump(src, open(sys.argv[2], "w", encoding="utf-8"))
print(f"参数 {len(params)} 个，网格 {len(src['meshes'])} 个，变形器 {len(src['deformers'])} 个")
