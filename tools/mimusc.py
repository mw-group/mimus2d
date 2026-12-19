#!/usr/bin/env python3
"""mimusc —— 把 JSON 模型描述编译成二进制 .mimus（格式见 docs/FORMAT.md）。

用法： python3 tools/mimusc.py model.json model.mimus

JSON 字段：
{
  "canvas":   {"width": 1024, "height": 1024, "origin": [0, 0], "ppu": 1},
  "textures": 1,
  "params":   [{"id": "EyeOpenL", "min": 0, "max": 1, "default": 1}],
  "groups":   [{"id": "face", "parent": null, "opacity": 1}],
  "deformers": [
    {"id": "head", "type": "pivot", "parent": null, "group": null,
     "axes": [{"param": "HeadZ", "keys": [-10, 0, 10]}],
     "keyforms": [{"opacity": 1, "origin": [512, 600], "angle": -10, "scale": 1}, ...]},
    {"id": "faceGrid", "type": "lattice", "parent": "head", "cols": 2, "rows": 2,
     "axes": [...],
     "keyforms": [{"opacity": 1, "points": [x0, y0, x1, y1, ...]}]}
  ],
  "meshes": [
    {"id": "eyeL", "parent": "faceGrid", "group": "face", "texture": 0,
     "blend": "normal", "mask_inverted": false, "masks": ["eyeWhiteL"],
     "multiply": [255, 255, 255, 255], "screen": [0, 0, 0, 0],
     "uvs": [...], "indices": [...],
     "axes": [...],
     "keyforms": [{"opacity": 1, "order": 500, "points": [...]}]}
  ]
}

"axes" 可以省略（= 只有一个关键形状）。关键形状的排列：第 0 根轴变化最快。

物理和自动行为（顶层字段，都可以省略）：
  "physics": [{"id": "hairLongL", "links": 2, "length": 100, "period": 1.3, "damping": 1.5, "wind": 1,
               "inputs":  [{"param": "HeadX", "weight": 40}],
               "outputs": [{"param": "HairLongL", "link": 1, "scale": 1},
                           {"param": "HairLongL2", "link": 2, "scale": 1, "relative": true}]}]
    一条摆锤链。inputs：参数走到头时把链的上端带着移动多少（和 length 同一单位）。
    period：这条链自己来回晃一次的秒数（越大越慢、越“重”）。damping：越大停得越快。
    outputs：第几节的偏移写回哪个参数；relative = 取比上一节多弯了多少。
  "auto": [{"type": "blink", "param": "EyeOpenL", "min": 2.2, "max": 5.5, "double": 0.18},
           {"type": "breath", "param": "Breath", "amount": 1, "period": 3.7},
           {"type": "look", "param": "EyeBallX", "x": 1, "y": 0, "speed": 24, "damping": 0.95},
           {"type": "lip", "param": "MouthOpen", "gain": 1, "speed": 46}]

动作和表情（顶层字段，都可以省略）：
  "motions": [{"id": "nod", "duration": 1.2, "loop": false, "fade_in": 0.3, "fade_out": 0.3,
               "curves": [{"param": "HeadY", "keys": [[0, 0, "smooth"], [0.4, 0.8, "smooth"], [1.2, 0]]},
                          {"group": "armsUp", "keys": [[0, 1]]},
                          {"model": true, "keys": [[0, 0], [0.5, 1]], "fade_in": 0, "fade_out": 0}],
               "events": [{"time": 0.4, "name": "nod_down"}]}]
    curves：每条控制一个目标——参数（param）、组的透明度（group）或模型整体透明度（model）。
    keys：[时间, 值] 或 [时间, 值, 类型]。类型说的是“从这个点到下一个点”怎么走：
      "linear" 直线（默认）、"step" 保持到下一个点再跳、"smooth" 慢起慢停、
      "bezier" 自己给控制点：[时间, 值, "bezier", c1时间, c1值, c2时间, c2值]。
    fade_in / fade_out：动作开始和结束时用多少秒渐入渐出；曲线上也可以单独写，覆盖动作的。
    一个动作只影响它有曲线的那些目标。
  "expressions": [{"id": "smile", "fade": 0.3,
                   "items": [{"param": "MouthForm", "mode": "add", "value": 0.6},
                             {"param": "EyeOpenL", "mode": "multiply", "value": 0.7},
                             {"param": "Blush", "mode": "override", "value": 1}]}]

1.6 增加的写法：
  "poses": [{"id": "arms", "groups": ["armsDown", "armsUp"], "default": "armsDown", "fade": 0.3}]
      姿势切换：这几个组同一时间只显示一个，切换时交叉淡化。default 写 null = 一开始都不显示。
  "auto" 里： {"type": "vowel", "vowel": "a", "param": "MouthOpen", "value": 0.9}
      元音口型：发这个元音时给参数加多少。同一个元音可以写多条（开合、嘴角……各一条）。
  "materials": [{"id": "shine", "shader": "sweep", "params": [0.4, 1.5]}]，网格上 "material": "shine"
      材质：着色器的名字和一组数，核心原样交给宿主，由宿主的自定义着色器去画。

1.5 增加的写法：
  轴上  "smooth": true   关键形状之间走曲线而不是折线（至少 3 个关键值才有区别）。
        生活里的例子：折线像沿着几根直尺走，到每个关键值处拐一下；平滑像顺着一根弯尺走。
  参数上 "repeat": true  超出范围时绕回来（角度 370 当作 10），用于可以一直转的东西。
  轴心变形器上 "flip_x": true / "flip_y": true  整个变形器左右或上下翻转。
  网格上 "cull": true    翻到背面时不画。 "hit": "名字"  把这个网格登记成点击区域。
  组上  "order": 500 或 {"axes": [...], "keyforms": [{"order": 300}, {"order": 700}]}
        这个组里的网格作为一个整体排序（组内再按各自的 order），用来让整条手臂一起移到身体前后。
  模型、参数、组、网格、变形器、动作、表情上都可以写 "user": {"键": "值"}，核心原样交给宿主。

粘合（顶层字段）和颜色随参数变化（写在网格上）：
  "glue": [{"a": "upper_arm_L", "b": "sleeve_L", "strength": 1,
            "pairs": [[a 的顶点序号, b 的顶点序号, w, 间距x, 间距y], ...]}]
    让两个网格里成对的顶点保持贴在一起。间距 = 默认姿势下 b 的顶点相对 a 的顶点的位置（重合就是 0, 0，可以不写）。
    w：0 = a 不动、b 迁就 a；1 反过来；0.5 各让一半（默认）。
  网格上： "colors": [{"axes": [{"param": "Blush", "keys": [0, 1]}],
                       "keyforms": [{"multiply": [255, 255, 255]}, {"multiply": [255, 205, 205], "screen": [40, 0, 0]}]}]
    乘色让图变暗或偏色（白 = 不变），屏幕色让图变亮（黑 = 不变）。一个网格可以写多组，效果叠加。

叠加式关键形状（网格和变形器都可以有）：
  "adds": [{"axes": [{"param": "HeadX", "keys": [-1, 0, 1]}],
            "keyforms": [{"points": [每个顶点的偏移 dx, dy, ...]}, ...]}]
  轴心变形器的叠加写成 {"origin": [dx, dy], "angle": 度数偏移, "scale": 缩放偏移}。
  对象先按自己的 "keyforms" 混合出形状，再把每一组叠加的混合结果加上去。
"""
import json
import math
import struct
import sys

