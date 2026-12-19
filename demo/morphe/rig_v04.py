#!/usr/bin/env python3
"""Morphe v04 的绑定：从 Codex 交付的分层 PNG 直接生成 Mimus2D 模型和图集。

和 rig_v03.py 的区别（v03 的脚本保留不动，用来对比）：
  - 新增的 blush（腮红）层：挂在头上，深度和曲面同脸，透明度由 Flush 参数控制；
    有了它，Flush 对整张脸的染色减到很轻，红主要落在两颊；
  - 手肘的粘合半径从 0.50 W 收到 0.30 W：v04 的袖口上沿画完整了，不需要粘那么宽，
    粘得太宽反而把灰色针织袖口拉出一个折角；
  - 半身的 body 向下多了 320 像素（2048×2368），按 layers.json 的 rect 读完整。

用法：
  python3 demo/morphe/rig_v04.py bust <半身素材目录> <输出 model.json> <输出 atlas.png>
  python3 demo/morphe/rig_v04.py full <全身素材目录> <输出 model.json> <输出 atlas.png> <v01 的 model.json>
"""
import json
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools"))
from mimusrig import (Head, flat, glue_pairs, joint_blend_add, joint_follow_add, make_mesh, offset_add, pack_atlas,  # noqa: E402
                      squash_y, swing_add, swing_delta)

kind, src = sys.argv[1], pathlib.Path(sys.argv[2])
meta = json.loads((src / "layers.json").read_text(encoding="utf-8"))
LAYERS = meta["layers"]
BY_ID = {l["id"]: l for l in LAYERS}
import os
SIDE_DEPTH = float(os.environ.get("MORPHE_SIDE_DEPTH", "0.06"))   # 测试用：可以临时换别的深度对比
EAR_DEPTH = float(os.environ.get("MORPHE_EAR_DEPTH", "-0.08"))
# 平常的嘴角位置：-1 撇嘴，0 素材原样的嘴（微笑），1 笑得更开。
# 平常是一条很浅的弧（神仲 12-20 第二次指定，图 11）；两套素材的嘴弯度不同，所以各取各的值
MOUTH_REST = {"bust": -0.45, "full": -0.3}[kind]
ELBOW_GLUE = float(os.environ.get("MORPHE_ELBOW_GLUE", "0.30"))    # 手肘粘合半径（× 脸宽）；测试用：可以换别的值对比
GLUE_ON = os.environ.get("MORPHE_GLUE", "1") != "0"                # 测试用：关掉粘合对比
ATLAS_SIZE = 4096 if kind == "bust" else 2048
atlas_img, ATLAS = pack_atlas(LAYERS, src, ATLAS_SIZE)

face = BY_ID["face"]["rect"]
W = float(face[2])                                   # 脸的宽度：所有尺寸的基准
head = Head(center=(face[0] + face[2] / 2, face[1] + face[3] * 0.5), radius=0.71 * W, yaw_deg=17, pitch_deg=11)
R = head.r

# —— 每类图层的前后位置：(相对头部半径的深度, 是否贴着头的曲面) ——
DEPTH = [
    # 耳朵贴着头的曲面、比脸略靠后：这样转头时它跟着脸的侧缘一起走。
    # 以前按“平的、固定深度”算，转到头时耳朵比脸的侧缘少走约 100 像素（半身），整只耳朵连耳根都露出来
    ("hair_back", -0.38, False), ("hair_long_", -0.26, False), ("ear_", EAR_DEPTH, True),
    ("face", 0.0, True), ("blush", 0.004, True),
    ("eye_", 0.023, True), ("eyelid_", 0.03, True), ("brow_", 0.04, True),
    ("nose", 0.115, True), ("mouth_", 0.03, True), ("shadow_hair_on_face", 0.015, True),
    # v03 的根部画完整了，鬓发回到 0.06：和刘海（0.11）前后拉开，转头时两层错开得更多，层次更明显
    ("hair_side_", SIDE_DEPTH, True), ("fringe_", 0.11, True), ("hairpin_star", 0.125, True), ("hair_curl", 0.08, True),
]


def role(lid):
    for prefix, depth, curved in DEPTH:
        if lid == prefix or lid.startswith(prefix):
            return depth * R, curved
    return None


def bottom(lid):
    r = BY_ID[lid]["rect"]
    return r[1] + r[3]


def strand(lid, param, amp, top=0.12, two=False, **phys):
    """一束头发：(参数名, 不动的那端 y, 长度, 发梢最大位移, 是否两节, 物理参数)。"""
    r = BY_ID[lid]["rect"]
    root = r[1] + r[3] * top
    return {"param": param, "root": root, "length": bottom(lid) - root, "amp": amp * W, "two": two, **phys}


def long_strand(lid, param, **phys):
    """长发：根在 Codex 标的参考点（收进后发下面的位置）。"""
    r = BY_ID[lid]["rect"]
    root = BY_ID[lid]["pivot"][1]
    return {"param": param, "root": root, "length": r[1] + r[3] - root, "amp": 0.13 * W, "two": True, **phys}


