#!/usr/bin/env python3
"""生成演示用的占位角色：一张程序画的贴图 + 手写规则算出的模型 JSON。

只为了在没有正式立绘时验证核心和绘制层。这里的“按深度做 3D 旋转”也是
之后自动绑定（docs/FEATURES.md 的 G4、G5）的雏形。

用法： python3 demo/make_placeholder.py out.json out.png
"""
import json
import math
import sys

from PIL import Image, ImageDraw

CANVAS = 1024
HEAD = (512.0, 430.0)      # 头的中心
PIVOT = (512.0, 640.0)     # 头绕着转的点（脖子根）
RADIUS = 230.0             # 把头当成球时的半径
AX = [-20.0, 0.0, 20.0]    # 头左右
AY = [-15.0, 0.0, 15.0]    # 头上下
SS = 3                     # 画贴图时的放大倍数（缩回去就是抗锯齿）

SKIN, SKIN_SHADE = (244, 211, 189), (226, 186, 164)
HAIR, HAIR_LIGHT = (62, 48, 44), (92, 72, 64)
LINE = (44, 32, 32)

# 名字: (图集里的位置 x, y, 宽, 高)
TILES = {
    "hair_back": (0, 0, 480, 560),
    "face": (480, 0, 400, 460),
    "hair_front": (0, 560, 440, 300),
    "body": (440, 560, 520, 300),
    "neck": (890, 0, 110, 150),
    "eye_white": (890, 160, 100, 70),
    "iris": (890, 240, 64, 64),
    "lash": (890, 314, 110, 30),
    "brow": (890, 354, 100, 20),
    "nose": (890, 384, 24, 24),
    "mouth": (890, 418, 90, 60),
}