BLEND = {"normal": 0, "add": 1, "multiply": 2}
VOWELS = {"a": 1, "i": 2, "u": 3, "e": 4, "o": 5}
MAX_AXES = 6


class CompileError(Exception):
    pass


def fourcc(s):
    return struct.unpack("<I", s.encode("ascii"))[0]


def rgba(v, default):
    v = v if v is not None else default
    if len(v) != 4:
        raise CompileError("颜色必须是 4 个 0..255 的数")
    return (int(v[0]) & 255) | (int(v[1]) & 255) << 8 | (int(v[2]) & 255) << 16 | (int(v[3]) & 255) << 24


class Builder:
    def __init__(self):
        self.strs = bytearray()
        self.str_index = {}
        self.f32 = []
        self.u16 = []
        self.u32 = []
        self.axes = []
        self.binds = []
        self.bind_index = {}

    def string(self, s):
        if s not in self.str_index:
            self.str_index[s] = len(self.strs)
            self.strs += s.encode("utf-8") + b"\0"
        return self.str_index[s]

    def floats(self, values):
        first = len(self.f32)
        self.f32.extend(float(v) for v in values)
        return first

    def binding(self, axes, param_index, owner):
        """返回 (绑定序号, 关键形状个数)。相同的绑定只存一份。"""
        axes = axes or []
        if len(axes) > MAX_AXES:
            raise CompileError(f"{owner}: 一个对象最多受 {MAX_AXES} 个参数控制")
        key = []
        count = 1
        for a in axes:
            if a["param"] not in param_index:
                raise CompileError(f"{owner}: 没有参数 {a['param']}")
            keys = [float(k) for k in a["keys"]]
            if not keys or any(b <= a_ for a_, b in zip(keys, keys[1:])):
                raise CompileError(f"{owner}: 参数 {a['param']} 的关键值必须严格递增")
            key.append((param_index[a["param"]], tuple(keys), bool(a.get("smooth")) and len(keys) >= 3))
            count *= len(keys)
        mix = 1
        for _, _, smooth in key:
            mix *= 4 if smooth else 2
        if mix > 64:
            raise CompileError(f"{owner}: 平滑的轴太多（平滑的轴算 4、其余算 2，乘起来不能超过 64）")
        key = tuple(key)
        if key not in self.bind_index:
            first_axis = len(self.axes)
            for p, keys, smooth in key:
                self.axes.append((p, self.floats(keys), len(keys) | (0x80000000 if smooth else 0)))
            self.bind_index[key] = len(self.binds)
            self.binds.append((first_axis, len(key)))
        return self.bind_index[key], count