# period：自己来回晃一次的秒数；damping：越大停得越快；scale：甩到头时参数走多少；wind：受风程度
STRANDS = {
    "hair_back": strand("hair_back", "HairBack", 0.10, top=0.13, two=True, period=1.25, damping=1.6, scale=1.8, wind=60),
    "hair_long_L_outer": long_strand("hair_long_L_outer", "HairLongLOut", period=1.50, damping=1.25, scale=1.9, wind=95),
    "hair_long_L_inner": long_strand("hair_long_L_inner", "HairLongLIn", period=1.36, damping=1.4, scale=1.8, wind=80),
    "hair_long_R_outer": long_strand("hair_long_R_outer", "HairLongROut", period=1.44, damping=1.3, scale=1.9, wind=95),
    "hair_long_R_inner": long_strand("hair_long_R_inner", "HairLongRIn", period=1.30, damping=1.45, scale=1.8, wind=80),
    "hair_side_L": strand("hair_side_L", "HairSideL", 0.056, top=0.30, period=0.78, damping=2.6, scale=1.5, wind=40),
    "hair_side_R": strand("hair_side_R", "HairSideR", 0.056, top=0.28, period=0.72, damping=2.8, scale=1.5, wind=40),
    "fringe_L": strand("fringe_L", "FringeL", 0.042, top=0.19, period=0.62, damping=3.2, scale=1.4, wind=30),
    "fringe_C": strand("fringe_C", "FringeC", 0.050, top=0.10, period=0.55, damping=3.0, scale=1.5, wind=34),
    "fringe_R": strand("fringe_R", "FringeR", 0.042, top=0.18, period=0.66, damping=3.3, scale=1.4, wind=30),
}
CURL = {"param": "Curl", "period": 0.50, "damping": 1.8, "scale": 1.6, "wind": 50}


def strand_adds(pts, s, gain=1.0):
    adds = [swing_add(pts, s["param"], s["root"], s["length"], s["amp"] * gain)]
    if s["two"]:   # 下半段另有一个参数，由摆锤链的第二节带动，发梢比发根晚一拍
        adds.append(swing_add(pts, s["param"] + "2", s["root"], s["length"], s["amp"] * 0.9 * gain, start=0.45, power=1.3))
    return adds


# —— 头部各层 ——
def head_mesh(lid, origin, order):
    L = BY_ID[lid]
    depth, curved = role(lid)
    big = lid in ("face", "hair_back") or lid.startswith("fringe_") or lid.startswith("hair_long_")
    pts, uvs, idx = make_mesh(src / L["file"], L["rect"], ATLAS[lid], ATLAS_SIZE, target_cells=14 if big else 9)
    out = {"id": lid, "parent": "Head", "texture": 0, "uvs": uvs, "indices": idx}
    base = lambda p=pts, o=1: {"opacity": o, "order": order, "points": flat(p, origin)}
    adds = head.turn_adds(pts, depth, curved, smooth=True)    # 平滑插值：头转过正面时轨迹是弧线，不会缩一下
    side = lid[-1] if lid[-2:] in ("_L", "_R") else ""
    rect = L["rect"]

    if lid.startswith("eye_") or lid.startswith("eyelid_"):
        white = BY_ID["eye_white_" + side]["rect"]
        closed = BY_ID["eye_closed_" + side]["rect"]
        line = closed[1] + closed[3] / 2           # 闭眼时眼缝所在的高度
        eye = {"param": "EyeOpen" + side, "keys": [0, 0.15, 1]}
        if lid.startswith("eye_white"):
            # 0.15 时眼白已经完全合上（眼珠和高光靠它做遮罩，一起消失）；
            # 0.15 → 0 这一小段只做“上眼皮换成闭眼线”的交接
            shut = squash_y(pts, line, 0.02)
            out.update(axes=[eye], keyforms=[base(shut), base(shut), base()])
        elif lid.startswith("eye_iris") or lid.startswith("eye_highlight"):
            # 高光只跟着眼珠走一部分：眼珠转动时反光点滞后，眼睛才像是湿润的球面
            k = 1.0 if lid.startswith("eye_iris") else 0.45
            out.update(keyforms=[base()], masks=["eye_white_" + side])
            adds.append(offset_add(pts, "EyeBallX", white[2] * 0.15 * k, 0))
            adds.append(offset_add(pts, "EyeBallY", 0, white[3] * 0.13 * k))
        elif lid.startswith("eyelid_upper"):
            drop = line - (rect[1] + rect[3] * 0.62)
            low = squash_y(pts, rect[1] + rect[3], 0.55, drop)
            out.update(axes=[eye], keyforms=[base(low, 0), base(low, 1), base()])
        elif lid.startswith("eyelid_lower"):
            up = squash_y(pts, line, 0.7, -0.007 * W)
            out.update(axes=[eye], keyforms=[base(up, 0), base(up, 1), base()])
        else:   # eye_closed
            out.update(axes=[eye], keyforms=[base(o=1), base(o=0), base(o=0)])
    elif lid.startswith("brow_"):
        out.update(keyforms=[base()])
        adds.append(offset_add(pts, "Brow" + side, 0, 0.028 * W))      # 参数为负 = 眉毛抬起
    elif lid.startswith("mouth_"):
        top = BY_ID["mouth_half"]["rect"][1]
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
        # 嘴角：素材里只有一种（微笑的）嘴形，靠变形把嘴角往下压、中间往上顶，做出平嘴和撇嘴；反过来就是笑得更开。
        # 把嘴当成一条弧线：离中间越远移动越多，两端和中间方向相反。
        mr = BY_ID["mouth_half"]["rect"]
        # 全身那套的嘴画得比半身弯（按比例约两倍），要掰得更多才能到同样的平嘴
        mcx, mhw, depth = mr[0] + mr[2] / 2, mr[2] / 2, (0.021 if kind == "bust" else 0.04) * W
        gain = 1.0 if lid == "mouth_closed" else 0.6        # 张着的嘴少变一些，否则牙齿和舌头会歪
        def bend(v):
            pts_out = []
            for (x, y) in pts:
                u = min(max((x - mcx) / mhw, -1.35), 1.35)
                pts_out += [0.0, -v * depth * gain * (2 * u * u - 1) * (1.0 if v < 0 else 0.6)]
            return {"points": pts_out}
        adds.append({"axes": [{"param": "MouthForm", "keys": [-1, 0, 1], "smooth": True}], "keyforms": [bend(-1), bend(0), bend(1)]})
    elif lid == "blush":
        # 腮红：平时完全透明，Flush 越大越明显
        out.update(axes=[{"param": "Flush", "keys": [0, 1]}], keyforms=[base(o=0), base(o=1)])
    else:
        out.update(keyforms=[base()])
        if lid in STRANDS:
            adds += strand_adds(pts, STRANDS[lid])
        elif lid == "hairpin_star":
            # 发夹别在右侧刘海上：用和右刘海完全相同的摆动，才不会和头发错开
            adds += strand_adds(pts, STRANDS["fringe_R"])
        elif lid == "shadow_hair_on_face":
            # 投影是三束刘海共同落下的：各跟三分之一
            for f in ("fringe_L", "fringe_C", "fringe_R"):
                adds += strand_adds(pts, STRANDS[f], gain=1 / 3)
        elif lid == "hair_curl":
            adds.append(swing_add(pts, "Curl", bottom(lid), rect[3], 0.085 * W, upward=True, power=1.3))
    out["adds"] = adds
    return out


