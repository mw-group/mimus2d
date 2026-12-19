#!/usr/bin/env python3
"""生成 web/morphe.html：Morphe 接入测试页，双击即可打开。

素材取自 Codex 的交付目录（不复制、不修改），默认位置是和 mimus2d 并列的
codex/assets/mimus2d/morphe-fullbody-v01，也可以用第一个命令行参数指定。
需要先运行过 ./build.sh（生成 build/mimus2d_core.wasm）。
"""
import base64
import json
import pathlib
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
build = root / "build"
web = root / "web"
src = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / "codex/assets/mimus2d/morphe-fullbody-v01"
if not (src / "model.json").exists():
    sys.exit(f"找不到 Codex 的素材目录: {src}")

subprocess.run(["python3", str(root / "demo/morphe/rebind.py"), str(src / "model.json"), str(build / "morphe.json")], check=True)
subprocess.run(["python3", str(root / "tools/mimusc.py"), str(build / "morphe.json"), str(build / "morphe.mimus")], check=True)
subprocess.run(["npx", "tsc", "-p", "."], cwd=web, check=True)
subprocess.run(["npx", "esbuild", "demo/morphe.ts", "--bundle", "--format=iife", "--target=es2019",
                "--minify", f"--outfile={build / 'morphe.js'}", "--log-level=warning"], cwd=web, check=True)

layers = json.loads((src / "layers.json").read_text(encoding="utf-8"))
labels = {p["id"]: p["label"] for p in layers["parameters"]}
labels.update({"HairBack": "后发", "HairLongL": "左长发", "HairLongR": "右长发", "HairSideL": "左侧发",
               "Fringe": "刘海和右侧发"})
names = {l["id"]: l.get("name", "") for l in layers["layers"]}


def b64(p):
    return base64.b64encode(p.read_bytes()).decode("ascii")


html = (web / "demo/morphe_template.html").read_text(encoding="utf-8")
html = (html.replace("__WASM__", b64(build / "mimus2d_core.wasm"))
            .replace("__MODEL__", b64(build / "morphe.mimus"))
            .replace("__TEXTURE__", b64(src / "atlas.png"))
            .replace("__LABELS__", json.dumps(labels, ensure_ascii=False))
            .replace("__LAYERS__", json.dumps(names, ensure_ascii=False))
            .replace("__SCRIPT__", (build / "morphe.js").read_text(encoding="utf-8").replace("</script", "<\\/script")))
out = web / "morphe.html"
out.write_text(html, encoding="utf-8")
print(f"{out.relative_to(root)}: {out.stat().st_size} 字节")