def sort_deformers(deformers):
    """父在前、子在后。"""
    by_id = {d["id"]: d for d in deformers}
    if len(by_id) != len(deformers):
        raise CompileError("变形器的 id 有重复")
    out, state = [], {}

    def visit(d):
        s = state.get(d["id"])
        if s == 2:
            return
        if s == 1:
            raise CompileError(f"变形器 {d['id']} 的父子关系成环")
        state[d["id"]] = 1
        p = d.get("parent")
        if p is not None:
            if p not in by_id:
                raise CompileError(f"变形器 {d['id']}: 没有父变形器 {p}")
            visit(by_id[p])
        state[d["id"]] = 2
        out.append(d)

    for d in deformers:
        visit(d)
    return out


def compile_model(src):
    b = Builder()
    canvas = src.get("canvas", {})
    origin = canvas.get("origin", [0, 0])

    users = []      # (kind, target, key, value)

    def add_user(kind, target, o):
        for k, v in (o.get("user") or {}).items():
            users.append((kind, target, b.string(str(k)), b.string(str(v))))

    add_user(0, 0, src)
    params = src.get("params", [])
    param_index = {}
    parm = bytearray()
    for i, p in enumerate(params):
        if p["id"] in param_index:
            raise CompileError(f"参数 {p['id']} 重复")
        param_index[p["id"]] = i
        lo, hi = float(p["min"]), float(p["max"])
        if not lo <= hi:
            raise CompileError(f"参数 {p['id']}: min 必须 ≤ max")
        parm += struct.pack("<IfffI", b.string(p["id"]), lo, hi, float(p.get("default", lo)), 1 if p.get("repeat") else 0)
        add_user(1, i, p)

    groups = src.get("groups", [])
    gords = []      # (group, binding, keyform_first, 0)
    group_index = {}
    grup = bytearray()
    for i, g in enumerate(groups):
        parent = g.get("parent")
        if parent is not None and parent not in group_index:
            raise CompileError(f"组 {g['id']}: 父组 {parent} 必须写在它前面")
        group_index[g["id"]] = i
        grup += struct.pack("<Iifi", b.string(g["id"]),
                            -1 if parent is None else group_index[parent],
                            float(g.get("opacity", 1)), 0)
        add_user(2, i, g)
        if "order" in g:    # 这个组作为一个整体参与排序：写一个数，或者 {"axes": [...], "keyforms": [{"order": 数}, ...]}
            od = g["order"] if isinstance(g["order"], dict) else {"keyforms": [{"order": g["order"]}]}
            obind, ocount = b.binding(od.get("axes"), param_index, f"组 {g['id']} 的绘制顺序")
            if len(od["keyforms"]) != ocount:
                raise CompileError(f"组 {g['id']} 的绘制顺序: 需要 {ocount} 个关键形状，实际 {len(od['keyforms'])}")
            gords.append((i, obind, b.floats([float(k["order"]) for k in od["keyforms"]]), 0))

    def group_of(o):
        g = o.get("group")
        if g is None:
            return -1
        if g not in group_index:
            raise CompileError(f"{o['id']}: 没有组 {g}")
        return group_index[g]

    adds = []   # (kind, target, binding, keyform_first)
    colors = []  # (mesh, binding, keyform_first, 0)

    def add_layers(o, kind, target, stride, pack):
        """对象上的 "adds"：每一项有自己的轴和一组偏移量关键形状。"""
        for n, extra in enumerate(o.get("adds", [])):
            owner = f"{o['id']} 的第 {n + 1} 组叠加"
            bind, count = b.binding(extra.get("axes"), param_index, owner)
            if len(extra["keyforms"]) != count:
                raise CompileError(f"{owner}: 需要 {count} 个关键形状，实际 {len(extra['keyforms'])}")
            data = []
            for kf in extra["keyforms"]:
                row = pack(kf)
                if len(row) != stride:
                    raise CompileError(f"{owner}: 每个关键形状需要 {stride} 个数，实际 {len(row)}")
                data.extend(row)
            adds.append((kind, target, bind, b.floats(data)))

    deformers = sort_deformers(src.get("deformers", []))
    def_index = {d["id"]: i for i, d in enumerate(deformers)}
    defm = bytearray()
    for d in deformers:
        bind, count = b.binding(d.get("axes"), param_index, d["id"])
        kfs = d["keyforms"]
        if len(kfs) != count:
            raise CompileError(f"变形器 {d['id']}: 需要 {count} 个关键形状，实际 {len(kfs)}")
        if d["type"] == "lattice":
            cols, rows = int(d["cols"]), int(d["rows"])
            if not (1 <= cols <= 64 and 1 <= rows <= 64):
                raise CompileError(f"变形器 {d['id']}: 格子的行列数必须在 1..64")
            n = (cols + 1) * (rows + 1) * 2
            data = []
            for kf in kfs:
                if len(kf["points"]) != n:
                    raise CompileError(f"变形器 {d['id']}: 每个关键形状需要 {n} 个数")
                data.append(kf.get("opacity", 1))
                data.extend(kf["points"])
            dtype = 0
        elif d["type"] == "pivot":
            cols = rows = 0
            data = []
            for kf in kfs:
                data.extend([kf.get("opacity", 1), kf["origin"][0], kf["origin"][1],
                             kf.get("angle", 0), kf.get("scale", 1)])
            dtype = 1
        else:
            raise CompileError(f"变形器 {d['id']}: 未知类型 {d['type']}")
        if dtype == 0:
            add_layers(d, 1, def_index[d["id"]], n, lambda kf: kf["points"])
        else:
            add_layers(d, 1, def_index[d["id"]], 4,
                       lambda kf: [kf.get("origin", [0, 0])[0], kf.get("origin", [0, 0])[1],
                                   kf.get("angle", 0), kf.get("scale", 0)])
        parent = d.get("parent")
        defm += struct.pack("<IiiIIIIII", b.string(d["id"]),
                            -1 if parent is None else def_index[parent],
                            group_of(d), dtype, bind, b.floats(data), cols, rows,
                            (1 if d.get("flip_x") else 0) | (2 if d.get("flip_y") else 0))
        add_user(4, def_index[d["id"]], d)

    meshes = src.get("meshes", [])
    mesh_index = {m["id"]: i for i, m in enumerate(meshes)}
    if len(mesh_index) != len(meshes):
        raise CompileError("网格的 id 有重复")
    mesh = bytearray()
    # 材质：着色器的名字 + 一组数，核心原样交给宿主
    matl, material_index = bytearray(), {}
    for mt in src.get("materials", []):
        if mt["id"] in material_index:
            raise CompileError(f"材质 {mt['id']} 重复")
        vals = [float(v) for v in mt.get("params", [])]
        if len(vals) > 64:
            raise CompileError(f"材质 {mt['id']}: 最多 64 个数")
        material_index[mt["id"]] = len(material_index)
        matl += struct.pack("<IIII", b.string(mt["id"]), b.string(str(mt.get("shader", mt["id"]))), b.floats(vals), len(vals))

    def material_of(o):
        name = o.get("material")
        if name is None:
            return 0
        if name not in material_index:
            raise CompileError(f"{o['id']}: 没有材质 {name}")
        return material_index[name] + 1

    hits = []       # (name, mesh)
    for m in meshes:
        mid = m["id"]
        bind, count = b.binding(m.get("axes"), param_index, mid)
        kfs = m["keyforms"]
        if len(kfs) != count:
            raise CompileError(f"网格 {mid}: 需要 {count} 个关键形状，实际 {len(kfs)}")
        uvs = m["uvs"]
        vc = len(uvs) // 2
        if vc < 1 or vc > 65535 or len(uvs) != vc * 2:
            raise CompileError(f"网格 {mid}: 顶点数必须在 1..65535")
        data = []
        for kf in kfs:
            if len(kf["points"]) != vc * 2:
                raise CompileError(f"网格 {mid}: 关键形状的点数和 UV 不一致")
            data.extend([kf.get("opacity", 1), kf.get("order", 0)])
            data.extend(kf["points"])
        add_layers(m, 0, mesh_index[mid], vc * 2, lambda kf: kf["points"])
        for n, extra in enumerate(m.get("colors", [])):
            owner = f"网格 {mid} 的第 {n + 1} 组颜色"
            cbind, ccount = b.binding(extra.get("axes"), param_index, owner)
            if len(extra["keyforms"]) != ccount:
                raise CompileError(f"{owner}: 需要 {ccount} 个关键形状，实际 {len(extra['keyforms'])}")
            cdata = []
            for kf in extra["keyforms"]:
                mul, scr = kf.get("multiply", [255, 255, 255]), kf.get("screen", [0, 0, 0])
                if len(mul) < 3 or len(scr) < 3 or any(not 0 <= float(v) <= 255 for v in list(mul[:3]) + list(scr[:3])):
                    raise CompileError(f"{owner}: 颜色要写成 3 个 0..255 的数")
                cdata += [float(v) / 255 for v in list(mul[:3]) + list(scr[:3])]
            colors.append((mesh_index[mid], cbind, b.floats(cdata), 0))
        indices = [int(i) for i in m["indices"]]
        if len(indices) % 3 or any(i < 0 or i >= vc for i in indices):
            raise CompileError(f"网格 {mid}: 索引不合法")
        if m.get("cull"):
            # 背面剔除要求所有三角形朝向一致：按第一个关键形状，把每个三角形都整理成屏幕上顺时针（y 向下）
            pts0 = kfs[0]["points"]
            for t in range(0, len(indices), 3):
                i0, i1, i2 = indices[t:t + 3]
                cross = ((pts0[i1 * 2] - pts0[i0 * 2]) * (pts0[i2 * 2 + 1] - pts0[i0 * 2 + 1])
                         - (pts0[i1 * 2 + 1] - pts0[i0 * 2 + 1]) * (pts0[i2 * 2] - pts0[i0 * 2]))
                if cross < 0:
                    indices[t + 1], indices[t + 2] = i2, i1
        if "hit" in m:
            hits.append((b.string(str(m["hit"])), mesh_index[mid]))
        add_user(3, mesh_index[mid], m)
        idx_first = len(b.u16)
        b.u16.extend(indices)
        masks = m.get("masks", [])
        for k in masks:
            if k not in mesh_index:
                raise CompileError(f"网格 {mid}: 没有遮罩网格 {k}")
        mask_first = len(b.u32)
        b.u32.extend(mesh_index[k] for k in masks)
        parent = m.get("parent")
        if parent is not None and parent not in def_index:
            raise CompileError(f"网格 {mid}: 没有父变形器 {parent}")
        tex = int(m.get("texture", 0))
        if tex < 0 or tex >= int(src.get("textures", 1)):
            raise CompileError(f"网格 {mid}: 贴图序号越界")
        blend = m.get("blend", "normal")
        if blend not in BLEND:
            raise CompileError(f"网格 {mid}: 未知混合模式 {blend}")
        mesh += struct.pack("<IiiIIIIIIIIIIIIII", b.string(mid),
                            -1 if parent is None else def_index[parent],
                            group_of(m), bind, b.floats(data), vc, b.floats(uvs),
                            idx_first, len(indices), tex, BLEND[blend],
                            (1 if m.get("mask_inverted") else 0) | (2 if m.get("cull") else 0),
                            mask_first, len(masks),
                            rgba(m.get("multiply"), [255, 255, 255, 255]),
                            rgba(m.get("screen"), [0, 0, 0, 0]), material_of(m))

    # 姿势切换：一组互斥的组
    pose = bytearray()
    seen_pose = set()
    for ps in src.get("poses", []):
        pid = ps["id"]
        if pid in seen_pose:
            raise CompileError(f"姿势 {pid} 重复")
        seen_pose.add(pid)
        options = ps.get("groups", [])
        if not 1 <= len(options) <= 32:
            raise CompileError(f"姿势 {pid}: 选项个数必须在 1..32")
        for g in options:
            if g not in group_index:
                raise CompileError(f"姿势 {pid}: 没有组 {g}")
        default = ps.get("default", options[0])
        if default is not None and default not in options:
            raise CompileError(f"姿势 {pid}: default 必须是 groups 里的一个，或者 null")
        first = len(b.u32)
        b.u32.extend(group_index[g] for g in options)
        fade = float(ps.get("fade", 0.3))
        if not 0 <= fade <= 1e4:
            raise CompileError(f"姿势 {pid}: fade 不合法")
        pose += struct.pack("<IIIif", b.string(pid), first, len(options), -1 if default is None else options.index(default), fade)

    # 粘合
    glue = []
    vcount = {m["id"]: len(m["uvs"]) // 2 for m in meshes}
    for n, g in enumerate(src.get("glue", [])):
        owner = f"第 {n + 1} 组粘合"
        for side in ("a", "b"):
            if g.get(side) not in mesh_index:
                raise CompileError(f"{owner}: 没有网格 {g.get(side)}")
        if g["a"] == g["b"]:
            raise CompileError(f"{owner}: 两边不能是同一个网格")
        strength = float(g.get("strength", 1))
        if not 0 <= strength <= 1:
            raise CompileError(f"{owner}: strength 必须在 0..1")
        pair_first, data = len(b.u16), []
        for p in g.get("pairs", []):
            ia, ib = int(p[0]), int(p[1])
            w = float(p[2]) if len(p) > 2 else 0.5
            off = [float(p[3]), float(p[4])] if len(p) > 4 else [0.0, 0.0]
            if not (0 <= ia < vcount[g["a"]] and 0 <= ib < vcount[g["b"]]):
                raise CompileError(f"{owner}: 顶点序号越界（{ia}, {ib}）")
            if not 0 <= w <= 1 or not all(abs(v) < 1e7 for v in off):
                raise CompileError(f"{owner}: 每一对写成 [a 的顶点, b 的顶点, w(0..1), 间距x, 间距y]")
            b.u16.extend([ia, ib])
            data += [w] + off
        glue.append((mesh_index[g["a"]], mesh_index[g["b"]], pair_first, len(g.get("pairs", [])), b.floats(data), strength))

    def param_of(name, owner):
        if name not in param_index:
            raise CompileError(f"{owner}: 没有参数 {name}")
        return param_index[name]

    # 物理：摆锤链
    phys, phys_io = bytearray(), []
    for r in src.get("physics", []):
        rid = r["id"]
        links = int(r.get("links", 1))
        if not 1 <= links <= 8:
            raise CompileError(f"物理 {rid}: 节数必须在 1..8")
        length = float(r.get("length", 100))
        period = float(r.get("period", 1.0))
        if length <= 0 or period <= 0:
            raise CompileError(f"物理 {rid}: length 和 period 必须大于 0")
        # 单摆来回一次的时间 = 2π·√(长度/重力)，反过来由想要的时间算出重力
        gravity = (2 * math.pi / period) ** 2 * length
        in_first = len(phys_io)
        for i in r.get("inputs", []):
            phys_io.append((param_of(i["param"], f"物理 {rid}"), float(i["weight"]), 0, 0))
        out_first = len(phys_io)
        for o in r.get("outputs", []):
            link = int(o.get("link", links))
            if not 1 <= link <= links:
                raise CompileError(f"物理 {rid}: 输出的 link 必须在 1..{links}")
            phys_io.append((param_of(o["param"], f"物理 {rid}"), float(o.get("scale", 1)), link - 1,
                            1 if o.get("relative") else 0))
        phys += struct.pack("<IIffffIIII", b.string(rid), links, length, gravity, float(r.get("damping", 1.0)),
                            float(r.get("wind", 0)), in_first, out_first - in_first, out_first,
                            len(phys_io) - out_first)

    # 自动行为
    auto = bytearray()
    for a in src.get("auto", []):
        t = a["type"]
        p = param_of(a["param"], f"自动行为 {t}")
        if t == "blink":      # 间隔的最短、最长秒数；连眨两下的概率
            vals = (1, a.get("min", 2.2), a.get("max", 5.5), a.get("double", 0.18), 0)
        elif t == "breath":   # 吸满时给参数加多少；一口气的秒数
            vals = (2, a.get("amount", 1), a.get("period", 3.7), 0, 0)
        elif t == "look":     # 目标点的 x、y 各乘多少加到参数上；追的快慢；阻尼
            vals = (3, a.get("x", 0), a.get("y", 0), a.get("speed", 8), a.get("damping", 1))
        elif t == "lip":      # 嘴全开时给参数加多少；开合的快慢
            vals = (4, a.get("gain", 1), a.get("speed", 46), 0, 0)
        elif t == "vowel":    # 发某个元音时给参数加多少
            if a.get("vowel") not in VOWELS:
                raise CompileError(f"元音口型: vowel 要写 a、i、u、e、o 之一")
            vals = (5, VOWELS[a["vowel"]], a.get("value", 0), 0, 0)
        else:
            raise CompileError(f"未知的自动行为类型 {t}")
        auto += struct.pack("<IIffff", vals[0], p, *[float(v) for v in vals[1:]])

    # 动作
    def num(v, owner, what, lo=-1e9, hi=1e9):
        v = float(v)
        if not (lo <= v <= hi):          # NaN 也过不了
            raise CompileError(f"{owner}: {what} 不合法（{v}）")
        return v

    SEG = {"linear": 0, "step": 1, "bezier": 2}
    motn, curves, events = bytearray(), [], []
    seen = set()
    for mo in src.get("motions", []):
        mid = mo["id"]
        owner = f"动作 {mid}"
        if mid in seen:
            raise CompileError(f"{owner}: 名字重复")
        seen.add(mid)
        duration = num(mo["duration"], owner, "duration", 1e-3, 1e5)
        fade_in = num(mo.get("fade_in", 0.3), owner, "fade_in", 0, 1e4)
        fade_out = num(mo.get("fade_out", 0.3), owner, "fade_out", 0, 1e4)
        curve_first = len(curves)
        for c in mo.get("curves", []):
            if "param" in c:
                kind, target = 0, param_of(c["param"], owner)
                cname = c["param"]
            elif "group" in c:
                if c["group"] not in group_index:
                    raise CompileError(f"{owner}: 没有组 {c['group']}")
                kind, target, cname = 1, group_index[c["group"]], c["group"]
            elif c.get("model"):
                kind, target, cname = 2, 0, "模型透明度"
            else:
                raise CompileError(f"{owner}: 曲线要写 param、group 或 model 之一")
            keys = c.get("keys", [])
            if not keys:
                raise CompileError(f"{owner} / {cname}: 至少要一个关键点")
            data = []
            for i, k in enumerate(keys):
                t = num(k[0], owner, f"{cname} 第 {i + 1} 个关键点的时间", 0, duration)
                v = num(k[1], owner, f"{cname} 第 {i + 1} 个关键点的值")
                if i > 0 and not t > float(keys[i - 1][0]):
                    raise CompileError(f"{owner} / {cname}: 关键点的时间必须越来越大")
                seg = k[2] if len(k) > 2 else "linear"
                ctrl = [0.0, 0.0, 0.0, 0.0]
                if i + 1 < len(keys):
                    nt, nv = float(keys[i + 1][0]), float(keys[i + 1][1])
                    if seg == "smooth":       # 慢起慢停：控制点和两端等高
                        seg, ctrl = "bezier", [t + (nt - t) / 3, v, nt - (nt - t) / 3, nv]
                    elif seg == "bezier":
                        if len(k) != 7:
                            raise CompileError(f"{owner} / {cname}: bezier 要写 [时间, 值, \"bezier\", c1时间, c1值, c2时间, c2值]")
                        ctrl = [num(x, owner, f"{cname} 的控制点") for x in k[3:7]]
                        if not (t <= ctrl[0] <= nt and t <= ctrl[2] <= nt):
                            raise CompileError(f"{owner} / {cname}: 控制点的时间必须落在这一段以内")
                elif seg in ("smooth", "bezier"):
                    seg = "linear"
                if seg not in SEG:
                    raise CompileError(f"{owner} / {cname}: 未知的曲线类型 {seg}")
                data += [t, v, float(SEG[seg])] + ctrl
            curves.append((kind, target, b.floats(data), len(keys),
                           num(c.get("fade_in", -1), owner, "曲线的 fade_in", -1, 1e4),
                           num(c.get("fade_out", -1), owner, "曲线的 fade_out", -1, 1e4)))
        event_first = len(events)
        for e in sorted(mo.get("events", []), key=lambda e: float(e["time"])):
            events.append((num(e["time"], owner, "事件的时间", 0, duration), b.string(e["name"])))
        add_user(5, len(seen) - 1, mo)
        motn += struct.pack("<IfffIIIII", b.string(mid), duration, fade_in, fade_out, 1 if mo.get("loop") else 0,
                            curve_first, len(curves) - curve_first, event_first, len(events) - event_first)

    # 表情
    MODE = {"add": 0, "multiply": 1, "override": 2}
    expr, expr_items = bytearray(), []
    seen = set()
    for e in src.get("expressions", []):
        eid = e["id"]
        owner = f"表情 {eid}"
        if eid in seen:
            raise CompileError(f"{owner}: 名字重复")
        seen.add(eid)
        first = len(expr_items)
        for it in e.get("items", []):
            mode = it.get("mode", "add")
            if mode not in MODE:
                raise CompileError(f"{owner}: 未知的方式 {mode}（可用 add、multiply、override）")
            expr_items.append((param_of(it["param"], owner), MODE[mode], num(it["value"], owner, "value")))
        add_user(6, len(seen) - 1, e)
        expr += struct.pack("<IfII", b.string(eid), num(e.get("fade", 0.25), owner, "fade", 0, 1e4),
                            first, len(expr_items) - first)

    info = struct.pack("<fffffI", float(canvas.get("width", 0)), float(canvas.get("height", 0)),
                       float(origin[0]), float(origin[1]), float(canvas.get("ppu", 1)),
                       int(src.get("textures", 1)))
    chunks = [
        ("INFO", info),
        ("STRS", bytes(b.strs)),
        ("PARM", bytes(parm)),
        ("GRUP", bytes(grup)),
        ("AXIS", b"".join(struct.pack("<III", *a) for a in b.axes)),
        ("BIND", b"".join(struct.pack("<II", *x) for x in b.binds)),
        ("DEFM", bytes(defm)),
        ("MESH", bytes(mesh)),
        ("ADDK", b"".join(struct.pack("<IIII", *x) for x in sorted(adds, key=lambda x: (x[0], x[1])))),
        ("PHYS", bytes(phys)),
        ("PHIO", b"".join(struct.pack("<IfII", *x) for x in phys_io)),
        ("AUTO", bytes(auto)),
        ("MOTN", bytes(motn)),
        ("MCRV", b"".join(struct.pack("<IIIIff", *x) for x in curves)),
        ("MEVT", b"".join(struct.pack("<fI", *x) for x in events)),
        ("EXPR", bytes(expr)),
        ("EXPI", b"".join(struct.pack("<IIf", *x) for x in expr_items)),
        ("GLUE", b"".join(struct.pack("<IIIIIf", *x) for x in glue)),
        ("COLR", b"".join(struct.pack("<IIII", *x) for x in sorted(colors, key=lambda x: x[0]))),
        ("GORD", b"".join(struct.pack("<IIII", *x) for x in gords)),
        ("HITA", b"".join(struct.pack("<II", *x) for x in hits)),
        ("USER", b"".join(struct.pack("<IIII", *x) for x in users)),
        ("POSE", bytes(pose)),
        ("MATL", bytes(matl)),
        ("F32P", struct.pack(f"<{len(b.f32)}f", *b.f32)),
        ("U16P", struct.pack(f"<{len(b.u16)}H", *b.u16)),
        ("U32P", struct.pack(f"<{len(b.u32)}I", *b.u32)),
    ]
    header_size = 32 + 12 * len(chunks)
    directory = bytearray()
    body = bytearray()
    for name, data in chunks:
        while (header_size + len(body)) % 4:
            body += b"\0"
        directory += struct.pack("<III", fourcc(name), header_size + len(body), len(data))
        body += data
    while (header_size + len(body)) % 4:
        body += b"\0"
    total = header_size + len(body)
    header = b"MIM2" + struct.pack("<HHIII", 1, 6, total, len(chunks), 0) + b"\0" * 12
    return header + bytes(directory) + bytes(body)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    try:
        with open(argv[1], encoding="utf-8") as f:
            data = compile_model(json.load(f))
    except CompileError as e:
        print(f"mimusc: {e}", file=sys.stderr)
        return 1
    with open(argv[2], "wb") as f:
        f.write(data)
    print(f"{argv[2]}: {len(data)} 字节")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
