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
            key.append((param_index[a["param"]], tuple(keys)))
            count *= len(keys)
        key = tuple(key)
        if key not in self.bind_index:
            first_axis = len(self.axes)
            for p, keys in key:
                self.axes.append((p, self.floats(keys), len(keys)))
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
        parm += struct.pack("<IfffI", b.string(p["id"]), lo, hi, float(p.get("default", lo)), 0)

    groups = src.get("groups", [])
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

    def group_of(o):
        g = o.get("group")
        if g is None:
            return -1
        if g not in group_index:
            raise CompileError(f"{o['id']}: 没有组 {g}")
        return group_index[g]

    adds = []   # (kind, target, binding, keyform_first)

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
                            group_of(d), dtype, bind, b.floats(data), cols, rows, 0)

    meshes = src.get("meshes", [])
    mesh_index = {m["id"]: i for i, m in enumerate(meshes)}
    if len(mesh_index) != len(meshes):
        raise CompileError("网格的 id 有重复")
    mesh = bytearray()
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
        indices = [int(i) for i in m["indices"]]
        if len(indices) % 3 or any(i < 0 or i >= vc for i in indices):
            raise CompileError(f"网格 {mid}: 索引不合法")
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
                            1 if m.get("mask_inverted") else 0,
                            mask_first, len(masks),
                            rgba(m.get("multiply"), [255, 255, 255, 255]),
                            rgba(m.get("screen"), [0, 0, 0, 0]), 0)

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
        else:
            raise CompileError(f"未知的自动行为类型 {t}")
        auto += struct.pack("<IIffff", vals[0], p, *[float(v) for v in vals[1:]])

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
    header = b"MIM2" + struct.pack("<HHIII", 1, 2, total, len(chunks), 0) + b"\0" * 12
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
