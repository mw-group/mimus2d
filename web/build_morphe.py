#!/usr/bin/env python3
"""生成 web/morphe.html：Morphe 接入测试页，双击即可打开。

素材取自 Codex 的交付目录（不复制、不修改），默认位置是和 mimus2d 并列的
codex/assets/mimus2d/morphe-fullbody-v01，也可以用第一个命令行参数指定。
核心用发布版，模型和贴图都用项目密钥封装。需要先运行过 ./build.sh 的前半部分。
"""
import json
import pathlib
import subprocess
import sys

from buildlib import b64, build, bundle, fill, root, sealed

src = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / "codex/assets/mimus2d/morphe-fullbody-v01"
if not (src / "model.json").exists():
    sys.exit(f"找不到 Codex 的素材目录: {src}")

subprocess.run(["python3", str(root / "demo/morphe/rig_v01.py"), str(src), str(build / "morphe.json")], check=True)
subprocess.run(["python3", str(root / "tools/mimusc.py"), str(build / "morphe.json"), str(build / "morphe.mimus")], check=True)

layers = json.loads((src / "layers.json").read_text(encoding="utf-8"))
labels = {p["id"]: p["label"] for p in layers["parameters"]}
labels.update({"HairBack": "后发", "HairLongL": "左长发", "HairLongR": "右长发", "HairSideL": "左侧发",
               "Fringe": "刘海和右侧发", "HairBack2": "后发·发梢", "HairLongL2": "左长发·发梢",
               "HairLongR2": "右长发·发梢"})
names = {l["id"]: l.get("name", "") for l in layers["layers"]}

atlas = build / "morphe_atlas.png"
atlas.write_bytes((src / "atlas.png").read_bytes())
fill("demo/morphe_template.html", "morphe.html", {
    "__WASM__": b64(build / "mimus2d_core_release.wasm"),
    "__MODEL__": b64(sealed("model", build / "morphe.mimus")),
    "__TEXTURE__": b64(sealed("texture", atlas)),
    "__LABELS__": json.dumps(labels, ensure_ascii=False),
    "__LAYERS__": json.dumps(names, ensure_ascii=False),
    "__SCRIPT__": bundle("demo/morphe.ts", "morphe.js"),
})
