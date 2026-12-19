#!/usr/bin/env python3
"""生成 web/morphe_v02.html：Morphe v02 测试页（半身 + 全身），双击即可打开。

素材取自 Codex 的交付目录（不复制、不修改）。默认位置是和 mimus2d 并列的 codex/assets/mimus2d，
也可以用第一个命令行参数指定。核心用发布版，模型和图集都用项目密钥封装。
需要先运行过 ./build.sh 的前半部分。
"""
import json
import pathlib
import subprocess
import sys

from buildlib import b64, build, bundle, fill, root, sealed

assets = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / "codex/assets/mimus2d"
bust, full, v01 = assets / "morphe-bust-v02", assets / "morphe-fullbody-v02", assets / "morphe-fullbody-v01"
for d in (bust, full, v01):
    if not d.exists():
        sys.exit(f"找不到素材目录: {d}")

rig = str(root / "demo/morphe/rig_v02.py")
subprocess.run(["python3", rig, "bust", str(bust), str(build / "morphe_bust.json"), str(build / "morphe_bust_atlas.png")], check=True)
subprocess.run(["python3", rig, "full", str(full), str(build / "morphe_full.json"), str(build / "morphe_full_atlas.png"),
                str(v01 / "model.json")], check=True)

items = []
for key, title in (("bust", "半身（高清）"), ("full", "全身")):
    subprocess.run(["python3", str(root / "tools/mimusc.py"), str(build / f"morphe_{key}.json"),
                    str(build / f"morphe_{key}.mimus")], check=True, stdout=subprocess.DEVNULL)
    items.append({"key": key, "title": title,
                  "model": b64(sealed("model", build / f"morphe_{key}.mimus")),
                  "texture": b64(sealed("texture", build / f"morphe_{key}_atlas.png")),
                  "info": json.loads((build / f"morphe_{key}.info.json").read_text(encoding="utf-8"))})

labels = {
    "BodyX": "移重心", "BodyZ": "身体倾斜", "Breath": "呼吸", "Phones": "耳机轻晃",
    "HeadX": "左右转脸", "HeadY": "抬头低头", "HeadZ": "歪头",
    "EyeOpenL": "左眼开合", "EyeOpenR": "右眼开合", "EyeBallX": "视线横移", "EyeBallY": "视线上下",
    "BrowL": "左眉", "BrowR": "右眉", "MouthOpen": "嘴部开合",
    "FringeL": "左刘海", "FringeC": "中刘海", "FringeR": "右刘海和发夹",
    "HairSideL": "左鬓发", "HairSideR": "右鬓发", "Curl": "呆毛",
    "HairBack": "后发", "HairBack2": "后发·发梢",
    "HairLongLOut": "左长发·外", "HairLongLOut2": "左长发·外·发梢",
    "HairLongLIn": "左长发·内", "HairLongLIn2": "左长发·内·发梢",
    "HairLongROut": "右长发·外", "HairLongROut2": "右长发·外·发梢",
    "HairLongRIn": "右长发·内", "HairLongRIn2": "右长发·内·发梢",
}
for s, side in (("L", "左"), ("R", "右")):
    labels.update({f"Arm{s}": f"{side}肩", f"Elbow{s}": f"{side}肘", f"Wrist{s}": f"{side}腕",
                   f"Thigh{s}": f"{side}髋", f"Knee{s}": f"{side}膝", f"Ankle{s}": f"{side}踝",
                   f"Foot{s}": f"{side}脚尖", f"Lift{s}": f"{side}抬脚"})

fill("demo/morphe_v02_template.html", "morphe_v02.html", {
    "__WASM__": b64(build / "mimus2d_core_release.wasm"),
    "__ASSETS__": json.dumps(items, ensure_ascii=False),
    "__LABELS__": json.dumps(labels, ensure_ascii=False),
    "__SCRIPT__": bundle("demo/morphe_v02.ts", "morphe_v02.js"),
})
