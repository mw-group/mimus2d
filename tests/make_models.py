#!/usr/bin/env python3
"""生成测试用的模型 JSON。数值都选得便于手算，tests/test_core.cpp 里对着这些数检查。"""
import json
import sys

TRI_UV = [0, 0, 1, 0, 0, 1]
TRI_IDX = [0, 1, 2]


def tri(id_, points, **kw):
    m = {"id": id_, "uvs": TRI_UV, "indices": TRI_IDX,
         "keyforms": [{"opacity": 1, "order": kw.pop("order", 0), "points": points}]}
    m.update(kw)
    return m


def basic():
    plain_kf = []
    for b in (0, 1):          # 第 0 根轴（A）变化最快
        for a in (0, 1):
            plain_kf.append({"opacity": 1, "order": a * 10,
                             "points": [a * 10, b * 20, 50, 0, 0, 50]})
    return {
        "canvas": {"width": 400, "height": 400},
        "textures": 1,
        "params": [
            {"id": "A", "min": 0, "max": 1, "default": 0},
            {"id": "B", "min": 0, "max": 1, "default": 0},
            {"id": "Rot", "min": -90, "max": 90, "default": 0},
            {"id": "Fade", "min": 0, "max": 1, "default": 1},
        ],
        "groups": [{"id": "g0"}, {"id": "g1", "parent": "g0"}],
        "deformers": [
            # 故意把子写在父前面，检查编译器的排序
            {"id": "piv2", "type": "pivot", "parent": "piv",
             "keyforms": [{"origin": [10, 0], "angle": 0, "scale": 2}]},
            {"id": "piv", "type": "pivot",
             "axes": [{"param": "Rot", "keys": [-90, 0, 90]}],
             "keyforms": [{"origin": [100, 100], "angle": -90},
                          {"origin": [100, 100], "angle": 0},
                          {"origin": [100, 100], "angle": 90}]},
            {"id": "lat", "type": "lattice", "cols": 1, "rows": 1,
             "axes": [{"param": "A", "keys": [0, 1]}],
             "keyforms": [{"points": [0, 0, 200, 0, 0, 200, 200, 200]},
                          {"points": [0, 0, 200, 0, 0, 200, 300, 300]}]},
            {"id": "pivInLat", "type": "pivot", "parent": "lat",
             "keyforms": [{"origin": [0.5, 0.5]}]},
            # 叠加：A 把原点右移 10 并转 90 度
            {"id": "pivAdd", "type": "pivot", "keyforms": [{"origin": [300, 300]}],
             "adds": [{"axes": [{"param": "A", "keys": [0, 1]}],
                       "keyforms": [{}, {"origin": [10, 0], "angle": 90}]}]},
        ],
        "meshes": [
            {"id": "m_plain", "uvs": TRI_UV, "indices": TRI_IDX,
             "axes": [{"param": "A", "keys": [0, 1]}, {"param": "B", "keys": [0, 1]}],
             "keyforms": plain_kf},
            tri("m_piv", [10, 0, 0, 10, 0, 0], parent="piv", order=1),
            tri("m_piv2", [1, 0, 0, 0, 0, 1], parent="piv2", order=2),
            # 叠加：A 把每个顶点右移 5，B 把每个顶点下移 7，互不干扰
            tri("m_add", [0, 0, 10, 0, 0, 10], order=2.5,
                adds=[{"axes": [{"param": "A", "keys": [0, 1]}],
                       "keyforms": [{"points": [0] * 6}, {"points": [5, 0] * 3}]},
                      {"axes": [{"param": "B", "keys": [0, 1]}],
                       "keyforms": [{"points": [0] * 6}, {"points": [0, 7] * 3}]}]),
            tri("m_pivadd", [10, 0, 0, 0, 0, 10], parent="pivAdd", order=2.6),
            tri("m_lat", [0.5, 0.5, 1.5, 0.5, 0, 0], parent="lat", order=3),
            tri("m_pil", [5, 0, 0, 0, 0, 5], parent="pivInLat", order=4,
                masks=["m_plain"], blend="add"),
            {"id": "m_fade", "group": "g1", "uvs": TRI_UV, "indices": TRI_IDX,
             "axes": [{"param": "Fade", "keys": [0, 1]}],
             "keyforms": [{"opacity": 0, "order": 5, "points": [0, 0, 1, 0, 0, 1]},
                          {"opacity": 1, "order": 5, "points": [0, 0, 1, 0, 0, 1]}]},
        ],
    }


