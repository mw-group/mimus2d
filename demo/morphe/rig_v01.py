#!/usr/bin/env python3
"""用 Mimus2D 自己的绑定工具（tools/mimusrig.py）重新绑定 Morphe 全身 v01 的头部。

做法：
  - 头上的 25 层（头发、脸、五官）：丢掉 Codex 的绑定，从 PNG 重新铺网格，
    按每层的深度算转头和点头，头发按“根不动、梢甩开”算摆动。全部用叠加式关键形状。
  - 身体和四肢：沿用 Codex 的轴心和网格，不改。
  - 不改 Codex 的任何原始文件。

用法： python3 demo/morphe/rig_v01.py <Codex 的素材目录> <输出的 model.json>
"""
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools"))
from mimusrig import Head, flat, make_mesh, offset_add, squash_y, swing_add  # noqa: E402

src = pathlib.Path(sys.argv[1])
codex = json.loads((src / "model.json").read_text(encoding="utf-8"))
layers = {l["id"]: l for l in json.loads((src / "layers.json").read_text(encoding="utf-8"))["layers"]}
CANVAS = codex["canvas"]["width"]

# —— 每层的前后位置（像素，正 = 比头的曲面更靠前）和是否贴着曲面 ——
#    这张表就是“小配置文件微调”（G11）：效果不对时改这里的数。
DEPTH = {
    "hair_back": (-70, False), "hair_long_L": (-46, False), "hair_long_R": (-46, False),
    "face": (0, True),
    "eye_white_L": (3, True), "eye_white_R": (3, True), "eye_iris_L": (3, True), "eye_iris_R": (3, True),
    "eyelid_upper_L": (4, True), "eyelid_upper_R": (4, True),
    "eyelid_lower_L": (4, True), "eyelid_lower_R": (4, True),
    "eye_closed_L": (4, True), "eye_closed_R": (4, True),
    "brow_L": (5, True), "brow_R": (5, True),
    "nose": (15, True),
    "mouth_closed": (4, True), "mouth_half": (4, True), "mouth_open": (4, True),
    "shadow_hair_on_face": (2, True),
    "hair_side_L": (8, True), "hair_side_R": (8, True),
    "hair_front": (14, True), "hair_curl": (10, True),
}

# —— 头发的摆动：(参数, 不动的那端 y, 长度, 发梢最大位移) ——
#    hair_side_R 和刘海、刘海投影用同一组数：星形发夹被切在 hair_front 和 hair_side_R
#    两张图里，这两层只要动得不一样，发夹就会被撕开。
FRINGE = ("Fringe", 219, 240, 10)
SWING = {
    "hair_back": ("HairBack", 330, 440, 22),
    "hair_long_L": ("HairLongL", 452, 308, 28),
    "hair_long_R": ("HairLongR", 452, 308, 28),
    "hair_side_L": ("HairSideL", 288, 169, 12),
    "hair_side_R": FRINGE, "hair_front": FRINGE, "shadow_hair_on_face": FRINGE,
}


TIPS = ("HairBack", "HairLongL", "HairLongR")

# —— 物理：每束头发一条摆锤链 ——
#    period：自己来回晃一次的秒数（越大越重、越慢）；damping：越大停得越快；
#    scale：甩到头时参数走多少；wind：受风的程度。
DRIVE = [{"param": "HeadX", "weight": 30}, {"param": "HeadZ", "weight": 20},
         {"param": "BodyX", "weight": 45}, {"param": "BodyZ", "weight": 12}]


def chain(cid, param, period, damping, scale, wind=0, two=False):
    outs = [{"param": param, "link": 1, "scale": scale}]
    if two:
        # 发梢相对发根多弯的量本身就大，系数取小一些，否则发梢会甩到头
        outs.append({"param": param + "2", "link": 2, "scale": scale * 0.55, "relative": True})
    return {"id": cid, "links": 2 if two else 1, "length": 100, "period": period, "damping": damping,
            "wind": wind, "inputs": DRIVE, "outputs": outs}