def plain_mesh(lid, parent, origin, order, cells=9):
    L = BY_ID[lid]
    pts, uvs, idx = make_mesh(src / L["file"], L["rect"], ATLAS[lid], ATLAS_SIZE, target_cells=cells)
    return pts, {"id": lid, "parent": parent, "texture": 0, "uvs": uvs, "indices": idx,
                 "keyforms": [{"order": order, "points": flat(pts, origin)}], "adds": []}


def torso_turn_add(pts, rect, deg=6.0, full_until=0.35):
    """身体跟着头转一点：把躯干当成一根立着的圆柱，转头时胸口正中的东西（拉链、徽章）横向移动，
    两侧的轮廓基本不动。越往下转得越少，到底边为零（腰和胯不跟着转）。"""
    cx, half = rect[0] + rect[2] / 2, rect[2] / 2 * 1.05
    kfs = []
    for v in (-1, 0, 1):
        a, out = math.radians(deg * v), []
        for (x, y) in pts:
            dx = x - cx
            z = 0.8 * math.sqrt(max(half * half - dx * dx, 0.0))
            h = min(max((rect[1] + rect[3] - y) / (rect[3] * (1 - full_until)), 0.0), 1.0)
            h = h * h * (3 - 2 * h)
            out += [(dx * math.cos(a) + z * math.sin(a) - dx) * h, 0.0]
        kfs.append({"points": out})
    return {"axes": [{"param": "HeadX", "keys": [-1, 0, 1], "smooth": True}], "keyforms": kfs}


P = lambda pid, lo, hi, default=0: {"id": pid, "min": lo, "max": hi, "default": default}
params = [P("BodyX", -1, 1), P("BodyZ", -3, 3), P("Breath", 0, 1),
          P("HeadX", -1, 1), P("HeadY", -1, 1), P("HeadZ", -5, 5),
          P("EyeOpenL", 0, 1, 1), P("EyeOpenR", 0, 1, 1), P("EyeBallX", -1, 1), P("EyeBallY", -1, 1),
          P("BrowL", -1, 1), P("BrowR", -1, 1), P("MouthOpen", 0, 1),
          # 平常的嘴是一条很浅的弧（神仲 12-20 指定）：素材里画的是微笑，对应 0
          P("MouthForm", -1, 1, MOUTH_REST)]
for s in STRANDS.values():
    params.append(P(s["param"], -1, 1))
    if s["two"]:
        params.append(P(s["param"] + "2", -1, 1))
params += [P("Curl", -1, 1), P("Phones", -1, 1)]

deformers, meshes = [], []
glue = []          # 粘合：关节两侧的网格在接缝处缝在一起