def behave():
    """物理和自动行为的测试模型：没有图形上的意义，只看参数值。"""
    tri_m = {"id": "m", "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": [0, 0, 1, 0, 0, 1]}]}
    return {
        "canvas": {"width": 100, "height": 100}, "textures": 1,
        "params": [{"id": n, "min": lo, "max": hi, "default": d} for n, lo, hi, d in [
            ("In", -1, 1, 0), ("Out1", -2, 2, 0), ("Out2", -2, 2, 0),
            ("Eye", 0, 1, 1), ("Breath", 0, 1, 0), ("GazeFast", -1, 1, 0), ("GazeSlow", -1, 1, 0),
            ("Mouth", 0, 1, 0)]],
        "meshes": [tri_m],
        "physics": [{"id": "chain", "links": 2, "length": 100, "period": 1.0, "damping": 1.5,
                     "inputs": [{"param": "In", "weight": 60}],
                     "outputs": [{"param": "Out1", "link": 1, "scale": 1},
                                 {"param": "Out2", "link": 2, "scale": 1, "relative": True}]}],
        "auto": [{"type": "blink", "param": "Eye", "min": 1.0, "max": 2.0, "double": 0.2},
                 {"type": "breath", "param": "Breath", "amount": 1, "period": 4.0},
                 {"type": "look", "param": "GazeFast", "x": 1, "speed": 24, "damping": 1},
                 {"type": "look", "param": "GazeSlow", "x": 0.5, "y": 0.5, "speed": 4, "damping": 1},
                 {"type": "lip", "param": "Mouth", "gain": 1, "speed": 46}],
    }


def extra():
    """粘合和颜色的测试模型。"""
    return {
        "canvas": {"width": 100, "height": 100}, "textures": 1,
        "params": [{"id": n, "min": lo, "max": hi, "default": d} for n, lo, hi, d in [
            ("Rot", -90, 90, 0), ("Shift", 0, 1, 0), ("Tint", 0, 1, 0), ("Glow", 0, 1, 0), ("Other", 0, 1, 0)]],
        "deformers": [{"id": "arm", "type": "pivot", "axes": [{"param": "Rot", "keys": [-90, 90]}],
                       "keyforms": [{"origin": [10, 0], "angle": -90}, {"origin": [10, 0], "angle": 90}]}],
        "meshes": [
            # a 不动；b 挂在会转的轴心上。b 的 0 号顶点和 a 的 1 号顶点默认重合在 (10, 0)，
            # b 的 1 号顶点默认在 a 的 2 号顶点右边 4 的位置
            {"id": "a", "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": [0, 0, 10, 0, 0, 10]}]},
            {"id": "b", "parent": "arm", "uvs": TRI_UV, "indices": TRI_IDX,
             "keyforms": [{"points": [0, 0, -6, 10, 10, 10]}]},
            {"id": "c", "uvs": TRI_UV, "indices": TRI_IDX,
             "axes": [{"param": "Shift", "keys": [0, 1]}],
             "keyforms": [{"points": [50, 50, 60, 50, 50, 60]}, {"points": [58, 50, 68, 50, 58, 60]}]},
            {"id": "d", "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": [50, 50, 60, 50, 50, 60]}],
             "multiply": [255, 204, 255, 255], "screen": [0, 0, 51, 0],
             "colors": [{"axes": [{"param": "Tint", "keys": [0, 1]}],
                         "keyforms": [{}, {"multiply": [51, 255, 255]}]},
                        {"axes": [{"param": "Glow", "keys": [0, 1]}],
                         "keyforms": [{}, {"screen": [0, 0, 127.5], "multiply": [255, 127.5, 255]}]}]},
            {"id": "e", "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": [0, 0, 1, 0, 0, 1]}]},
        ],
        "glue": [
            {"a": "a", "b": "b", "pairs": [[1, 0, 0.5], [2, 1, 0.25, 4, 0]]},
            {"a": "c", "b": "d", "strength": 0.5, "pairs": [[0, 0, 0]]},     # c 动，d 迁就 c，力度一半
            {"a": "d", "b": "a", "strength": 0, "pairs": [[1, 0]]},          # 力度 0：不起作用
        ],
    }