def draw_atlas(path):
    img = Image.new("RGBA", (CANVAS * SS, CANVAS * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def box(name, pad=3):
        x, y, w, h = TILES[name]
        return [(x + pad) * SS, (y + pad) * SS, (x + w - pad) * SS, (y + h - pad) * SS]

    def pt(name, u, v):
        x, y, w, h = TILES[name]
        return ((x + u * w) * SS, (y + v * h) * SS)

    # 后发：一大团，下摆略尖
    d.ellipse(box("hair_back"), fill=HAIR)
    d.polygon([pt("hair_back", 0.06, 0.5), pt("hair_back", 0.94, 0.5),
               pt("hair_back", 0.86, 0.98), pt("hair_back", 0.14, 0.98)], fill=HAIR)
    # 脸
    d.ellipse(box("face"), fill=SKIN)
    d.ellipse([pt("face", 0.12, 0.62), pt("face", 0.34, 0.76)], fill=(246, 190, 178))
    d.ellipse([pt("face", 0.66, 0.62), pt("face", 0.88, 0.76)], fill=(246, 190, 178))
    # 刘海：上半个椭圆 + 锯齿状的下沿
    x0, y0, x1, y1 = box("hair_front")
    d.pieslice([x0, y0, x1, y1 + (y1 - y0)], 180, 360, fill=HAIR)
    teeth = [pt("hair_front", 0.01, 0.97)]
    n = 7
    for i in range(n):
        teeth.append(pt("hair_front", (i + 0.5) / n, 0.99 if i % 2 else 0.86))
        teeth.append(pt("hair_front", (i + 1) / n - 0.01, 0.62))
    teeth += [pt("hair_front", 0.99, 0.97), pt("hair_front", 0.99, 0.55), pt("hair_front", 0.01, 0.55)]
    d.polygon(teeth, fill=HAIR)
    d.arc([pt("hair_front", 0.2, 0.12), pt("hair_front", 0.8, 0.9)], 200, 340, fill=HAIR_LIGHT, width=6 * SS)
    # 身体
    d.rounded_rectangle([pt("body", 0.02, 0.18), pt("body", 0.98, 1.4)], radius=90 * SS, fill=(223, 228, 234))
    d.polygon([pt("body", 0.36, 0.18), pt("body", 0.5, 0.5), pt("body", 0.64, 0.18)], fill=SKIN_SHADE)
    d.line([pt("body", 0.36, 0.18), pt("body", 0.5, 0.5), pt("body", 0.64, 0.18)], fill=(180, 190, 204), width=5 * SS)
    # 脖子
    d.rounded_rectangle(box("neck"), radius=20 * SS, fill=SKIN_SHADE)
    # 眼白、眼珠
    d.ellipse(box("eye_white"), fill=(255, 255, 255))
    d.ellipse(box("iris", 2), fill=(63, 127, 191))
    d.ellipse([pt("iris", 0.3, 0.3), pt("iris", 0.7, 0.7)], fill=(24, 40, 70))
    d.ellipse([pt("iris", 0.56, 0.2), pt("iris", 0.76, 0.4)], fill=(255, 255, 255))
    # 睫毛（一道向上拱的粗线）、眉毛、鼻子
    lx, ly, lw, lh = TILES["lash"]
    d.arc([(lx + 4) * SS, (ly + 5) * SS, (lx + lw - 4) * SS, (ly + lh * 2.6) * SS], 200, 340, fill=LINE, width=8 * SS)
    d.rounded_rectangle(box("brow", 4), radius=6 * SS, fill=HAIR)
    d.ellipse(box("nose", 6), fill=SKIN_SHADE)
    # 嘴（张开的样子；闭嘴靠压扁）
    d.ellipse(box("mouth"), fill=(140, 47, 57))
    d.ellipse([pt("mouth", 0.25, 0.55), pt("mouth", 0.75, 1.1)], fill=(217, 112, 122))
    d.rectangle([pt("mouth", 0.3, 0.06), pt("mouth", 0.7, 0.2)], fill=(250, 250, 250))
    # 嘴的椭圆外面不该有颜色：用椭圆当蒙版裁一次
    mx0, my0, mx1, my1 = box("mouth")
    mask = Image.new("L", img.size, 255)
    md = ImageDraw.Draw(mask)
    x, y, w, h = TILES["mouth"]
    md.rectangle([x * SS, y * SS, (x + w) * SS, (y + h) * SS], fill=0)
    md.ellipse([mx0, my0, mx1, my1], fill=255)
    img.putalpha(Image.composite(img.getchannel("A"), Image.new("L", img.size, 0), mask))

    img.resize((CANVAS, CANVAS), Image.LANCZOS).save(path)


def grid(name, cx, cy, n):
    """在画布上以 (cx, cy) 为中心铺一张 n×n 的网格，返回 (点, uv, 索引)。"""
    tx, ty, w, h = TILES[name]
    pts, uvs, idx = [], [], []
    for j in range(n + 1):
        for i in range(n + 1):
            u, v = i / n, j / n
            pts.append((cx - w / 2 + u * w, cy - h / 2 + v * h))
            uvs += [(tx + u * w) / CANVAS, (ty + v * h) / CANVAS]
    for j in range(n):
        for i in range(n):
            a = j * (n + 1) + i
            b, c, e = a + 1, a + n + 1, a + n + 2
            idx += [a, b, c, b, e, c]
    return pts, uvs, idx


def turn(x, y, ax, ay, depth, curved):
    """把头上的一个点当作球面上的点，绕头的中心转 (ax, ay) 度，再投影回平面。

    球面的起伏按 0.6 压扁（真按球算，五官的移动会夸张）。
    depth：这一层比球面高出（正）或缩进（负）多少像素；curved=False 表示平的层。
    返回相对头部轴心 PIVOT 的坐标。
    """
    dx, dy = x - HEAD[0], y - HEAD[1]
    z = depth
    if curved:
        z += 0.6 * math.sqrt(max(RADIUS * RADIUS - dx * dx - 0.6 * dy * dy, 0.0))
    a, b = math.radians(ax), math.radians(ay)
    nx = dx * math.cos(a) + z * math.sin(a)
    ny = dy * math.cos(b) - z * math.sin(b)
    return nx + HEAD[0] - PIVOT[0], ny + HEAD[1] - PIVOT[1]


def head_keyforms(pts, depth, curved, order, shapes=(None,)):
    """按 [可选的第 0 根轴, AngleX, AngleY] 的顺序生成关键形状。

    shapes：第 0 根轴上每个关键值对应的“改形函数”，None 表示不改。
    """
    out = []
    for ay in AY:
        for ax in AX:
            for shape in shapes:
                flat = []
                for (x, y) in pts:
                    if shape:
                        x, y = shape(x, y)
                    flat += turn(x, y, ax, ay, depth, curved)
                out.append({"opacity": 1, "order": order, "points": flat})
    return out


AXES_HEAD = [{"param": "AngleX", "keys": AX}, {"param": "AngleY", "keys": AY}]


def head_mesh(id_, tile, cx, cy, n, depth, curved, order, extra_axis=None, shapes=(None,), **kw):
    pts, uvs, idx = grid(tile, cx, cy, n)
    axes = ([extra_axis] if extra_axis else []) + AXES_HEAD
    m = {"id": id_, "parent": "head", "uvs": uvs, "indices": idx, "axes": axes,
         "keyforms": head_keyforms(pts, depth, curved, order, shapes)}
    m.update(kw)
    return m


def squash_y(cy, factor):
    return lambda x, y: (x, cy + (y - cy) * factor)


def build():
    meshes = []
    deformers = [{
        "id": "head", "type": "pivot",
        "axes": [{"param": "AngleZ", "keys": [-20, 0, 20]}, {"param": "Breath", "keys": [0, 1]}],
        "keyforms": [{"origin": [PIVOT[0], PIVOT[1] - 3 * br], "angle": z}
                     for br in (0, 1) for z in (-20, 0, 20)],
    }]

    # 身体和脖子不跟头转
    pts, uvs, idx = grid("body", 512, 870, 4)
    body_kf = []
    for br in (0, 1):
        flat = []
        for (x, y) in pts:
            v = (y - 720) / 300
            flat += [512 + (x - 512) * (1 + 0.012 * br * (1 - v)), y - 6 * br * (1 - v)]
        body_kf.append({"order": 150, "points": flat})
    meshes.append({"id": "body", "uvs": uvs, "indices": idx,
                   "axes": [{"param": "Breath", "keys": [0, 1]}], "keyforms": body_kf})
    pts, uvs, idx = grid("neck", 512, 660, 1)
    meshes.append({"id": "neck", "uvs": uvs, "indices": idx,
                   "keyforms": [{"order": 200, "points": [c for p in pts for c in p]}]})

    meshes.append(head_mesh("hair_back", "hair_back", 512, 470, 6, -60, False, 100))
    meshes.append(head_mesh("face", "face", 512, 440, 8, 0, True, 300))

    eye_axis = {"param": "EyeOpen", "keys": [0, 1]}
    for side, sx in (("L", -85), ("R", 85)):
        ex, ey = 512 + sx, 468
        meshes.append(head_mesh(f"eye_white_{side}", "eye_white", ex, ey, 2, 4, True, 400,
                                eye_axis, (squash_y(ey, 0.05), None)))
        # 眼珠挂在自己的轴心上：轴心的位置 = 眼球转动 + 头的转动
        kf = []
        for eby in (-1, 0, 1):
            for ebx in (-1, 0, 1):
                for ay in AY:
                    for ax in AX:
                        ox, oy = turn(ex + ebx * 14, ey + eby * 8, ax, ay, 6, True)
                        kf.append({"origin": [ox, oy]})
        deformers.append({
            "id": f"eyeball_{side}", "type": "pivot", "parent": "head",
            "axes": AXES_HEAD + [{"param": "EyeBallX", "keys": [-1, 0, 1]},
                                 {"param": "EyeBallY", "keys": [-1, 0, 1]}],
            "keyforms": kf})
        pts, uvs, idx = grid("iris", 0, 0, 1)
        meshes.append({"id": f"iris_{side}", "parent": f"eyeball_{side}", "uvs": uvs, "indices": idx,
                       "masks": [f"eye_white_{side}"],
                       "keyforms": [{"order": 410, "points": [c for p in pts for c in p]}]})
        # 睫毛：闭眼时落到眼睛中线
        meshes.append(head_mesh(f"lash_{side}", "lash", ex, ey - 30, 2, 10, True, 420,
                                eye_axis, (lambda x, y: (x, y + 32), None)))
        meshes.append(head_mesh(f"brow_{side}", "brow", ex, ey - 62, 1, 10, True, 430))

    meshes.append(head_mesh("nose", "nose", 512, 512, 1, 30, True, 440))
    meshes.append(head_mesh("mouth", "mouth", 512, 566, 2, 6, True, 450,
                            {"param": "MouthOpen", "keys": [0, 1]},
                            (lambda x, y: (512 + (x - 512) * 0.8, 566 + (y - 566) * 0.1), None)))
    meshes.append(head_mesh("hair_front", "hair_front", 512, 285, 8, 25, True, 500))

    return {
        "canvas": {"width": CANVAS, "height": CANVAS},
        "textures": 1,
        "params": [
            {"id": "AngleX", "min": -20, "max": 20, "default": 0},
            {"id": "AngleY", "min": -15, "max": 15, "default": 0},
            {"id": "AngleZ", "min": -20, "max": 20, "default": 0},
            {"id": "EyeOpen", "min": 0, "max": 1, "default": 1},
            {"id": "EyeBallX", "min": -1, "max": 1, "default": 0},
            {"id": "EyeBallY", "min": -1, "max": 1, "default": 0},
            {"id": "MouthOpen", "min": 0, "max": 1, "default": 0},
            {"id": "Breath", "min": 0, "max": 1, "default": 0},
        ],
        "deformers": deformers,
        "meshes": meshes,
    }


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf-8") as f:
        json.dump(build(), f)
    draw_atlas(sys.argv[2])