PHYSICS = [
    chain("hairBack", "HairBack", 1.25, 1.6, 1.8, wind=60, two=True),
    chain("hairLongL", "HairLongL", 1.45, 1.3, 1.9, wind=90, two=True),
    chain("hairLongR", "HairLongR", 1.32, 1.45, 1.9, wind=90, two=True),
    chain("hairSideL", "HairSideL", 0.75, 2.4, 3.2, wind=40),
    chain("fringe", "Fringe", 0.60, 2.8, 3.4, wind=30),
    chain("curl", "Curl", 0.50, 1.2, 5.0, wind=50),
    chain("phones", "Phones", 0.70, 4.0, 1.6),
]

# —— 自动行为 ——
AUTO = [
    {"type": "blink", "param": "EyeOpenL", "min": 2.2, "max": 5.5, "double": 0.18},
    {"type": "blink", "param": "EyeOpenR"},
    {"type": "breath", "param": "Breath", "amount": 1, "period": 3.7},
    # 跟随：眼睛快，头慢一些并且略微冲过头再回来，身体最慢
    {"type": "look", "param": "EyeBallX", "x": 0.78, "speed": 24, "damping": 0.95},
    {"type": "look", "param": "EyeBallY", "y": 0.78, "speed": 24, "damping": 0.95},
    {"type": "look", "param": "HeadX", "x": 0.72, "speed": 6.5, "damping": 0.8},
    {"type": "look", "param": "HeadY", "y": 0.6, "speed": 6.5, "damping": 0.8},
    {"type": "look", "param": "BodyX", "x": 0.16, "speed": 2.0, "damping": 1.0},
    {"type": "lip", "param": "MouthOpen", "gain": 1, "speed": 46},
]


def default_origin(deformer_id):
    """一个轴心在默认姿势下的画布位置：把它和所有父轴心的默认原点加起来。"""
    by_id = {d["id"]: d for d in codex["deformers"]}
    defaults = {p["id"]: p["default"] for p in codex["params"]}
    x = y = 0.0
    d = by_id[deformer_id]
    while d:
        i, stride = 0, 1
        for a in d.get("axes", []):
            keys = a["keys"]
            i += min(range(len(keys)), key=lambda k: abs(keys[k] - defaults[a["param"]])) * stride
            stride *= len(keys)
        ox, oy = d["keyforms"][i]["origin"]
        x += ox
        y += oy
        d = by_id.get(d.get("parent"))
    return x, y


HEAD_ORIGIN = default_origin("Head")
face = layers["face"]["rect"]
head = Head(center=(face[0] + face[2] / 2, face[1] + face[3] * 0.5), radius=face[2] * 0.62)

