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


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf-8") as f:
        json.dump(basic(), f, indent=1)