def v15():
    """1.5 增加的功能：平滑插值、循环参数、翻转、背面剔除、组的绘制顺序、点击区域、自定义数据。"""
    tri = lambda mid, pts, **kw: {"id": mid, "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": pts, "order": kw.pop("order", 0)}], **kw}
    sq = lambda v: [v * v, 0, 10, 0, 0, 10]
    return {
        "canvas": {"width": 100, "height": 100}, "textures": 1, "user": {"author": "metaware", "note": "测试"},
        "params": [{"id": "S", "min": -1, "max": 1, "default": 0, "user": {"label": "平滑"}},
                   {"id": "L", "min": -1, "max": 1, "default": 0},
                   {"id": "T", "min": 0, "max": 1, "default": 0},
                   {"id": "Ang", "min": 0, "max": 360, "default": 0, "repeat": True},
                   {"id": "Ord", "min": 0, "max": 1, "default": 0},
                   {"id": "Hide", "min": 0, "max": 1, "default": 0}],
        "groups": [{"id": "gA", "order": {"axes": [{"param": "Ord", "keys": [0, 1]}], "keyforms": [{"order": 10}, {"order": 40}]}},
                   {"id": "gB", "parent": "gA"}, {"id": "gC", "user": {"k": "v"}}],
        "deformers": [{"id": "fx", "type": "pivot", "flip_x": True, "keyforms": [{"origin": [20, 20]}]},
                      {"id": "fy", "type": "pivot", "flip_y": True, "keyforms": [{"origin": [20, 20]}]}],
        "meshes": [
            # 0 smooth：x = 参数的平方，在 -1、0、1 三个关键值上取样
            {"id": "smooth", "uvs": TRI_UV, "indices": TRI_IDX,
             "axes": [{"param": "S", "keys": [-1, 0, 1], "smooth": True}, {"param": "T", "keys": [0, 1]}],
             "keyforms": [{"points": sq(-1)}, {"points": sq(0)}, {"points": sq(1)},
                          {"points": [1, 5, 10, 5, 0, 15]}, {"points": [0, 5, 10, 5, 0, 15]}, {"points": [1, 5, 10, 5, 0, 15]}]},
            # 1 linear：同样的数据，折线
            {"id": "linear", "uvs": TRI_UV, "indices": TRI_IDX, "axes": [{"param": "L", "keys": [-1, 0, 1]}],
             "keyforms": [{"points": sq(-1)}, {"points": sq(0)}, {"points": sq(1)}]},
            # 2 循环参数
            {"id": "wheel", "uvs": TRI_UV, "indices": TRI_IDX, "axes": [{"param": "Ang", "keys": [0, 360]}],
             "keyforms": [{"points": [0, 0, 1, 0, 0, 1]}, {"points": [360, 0, 1, 0, 0, 1]}]},
            # 3、4 翻转
            tri("flipx", [5, 3, 6, 3, 5, 4], parent="fx"), tri("flipy", [5, 3, 6, 3, 5, 4], parent="fy"),
            # 5 背面剔除：三角形故意写成逆时针，编译器会整理成顺时针
            {"id": "culled", "uvs": TRI_UV, "indices": [0, 2, 1], "cull": True, "user": {"tag": "cloth"},
             "keyforms": [{"points": [0, 0, 10, 0, 0, 10], "order": -5}]},
            # 6..9 组的绘制顺序
            tri("x1", [0, 0, 1, 0, 0, 1], group="gA", order=5), tri("x2", [0, 0, 1, 0, 0, 1], group="gB", order=1),
            tri("y", [0, 0, 1, 0, 0, 1], order=20), tri("z", [0, 0, 1, 0, 0, 1], order=30),
            # 10、11 点击区域：两个三角形在 (60..70, 60..70) 重叠，top 在上面
            tri("low", [60, 60, 80, 60, 60, 80], order=50, hit="body"),
            {"id": "top", "uvs": TRI_UV, "indices": TRI_IDX, "hit": "head", "axes": [{"param": "Hide", "keys": [0, 1]}],
             "keyforms": [{"points": [60, 60, 70, 60, 60, 70], "order": 60}, {"points": [60, 60, 70, 60, 60, 70], "order": 60, "opacity": 0}]},
        ],
    }


def v16():
    """1.6 增加的功能：姿势切换、元音口型、材质。"""
    tri = lambda mid, **kw: {"id": mid, "uvs": TRI_UV, "indices": TRI_IDX, "keyforms": [{"points": [0, 0, 1, 0, 0, 1]}], **kw}
    return {
        "canvas": {"width": 100, "height": 100}, "textures": 1,
        "params": [{"id": n, "min": lo, "max": hi, "default": d} for n, lo, hi, d in [
            ("Open", 0, 2, 0), ("Form", -2, 2, 0)]],
        "groups": [{"id": "down"}, {"id": "up"}, {"id": "side", "opacity": 0.5}, {"id": "hatOn"}],
        "materials": [{"id": "glow", "shader": "sweep", "params": [0.25, 1.5, -2]}, {"id": "plain"}],
        "meshes": [tri("armDown", group="down"), tri("armUp", group="up", material="glow"), tri("armSide", group="side"),
                   tri("hat", group="hatOn", material="plain"), tri("free")],
        "poses": [{"id": "arms", "groups": ["down", "up", "side"], "default": "down", "fade": 0.5},
                  {"id": "hat", "groups": ["hatOn"], "default": None, "fade": 0.2}],
        "auto": [{"type": "lip", "param": "Open", "gain": 1, "speed": 46},
                 {"type": "vowel", "vowel": "a", "param": "Open", "value": 0.9},
                 {"type": "vowel", "vowel": "i", "param": "Open", "value": 0.3},
                 {"type": "vowel", "vowel": "i", "param": "Form", "value": 0.8},
                 {"type": "vowel", "vowel": "u", "param": "Form", "value": -0.8},
                 {"type": "vowel", "vowel": "o", "param": "Open", "value": 0.7}],
    }