if kind == "bust":
    # —— 半身的身体：Body（重心、倾斜）→ Upper（随呼吸起伏）→ Head（歪头）——
    body = BY_ID["body"]["rect"]
    base_pt = (body[0] + body[2] / 2, body[1] + body[3])          # 画面下沿的中点：身体绕它倾斜
    neck = BY_ID["neck"]["pivot"]
    shift = 0.042 * W
    deformers.append({"id": "Body", "type": "pivot",
                      "axes": [{"param": "BodyX", "keys": [-1, 0, 1]}, {"param": "BodyZ", "keys": [-3, 0, 3]}],
                      "keyforms": [{"origin": [base_pt[0] + shift * x, base_pt[1]], "angle": 0.45 * z}
                                   for z in (-3, 0, 3) for x in (-1, 0, 1)]})
    upper = (neck[0], neck[1])
    deformers.append({"id": "Upper", "type": "pivot", "parent": "Body",
                      "keyforms": [{"origin": [upper[0] - base_pt[0], upper[1] - base_pt[1]]}],
                      "adds": [{"axes": [{"param": "Breath", "keys": [0, 1]}],
                                "keyforms": [{}, {"origin": [0, -0.012 * W]}]}]})
    deformers.append({"id": "Head", "type": "pivot", "parent": "Upper",
                      "axes": [{"param": "HeadZ", "keys": [-5, 0, 5]}],
                      "keyforms": [{"origin": [0, 0], "angle": a} for a in (-5, 0, 5)]})
    HEAD_ORIGIN = upper
    for L in LAYERS:
        lid, order = L["id"], L["order"]
        if role(lid):
            meshes.append(head_mesh(lid, HEAD_ORIGIN, order))
        elif lid == "body":
            pts, m = plain_mesh(lid, "Body", base_pt, order, cells=12)
            # 呼吸：越靠上的地方抬得越多，胸口略微变宽
            lift = []
            for (x, y) in pts:
                up = min(max((body[1] + body[3] - y) / body[3], 0), 1) ** 1.2
                lift += [(x - base_pt[0]) * 0.008 * up, -0.02 * W * up]
            m["adds"].append({"axes": [{"param": "Breath", "keys": [0, 1]}],
                              "keyforms": [{"points": [0.0] * len(lift)}, {"points": lift}]})
            m["adds"].append(torso_turn_add(pts, body))
            meshes.append(m)
        else:   # 脖子、领子、耳机：跟着上半身
            pts, m = plain_mesh(lid, "Upper", upper, order)
            m["adds"].append(torso_turn_add(pts, body))
            if lid.startswith("headphone_") and lid != "headphone_band":
                m["adds"].append(offset_add(pts, "Phones", 0.012 * W, 0))
            meshes.append(m)
    extra_auto = []
