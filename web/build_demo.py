#!/usr/bin/env python3
"""把 WASM 核心、占位模型、贴图和脚本内嵌成一个可以直接双击打开的 web/demo.html。
先运行过 ./build.sh 的前半部分（生成 build/mimus2d_core.wasm）。"""
import base64
import pathlib
import subprocess

root = pathlib.Path(__file__).resolve().parent.parent
build = root / "build"
web = root / "web"

subprocess.run(["python3", str(root / "demo/make_placeholder.py"),
                str(build / "placeholder.json"), str(build / "placeholder.png")], check=True)
subprocess.run(["python3", str(root / "tools/mimusc.py"),
                str(build / "placeholder.json"), str(build / "placeholder.mimus")], check=True)
subprocess.run(["npx", "tsc", "-p", "."], cwd=web, check=True)
subprocess.run(["npx", "esbuild", "demo/demo.ts", "--bundle", "--format=iife", "--target=es2019",
                "--minify", f"--outfile={build / 'demo.js'}", "--log-level=warning"], cwd=web, check=True)


def b64(p):
    return base64.b64encode(p.read_bytes()).decode("ascii")


html = (web / "demo/template.html").read_text(encoding="utf-8")
html = (html.replace("__WASM__", b64(build / "mimus2d_core.wasm"))
            .replace("__MODEL__", b64(build / "placeholder.mimus"))
            .replace("__TEXTURE__", b64(build / "placeholder.png"))
            .replace("__SCRIPT__", (build / "demo.js").read_text(encoding="utf-8").replace("</script", "<\\/script")))
out = web / "demo.html"
out.write_text(html, encoding="utf-8")
print(f"{out.relative_to(root)}: {out.stat().st_size} 字节")