def motion():
    """动作和表情的测试模型：只看参数值、组透明度。"""
    one = lambda p, v, **kw: {"param": p, "keys": [[0, v], [1, v]], **kw}
    return {
        "canvas": {"width": 100, "height": 100}, "textures": 1,
        "params": [{"id": n, "min": lo, "max": hi, "default": d} for n, lo, hi, d in [
            ("A", -4, 4, 0), ("B", 0, 100, 0), ("C", -4, 4, 0), ("D", 0, 1, 1)]],
        "groups": [{"id": "g1", "opacity": 1}],
        "meshes": [{"id": "m", "group": "g1", "uvs": TRI_UV, "indices": TRI_IDX,
                    "keyforms": [{"points": [0, 0, 1, 0, 0, 1]}]}],
        "motions": [
            {"id": "lin", "duration": 2, "fade_in": 0, "fade_out": 0,
             "curves": [{"param": "A", "keys": [[0, 0], [1, 1], [2, -1]]},
                        {"param": "B", "keys": [[0, 2, "step"], [1, 5, "step"], [2, 7]]}],
             "events": [{"time": 1, "name": "mid"}, {"time": 0, "name": "start"}, {"time": 2, "name": "end"}]},
            {"id": "bez", "duration": 1, "fade_in": 0, "fade_out": 0,
             "curves": [{"param": "C", "keys": [[0, 0, "bezier", 0.5, 0, 0.5, 1], [1, 1]]},
                        {"param": "A", "keys": [[0, 0, "smooth"], [1, 2]]}]},
            {"id": "loop", "duration": 1, "loop": True, "fade_in": 0.5, "fade_out": 0.5,
             "curves": [one("A", 1)], "events": [{"time": 0.5, "name": "tick"}]},
            {"id": "fade", "duration": 2, "fade_in": 0.5, "fade_out": 0.5, "curves": [one("A", 1)],
             "events": [{"time": 1.8, "name": "late"}, {"time": 2, "name": "done"}]},
            {"id": "percurve", "duration": 2, "fade_in": 0.5, "fade_out": 0.5,
             "curves": [one("A", 1), one("C", 1, fade_in=0, fade_out=0)]},
            {"id": "neg", "duration": 4, "fade_in": 0.5, "fade_out": 0.5, "curves": [one("A", -1)]},
            {"id": "grp", "duration": 1, "loop": True, "fade_in": 0, "fade_out": 0,
             "curves": [{"group": "g1", "keys": [[0, 0.25]]}, {"model": True, "keys": [[0, 0.5]]}]},
            {"id": "idle", "duration": 1, "loop": True, "fade_in": 0.2, "fade_out": 0.2, "curves": [one("A", -0.5)]},
            {"id": "onlyC", "duration": 3, "fade_in": 0, "fade_out": 0, "curves": [one("C", 2)]},
        ],
        "expressions": [
            {"id": "smile", "fade": 0.5, "items": [{"param": "A", "mode": "add", "value": 0.3},
                                                    {"param": "B", "mode": "multiply", "value": 2},
                                                    {"param": "D", "mode": "override", "value": 0.2}]},
            {"id": "angry", "fade": 0.5, "items": [{"param": "A", "mode": "add", "value": -0.4}]},
        ],
    }


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf-8") as f:
        json.dump(basic(), f, indent=1)
    if len(sys.argv) > 2:
        with open(sys.argv[2], "w", encoding="utf-8") as f:
            json.dump(behave(), f, indent=1)
    if len(sys.argv) > 6:
        with open(sys.argv[6], "w", encoding="utf-8") as f:
            json.dump(v16(), f, indent=1)
    if len(sys.argv) > 5:
        with open(sys.argv[5], "w", encoding="utf-8") as f:
            json.dump(v15(), f, indent=1)
    if len(sys.argv) > 4:
        with open(sys.argv[4], "w", encoding="utf-8") as f:
            json.dump(extra(), f, indent=1)
    if len(sys.argv) > 3:
        with open(sys.argv[3], "w", encoding="utf-8") as f:
            json.dump(motion(), f, indent=1)