meshes = []
for m in codex["meshes"]:
    if m.get("parent") not in ("Head", "Features"):
        meshes.append(m)        # 身体和四肢：原样沿用
        continue
    lid = m["id"]
    L = layers[lid]
    order = m["keyforms"][0].get("order", L["order"])
    fine = lid in ("face", "hair_front", "hair_back")
    pts, uvs, idx = make_mesh(src / L["file"], L["rect"], L["atlas"], CANVAS, target_cells=14 if fine else 9)
    depth, curved = DEPTH[lid]
    out = {"id": lid, "parent": "Head", "group": m.get("group"), "texture": 0, "uvs": uvs, "indices": idx,
           "masks": m.get("masks", [])}
    base = lambda p=pts, o=1, **kw: dict({"opacity": o, "order": order, "points": flat(p, HEAD_ORIGIN)}, **kw)
    adds = head.turn_adds(pts, depth, curved)
    side = lid[-1] if lid[-2:] in ("_L", "_R") else ""
    rect = L["rect"]

    if lid.startswith("eye_") or lid.startswith("eyelid_"):
        white = layers["eye_white_" + side]["rect"]
        closed = layers["eye_closed_" + side]["rect"]
        line = closed[1] + closed[3] / 2          # 闭眼时眼缝所在的高度
        eye = {"param": "EyeOpen" + side, "keys": [0, 0.15, 1]}
        if lid.startswith("eye_white"):
            # 眼白在 0.15 时就已经完全合上（眼珠靠它做遮罩，一起消失）；
            # 0.15 → 0 这一小段只做“上眼皮换成闭眼线”的交接，避免露出一条眼珠的缝
            shut = squash_y(pts, line, 0.02)
            out.update(axes=[eye], keyforms=[base(shut), base(shut), base()])
        elif lid.startswith("eye_iris"):
            out.update(keyforms=[base()])
            adds.append(offset_add(pts, "EyeBallX", white[2] * 0.15, 0))
            adds.append(offset_add(pts, "EyeBallY", 0, white[3] * 0.13))
        elif lid.startswith("eyelid_upper"):
            # 上眼皮：先落到眼缝再消失，由闭眼线接替
            drop = line - (rect[1] + rect[3] * 0.62)
            low = squash_y(pts, rect[1] + rect[3], 0.55, drop)
            out.update(axes=[eye], keyforms=[base(low, 0), base(low, 1), base()])
        elif lid.startswith("eyelid_lower"):
            up = squash_y(pts, line, 0.7, -1.5)
            out.update(axes=[eye], keyforms=[base(up, 0), base(up, 1), base()])
        else:   # eye_closed
            out.update(axes=[eye], keyforms=[base(o=1), base(o=0), base(o=0)])
    elif lid.startswith("brow_"):
        out.update(keyforms=[base()])
        adds.append(offset_add(pts, "Brow" + side, 0, 6))     # 参数为负 = 眉毛抬起
    elif lid.startswith("mouth_"):
        top = layers["mouth_half"]["rect"][1]
        s = lambda f: squash_y(pts, top, f)
        if lid == "mouth_closed":
            keys, kfs = [0, 0.12, 0.22, 1], [base(), base(), base(o=0), base(o=0)]
        elif lid == "mouth_half":
            keys = [0, 0.12, 0.45, 0.68, 0.8, 1]
            kfs = [base(s(0.45), 0), base(s(0.6), 1), base(s(1.0), 1), base(s(1.15), 1),
                   base(s(1.15), 0), base(s(1.15), 0)]
        else:
            keys, kfs = [0, 0.6, 0.72, 1], [base(s(0.7), 0), base(s(0.7), 0), base(s(0.8), 1), base()]
        out.update(axes=[{"param": "MouthOpen", "keys": keys}], keyforms=kfs)
    else:
        out.update(keyforms=[base()])
        if lid in SWING:
            param, root, length, amp = SWING[lid]
            adds.append(swing_add(pts, param, root, length, amp))
            if param in TIPS:   # 长的发束：下半段另有一个参数，由摆锤链的第二节带动
                adds.append(swing_add(pts, param + "2", root, length, amp * 0.9, start=0.45, power=1.3))
        elif lid == "hair_curl":
            adds.append(swing_add(pts, "Curl", rect[1] + rect[3], rect[3], 18, upward=True, power=1.3))
    out["adds"] = adds
    meshes.append(out)

# —— 变形器：去掉 Codex 的五官格子；头的轴心只留歪头，转头和点头改由各层自己的叠加来做 ——
deformers = []
for d in codex["deformers"]:
    if d["id"] == "Features":
        continue
    if d["id"] == "Head":
        names = [a["param"] for a in d["axes"]]
        strides, s = {}, 1
        for a in d["axes"]:
            strides[a["param"]] = s
            s *= len(a["keys"])
        mid = sum(strides[n] * (len(a["keys"]) // 2) for n, a in zip(names, d["axes"]) if n != "HeadZ")
        z = next(a for a in d["axes"] if a["param"] == "HeadZ")
        d = dict(d, axes=[z], keyforms=[d["keyforms"][mid + k * strides["HeadZ"]] for k in range(len(z["keys"]))])
    deformers.append(d)

# —— 参数：头发拆成各自独立的参数 ——
params = []
for p in codex["params"]:
    if p["id"] == "HairSwing":
        for n in TIPS:
            params += [dict(p, id=n), dict(p, id=n + "2")]
    else:
        params.append(p)
        if p["id"] == "Fringe":
            params.append(dict(p, id="HairSideL"))

model = dict(codex, params=params, deformers=deformers, meshes=meshes, physics=PHYSICS, auto=AUTO)
pathlib.Path(sys.argv[2]).write_text(json.dumps(model), encoding="utf-8")
head_meshes = [m for m in meshes if m.get("adds") is not None and m["parent"] == "Head"]
print(f"头部重绑 {len(head_meshes)} 层，顶点 {sum(len(m['uvs']) // 2 for m in head_meshes)} 个；"
      f"头的中心 {head.cx:.0f},{head.cy:.0f}，半径 {head.r:.0f}；"
      f"全模型 参数 {len(params)}、网格 {len(meshes)}、变形器 {len(deformers)}")