else:
    # —— 全身：四肢的关节表沿用 v01；头上各层和所有网格重新生成 ——
    v01 = json.loads(pathlib.Path(sys.argv[5]).read_text(encoding="utf-8"))
    joints = {d["id"]: d for d in v01["deformers"]}
    defaults = {p["id"]: p["default"] for p in v01["params"]}

    def origin_of(did):
        x = y = 0.0
        d = joints[did]
        while d:
            i, stride = 0, 1
            for a in d.get("axes", []):
                keys = a["keys"]
                i += min(range(len(keys)), key=lambda k: abs(keys[k] - defaults[a["param"]])) * stride
                stride *= len(keys)
            x += d["keyforms"][i]["origin"][0]
            y += d["keyforms"][i]["origin"][1]
            d = joints.get(d.get("parent"))
        return x, y

    for d in v01["deformers"]:
        if d["id"] == "Features":
            continue
        if d["id"] == "Head":      # 只留歪头
            strides, s = {}, 1
            for a in d["axes"]:
                strides[a["param"]] = s
                s *= len(a["keys"])
            mid = sum(strides[a["param"]] * (len(a["keys"]) // 2) for a in d["axes"] if a["param"] != "HeadZ")
            z = next(a for a in d["axes"] if a["param"] == "HeadZ")
            d = dict(d, axes=[z], keyforms=[d["keyforms"][mid + k * strides["HeadZ"]] for k in range(len(z["keys"]))])
        deformers.append(d)
    limb_params = [p for p in v01["params"] if p["id"][:-1] in
                   ("Arm", "Elbow", "Wrist", "Thigh", "Knee", "Ankle", "Foot", "Lift")]
    params += limb_params

    # 每个图层挂在哪个关节上
    PARENT = {"hips": "Hips", "waist": "Hips", "body": "Chest", "neck": "Neck", "collar": "Breathing",
              "headphone_band": "Headset", "headphone_L": "Headset", "headphone_R": "Headset", "bracelet": "WristR"}
    for s in ("L", "R"):
        PARENT.update({f"upper_arm_{s}": f"Shoulder{s}", f"forearm_{s}": f"Elbow{s}", f"sleeve_{s}": f"Elbow{s}",
                       f"hand_{s}": f"Wrist{s}", f"thigh_{s}": f"Thigh{s}", f"shin_{s}": f"Knee{s}",
                       f"ankle_{s}": f"Ankle{s}", f"foot_{s}": f"Foot{s}"})
    # 靠近关节的一小段不跟着转（留在上一段肢体里面）：(关节参数, 过渡带的长度)
    # 袖口那一团也要处理：它挂在手肘上，上沿却应该留在上臂里，否则弯手肘时内侧会裂开一个口子
    BLEND = {"shin": ("Knee", 0.2 * W), "forearm": ("Elbow", 0.12 * W), "sleeve": ("Elbow", 0.3 * W),
             # 肩、髋、腕、踝也一样：靠近关节的一小段留在上一段里，不再是整块硬板绕着关节转
             "upper_arm": ("Arm", 0.3 * W), "thigh": ("Thigh", 0.3 * W), "hand": ("Wrist", 0.12 * W),
             "ankle": ("Ankle", 0.14 * W), "foot": ("Foot", 0.1 * W)}
    TORSO = ("body", "collar", "neck", "headphone_band", "headphone_L", "headphone_R")
    # 前臂伸过手腕的那一小截跟着手转：否则手一弯，前臂末端的轮廓线会和手的轮廓线错开一个小台阶
    # 大腿伸过膝盖的那一截也一样跟着小腿转：否则弯膝盖时大腿下沿会在小腿上错开，看得出是两张图
    FOLLOW = {"forearm": "Wrist", "thigh": "Knee"}          # 图层 → 它末端的关节
    FOLLOW_BAND = {"forearm": "hand", "thigh": "shin"}      # 用哪个图层的过渡带宽度
    HEAD_ORIGIN = origin_of("Head")
    PTS = {}       # 每个身体图层的顶点（画布坐标），配粘合的顶点对用
    for L in LAYERS:
        lid, order = L["id"], L["order"]
        if role(lid):
            meshes.append(head_mesh(lid, HEAD_ORIGIN, order))
            continue
        parent = PARENT[lid]
        o = origin_of(parent)
        pts, m = plain_mesh(lid, parent, o, order, cells=12 if lid in ("body", "hips") else 9)
        PTS[lid] = pts
        stem, side = (lid[:-2], lid[-1]) if lid[-2:] in ("_L", "_R") else (lid, "")
        if stem in BLEND:
            pname, band = BLEND[stem]
            axes = joints[parent]["axes"]
            ai = next(i for i, a in enumerate(axes) if a["param"] == pname + side)
            keys = axes[ai]["keys"]
            # 这根轴各个关键值对应的角度（别的轴取第一个关键值；第 0 根轴变化最快）
            step = 1
            for a in axes[:ai]:
                step *= len(a["keys"])
            angles = [joints[parent]["keyforms"][k * step].get("angle", 0) for k in range(len(keys))]
            m["adds"].append(joint_blend_add(pts, o, pname + side, keys, band, angles=angles))
        if stem == "thigh":
            # 抬腿是整条大腿往上平移：靠近髋关节的那一段同样要留在胯部里面不动，否则大腿上端会从胯部侧面顶出来
            jd = joints[parent]
            lift, n = jd["axes"][1], len(jd["axes"][0]["keys"])
            rise = jd["keyforms"][n]["origin"][1] - jd["keyforms"][0]["origin"][1]
            stay = []
            for (x, y) in pts:
                u = min(max((o[1] - y) / BLEND["thigh"][1], 0.0), 1.0)
                stay += [0.0, -rise * u * u * (3 - 2 * u)]
            m["adds"].append({"axes": [{"param": lift["param"], "keys": list(lift["keys"])}],
                              "keyforms": [{"points": [0.0] * len(stay)}, {"points": stay}]})
        if stem in FOLLOW:
            # 这一段伸过下一个关节的那一小截跟着下一段转（和下一段的 BLEND 用同一个过渡带）
            child = FOLLOW[stem] + side
            caxis = joints[child]["axes"][0]
            cangles = [k.get("angle", 0) for k in joints[child]["keyforms"]][:len(caxis["keys"])]
            m["adds"].append(joint_follow_add(pts, origin_of(child), caxis["param"], caxis["keys"],
                                              BLEND[FOLLOW_BAND[stem]][1], angles=cangles))
        if lid == "hips":
            # 胯部压在两条大腿上面：它伸过髋关节的下沿要分左右跟着各自的大腿走（转动和抬腿都跟），
            # 否则大腿一动，胯部下沿的轮廓线和裤缝就和大腿错开。中线不动，越靠外侧跟得越多。
            cx, band = origin_of("Hips")[0], BLEND["thigh"][1]
            for sd in ("L", "R"):
                jd, (jx, jy) = joints["Thigh" + sd], origin_of("Thigh" + sd)
                rot, lift = jd["axes"][0], jd["axes"][1]
                n = len(rot["keys"])
                degs = [k.get("angle", 0) for k in jd["keyforms"][:n]]
                rise = jd["keyforms"][n]["origin"][1] - jd["keyforms"][0]["origin"][1]

                def weight(x, y):
                    u = min(max((jy - y) / band, 0.0), 1.0)
                    v = min(max((x - cx) / (jx - cx), 0.0), 1.0)
                    return (1 - u * u * (3 - 2 * u)) * v * v * (3 - 2 * v)
                kfs = []
                for deg in degs:
                    out = []
                    for (x, y) in pts:
                        dx, dy, a = x - jx, y - jy, math.radians(deg * weight(x, y))
                        out += [dx * math.cos(a) - dy * math.sin(a) - dx, dx * math.sin(a) + dy * math.cos(a) - dy]
                    kfs.append({"points": out})
                m["adds"].append({"axes": [{"param": rot["param"], "keys": list(rot["keys"])}], "keyforms": kfs})
                m["adds"].append({"axes": [{"param": lift["param"], "keys": list(lift["keys"])}],
                                  "keyforms": [{"points": [0.0] * (2 * len(pts))},
                                               {"points": [c for (x, y) in pts for c in (0.0, rise * weight(x, y))]}]})
        if lid in TORSO:
            m["adds"].append(torso_turn_add(pts, BY_ID["body"]["rect"]))
        if lid == "body":   # 呼吸时胸口略微鼓起（整体的上下起伏由 Breathing 关节负责）
            r = L["rect"]
            puff = []
            for (x, y) in pts:
                up = min(max((r[1] + r[3] - y) / r[3], 0), 1)
                bell = up * (1 - up) * 4
                puff += [(x - (r[0] + r[2] / 2)) * 0.015 * bell, 0.0]
            m["adds"].append({"axes": [{"param": "Breath", "keys": [0, 1]}],
                              "keyforms": [{"points": [0.0] * len(puff)}, {"points": puff}]})
        meshes.append(m)
    # 关节两侧的图层在接缝处缝在一起：(不动的一侧, 跟着转的一侧, 关节, 影响半径)
    # 关节过渡（BLEND）让靠近关节的一段少转一些，粘合再把两边的轮廓对齐，弯到头时接缝处不出台阶
    if GLUE_ON:
        # 膝盖试过，接缝本来就好，粘了反而在褶子上多一道折痕，所以不粘
        for a, b, joint, radius, w in (("upper_arm", "sleeve", "Elbow", ELBOW_GLUE * W, 0.4), ("body", "upper_arm", "Shoulder", 0.55 * W, 0.2)):
            for side in ("L", "R"):
                na, nb = (a if a == "body" else f"{a}_{side}"), f"{b}_{side}"
                for strength, pairs in glue_pairs(PTS[na], PTS[nb], origin_of(joint + side), radius, w=w, max_dist=0.16 * W):
                    glue.append({"a": na, "b": nb, "strength": strength, "pairs": pairs})
    extra_auto = []

# —— 颜色随参数变化 ——
# Flush：皮肤泛红（害羞、生气）；Pale：皮肤发白发青（惊吓）；Shade：整个人变暗偏冷（走进阴影）
# 嘴和眼皮的图层里带着一圈肤色，要跟着脸一起变，否则会在脸上留下一块没变色的补丁
SKIN = ("face", "ear_", "neck", "nose", "hand_", "mouth_", "eyelid_", "eye_closed_")
params += [P("Flush", 0, 1), P("Pale", 0, 1), P("Shade", 0, 1)]
tint = lambda param, **end: {"axes": [{"param": param, "keys": [0, 1]}], "keyforms": [{}, end]}
for m in meshes:
    m.setdefault("colors", [])
    if m["id"].startswith(SKIN):
        # 有独立的腮红层时，整张脸只带很轻的一点红；没有的话（旧素材）整张脸一起变红
        flush = [255, 240, 238] if "blush" in BY_ID else [255, 214, 214]
        m["colors"] += [tint("Flush", multiply=flush), tint("Pale", multiply=[226, 236, 250], screen=[10, 14, 24])]
    m["colors"].append(tint("Shade", multiply=[132, 144, 186]))

# —— 元音口型：五个元音各自的“张多大、嘴角往哪边” ——
# 素材只有一套嘴，所以用 开合 + 嘴角 两个参数来区分：あ 张大，い 咧开，う 撅起，え 半开略咧，お 张圆
VOWEL = {"a": (0.85, 0.0), "i": (0.3, 0.9), "u": (0.28, -0.9), "e": (0.5, 0.5), "o": (0.7, -0.6)}
for v, (opening, form) in VOWEL.items():
    extra_auto.append({"type": "vowel", "vowel": v, "param": "MouthOpen", "value": opening})
    if form:
        extra_auto.append({"type": "vowel", "vowel": v, "param": "MouthForm", "value": form})

# —— 姿势切换和材质的例子：发夹可以戴上、摘下（交叉淡化），并且用自定义着色器加一道扫过的高光 ——
groups = [{"id": "hairpin"}]
poses = [{"id": "hairpin", "groups": ["hairpin"], "default": "hairpin", "fade": 0.35}]
materials = [{"id": "pin_shine", "shader": "sweep", "params": [3.0, 0.3, 0.5]}]   # 条纹密度、速度、亮度
for m in meshes:
    if m["id"] == "hairpin_star":
        m["group"] = "hairpin"
        m["material"] = "pin_shine"

# —— 点击区域和自定义数据 ——
HIT = {"face": "head", "body": "body", "hairpin_star": "hairpin"}
for m in meshes:
    if m["id"] in HIT:
        m["hit"] = HIT[m["id"]]
USER = {"character": "Morphe", "rig": "v04", "kind": kind}

# —— 物理：每束头发一条摆锤链 ——
DRIVE = [{"param": "HeadX", "weight": 30}, {"param": "HeadZ", "weight": 20},
         {"param": "BodyX", "weight": 45}, {"param": "BodyZ", "weight": 12}]


def chain(s):
    outs = [{"param": s["param"], "link": 1, "scale": s["scale"]}]
    if s.get("two"):
        outs.append({"param": s["param"] + "2", "link": 2, "scale": s["scale"] * 0.55, "relative": True})
    return {"id": s["param"], "links": 2 if s.get("two") else 1, "length": 100, "period": s["period"],
            "damping": s["damping"], "wind": s["wind"], "inputs": DRIVE, "outputs": outs}


physics = [chain(s) for s in STRANDS.values()] + [chain(CURL)]
physics.append({"id": "Phones", "links": 1, "length": 100, "period": 0.7, "damping": 4.0, "wind": 0,
                "inputs": [{"param": "BodyX", "weight": 45}, {"param": "BodyZ", "weight": 12}],
                "outputs": [{"param": "Phones", "link": 1, "scale": 1.6}]})

auto = [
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
] + extra_auto

# —— 动作：几个头部的小动作。只写了头、眉、眼、嘴的曲线，所以和身体的待机、头发物理互不干扰 ——
S = "smooth"
both = lambda name, keys: [{"param": name + "L", "keys": keys}, {"param": name + "R", "keys": keys}]
motions = [
    {"id": "nod", "duration": 1.3, "fade_in": 0.15, "fade_out": 0.3,
     "curves": [{"param": "HeadY", "keys": [[0, 0, S], [0.28, 0.75, S], [0.55, -0.08, S], [0.82, 0.5, S], [1.3, 0]]},
                *both("Brow", [[0, 0, S], [0.3, -0.2, S], [1.3, 0]])],
     "events": [{"time": 0.28, "name": "nod_down"}]},
    {"id": "shake", "duration": 1.7, "fade_in": 0.15, "fade_out": 0.35,
     "curves": [{"param": "HeadX", "keys": [[0, 0, S], [0.3, -0.62, S], [0.68, 0.62, S], [1.02, -0.42, S], [1.32, 0.25, S], [1.7, 0]]},
                {"param": "HeadZ", "keys": [[0, 0, S], [0.3, -1.2, S], [0.68, 1.2, S], [1.02, -0.8, S], [1.7, 0]]},
                *both("EyeOpen", [[0, 1, S], [0.35, 0.72, S], [1.3, 0.72, S], [1.7, 1]]),
                *both("Brow", [[0, 0, S], [0.35, 0.35, S], [1.7, 0]])]},
    {"id": "tilt", "duration": 2.2, "fade_in": 0.25, "fade_out": 0.4,
     "curves": [{"param": "HeadZ", "keys": [[0, 0, S], [0.45, 4.2, S], [1.6, 3.8, S], [2.2, 0]]},
                {"param": "HeadX", "keys": [[0, 0, S], [0.5, 0.18, S], [2.2, 0]]},
                {"param": "BrowL", "keys": [[0, 0, S], [0.45, -0.6, S], [1.6, -0.6, S], [2.2, 0]]},
                {"param": "BrowR", "keys": [[0, 0, S], [0.45, 0.15, S], [2.2, 0]]},
                {"param": "EyeBallY", "keys": [[0, 0, S], [0.6, -0.35, S], [1.5, -0.35, S], [2.2, 0]]}]},
    {"id": "startle", "duration": 1.2, "fade_in": 0.05, "fade_out": 0.35,
     "curves": [{"param": "HeadY", "keys": [[0, 0, S], [0.12, -0.55, S], [0.7, -0.3, S], [1.2, 0]]},
                {"param": "BodyX", "keys": [[0, 0, S], [0.14, -0.22, S], [1.2, 0]]},
                *both("Brow", [[0, 0, S], [0.1, -0.9, S], [0.8, -0.6, S], [1.2, 0]]),
                {"param": "MouthOpen", "keys": [[0, 0, S], [0.12, 0.55, S], [0.6, 0.3, S], [1.2, 0]]}],
     "events": [{"time": 0.1, "name": "gasp"}]},
    {"id": "look_around", "duration": 4.0, "fade_in": 0.3, "fade_out": 0.5,
     "curves": [{"param": "HeadX", "keys": [[0, 0, S], [0.9, -0.7, S], [1.7, -0.7, S], [2.7, 0.7, S], [3.4, 0.7, S], [4.0, 0]]},
                {"param": "EyeBallX", "keys": [[0, 0, S], [0.5, -0.8, S], [1.7, -0.8, S], [2.2, 0.8, S], [3.4, 0.8, S], [4.0, 0]]},
                {"param": "HeadY", "keys": [[0, 0, S], [0.9, -0.15, S], [2.7, 0.1, S], [4.0, 0]]}]},
]
expressions = [
    {"id": "happy", "fade": 0.3, "items": [{"param": "Flush", "mode": "add", "value": 0.35},
                                            {"param": "MouthForm", "mode": "add", "value": -MOUTH_REST},   # 平常 → 微笑（正好回到素材原样的嘴，神仲确认这个是微笑）
                                            {"param": "EyeOpenL", "mode": "multiply", "value": 0.7},
                                            {"param": "EyeOpenR", "mode": "multiply", "value": 0.7},
                                            {"param": "BrowL", "mode": "add", "value": -0.3},
                                            {"param": "BrowR", "mode": "add", "value": -0.3},
                                            {"param": "EyeBallY", "mode": "add", "value": 0.12}]},
    {"id": "surprised", "fade": 0.15, "items": [{"param": "Pale", "mode": "add", "value": 0.7},
                                                 {"param": "MouthForm", "mode": "add", "value": 0.0},
                                                 {"param": "BrowL", "mode": "add", "value": -0.85},
                                                 {"param": "BrowR", "mode": "add", "value": -0.85},
                                                 {"param": "MouthOpen", "mode": "add", "value": 0.32}]},
    {"id": "sleepy", "fade": 0.6, "items": [{"param": "MouthForm", "mode": "add", "value": -0.1},
                                             {"param": "EyeOpenL", "mode": "multiply", "value": 0.42},
                                             {"param": "EyeOpenR", "mode": "multiply", "value": 0.42},
                                             {"param": "BrowL", "mode": "add", "value": 0.4},
                                             {"param": "BrowR", "mode": "add", "value": 0.4},
                                             {"param": "HeadY", "mode": "add", "value": 0.3},
                                             {"param": "EyeBallY", "mode": "add", "value": 0.3}]},
    {"id": "shy", "fade": 0.5, "items": [{"param": "Flush", "mode": "add", "value": 1.0},
                                          {"param": "MouthForm", "mode": "add", "value": -0.6 * MOUTH_REST},   # 抿着嘴的一点点笑
                                          {"param": "EyeBallY", "mode": "add", "value": 0.35},
                                          {"param": "EyeBallX", "mode": "add", "value": -0.3},
                                          {"param": "HeadY", "mode": "add", "value": 0.2},
                                          {"param": "EyeOpenL", "mode": "multiply", "value": 0.8},
                                          {"param": "EyeOpenR", "mode": "multiply", "value": 0.8},
                                          {"param": "BrowL", "mode": "add", "value": -0.15},
                                          {"param": "BrowR", "mode": "add", "value": -0.15}]},
    {"id": "angry", "fade": 0.3, "items": [{"param": "Flush", "mode": "add", "value": 0.6},
                                            {"param": "MouthForm", "mode": "add", "value": -1 - MOUTH_REST},   # 平常 → 撇嘴（到 -1）
                                            {"param": "BrowL", "mode": "add", "value": 0.8},
                                            {"param": "BrowR", "mode": "add", "value": 0.8},
                                            {"param": "EyeOpenL", "mode": "multiply", "value": 0.82},
                                            {"param": "EyeOpenR", "mode": "multiply", "value": 0.82}]},
    {"id": "serious", "fade": 0.3, "items": [{"param": "MouthForm", "mode": "add", "value": -0.25},
                                              {"param": "BrowL", "mode": "add", "value": 0.65},
                                              {"param": "BrowR", "mode": "add", "value": 0.65},
                                              {"param": "EyeOpenL", "mode": "multiply", "value": 0.86},
                                              {"param": "EyeOpenR", "mode": "multiply", "value": 0.86}]},
]

if os.environ.get("MORPHE_TEST_CULL"):     # 只用于检查背面剔除：头上的网格全部打开剔除；值为 2 时再把头左右翻转
    for m in meshes:
        if m.get("parent") == "Head":
            m["cull"] = True
    if os.environ["MORPHE_TEST_CULL"] == "2":
        next(d for d in deformers if d["id"] == "Head")["flip_x"] = True

model = {"canvas": {"width": meta["canvas"]["width"], "height": meta["canvas"]["height"]}, "textures": 1,
         "params": params, "deformers": deformers, "meshes": meshes, "physics": physics, "auto": auto,
         "motions": motions, "expressions": expressions, "glue": glue, "user": USER,
         "groups": groups, "poses": poses, "materials": materials}
pathlib.Path(sys.argv[3]).write_text(json.dumps(model), encoding="utf-8")
atlas_img.save(sys.argv[4])
info = {"kind": kind, "faceWidth": W, "head": [head.cx, head.cy], "layers": {l["id"]: l.get("name", "") for l in LAYERS}}
pathlib.Path(sys.argv[3]).with_suffix(".info.json").write_text(json.dumps(info, ensure_ascii=False), encoding="utf-8")
print(f"{kind}: 图层 {len(LAYERS)}，网格 {len(meshes)}，顶点 {sum(len(m['uvs']) // 2 for m in meshes)}，"
      f"参数 {len(params)}，变形器 {len(deformers)}，物理链 {len(physics)}，粘合 {sum(len(g['pairs']) for g in glue)} 对；脸宽 {W:.0f}，图集 {ATLAS_SIZE}")
