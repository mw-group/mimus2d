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
    if len(sys.argv) > 4:
        with open(sys.argv[4], "w", encoding="utf-8") as f:
            json.dump(extra(), f, indent=1)
    if len(sys.argv) > 3:
        with open(sys.argv[3], "w", encoding="utf-8") as f:
            json.dump(motion(), f, indent=1)
