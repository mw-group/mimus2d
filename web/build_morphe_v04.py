#!/usr/bin/env python3
"""生成 web/morphe_v04.html：Morphe v04 测试页（半身 + 全身），内含 v03 供对比，双击即可打开。

素材是 Codex 交付的分层图（不修改）。默认位置是仓库内的 assets/，
也可以用第一个命令行参数指定。核心用发布版，模型和图集都用项目密钥封装。
需要先运行过 ./build.sh 的前半部分。
"""
import json
import pathlib
import subprocess
import sys

from buildlib import b64, build, bundle, fill, root, sealed

assets = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / "assets"
v01 = assets / "morphe-fullbody-v01"
items = []
for ver in ("v04", "v03"):
    bust, full = assets / f"morphe-bust-{ver}", assets / f"morphe-fullbody-{ver}"
    for d in (bust, full, v01):
        if not d.exists():
            sys.exit(f"找不到素材目录: {d}")
    rig = str(root / f"demo/morphe/rig_{ver}.py")
    out = lambda key, ext: build / f"morphe_{ver}_{key}{ext}"
    subprocess.run(["python3", rig, "bust", str(bust), str(out("bust", ".json")), str(out("bust", "_atlas.png"))], check=True)
    subprocess.run(["python3", rig, "full", str(full), str(out("full", ".json")), str(out("full", "_atlas.png")),
                    str(v01 / "model.json")], check=True)
    for key, title in (("bust", "半身（高清）"), ("full", "全身")):
        subprocess.run(["python3", str(root / "tools/mimusc.py"), str(out(key, ".json")), str(out(key, ".mimus"))],
                       check=True, stdout=subprocess.DEVNULL)
        item = {"key": key, "version": ver, "title": title}
        if True:            # 两个版本都用模型包：模型和贴图在同一个加密文件里
            subprocess.run(["python3", str(root / "tools/mimus_pack.py"), str(out(key, ".mimp")), str(out(key, ".mimus")),
                            str(out(key, "_atlas.png"))], check=True, stdout=subprocess.DEVNULL)
            item["pack"] = b64(sealed("pack", out(key, ".mimp")))
        else:               # v02 保持原来的方式（模型和贴图各封装一个文件），两种加载路径都在用
            item["model"] = b64(sealed("model", out(key, ".mimus")))
            item["texture"] = b64(sealed("texture", out(key, "_atlas.png")))
        items.append({**item,
                      "info": json.loads(out(key, ".info.json").read_text(encoding="utf-8"))})

labels = {
    "motion:nod": "点头", "motion:shake": "摇头", "motion:tilt": "歪头疑问", "motion:startle": "吓一跳",
    "motion:look_around": "左右张望",
    "Flush": "皮肤泛红", "Pale": "皮肤发白", "Shade": "整体变暗",
    "expr:shy": "害羞", "expr:angry": "生气",
    "expr:happy": "开心", "expr:surprised": "惊讶", "expr:sleepy": "犯困", "expr:serious": "认真",
    "BodyX": "移重心", "BodyZ": "身体倾斜", "Breath": "呼吸", "Phones": "耳机轻晃",
    "HeadX": "左右转脸", "HeadY": "抬头低头", "HeadZ": "歪头",
    "EyeOpenL": "左眼开合", "EyeOpenR": "右眼开合", "EyeBallX": "视线横移", "EyeBallY": "视线上下",
    "BrowL": "左眉", "BrowR": "右眉", "MouthOpen": "嘴部开合", "MouthForm": "嘴角（负 = 撇嘴，正 = 笑）",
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

fill("demo/morphe_v04_template.html", "morphe_v04.html", {
    "__WASM__": b64(build / "mimus2d_core_release.wasm"),
    "__ASSETS__": json.dumps(items, ensure_ascii=False),
    "__LABELS__": json.dumps(labels, ensure_ascii=False),
    "__SCRIPT__": bundle("demo/morphe_v03.ts", "morphe_v04.js"),
})
