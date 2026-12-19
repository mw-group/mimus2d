#!/usr/bin/env python3
"""生成 web/demo.html：占位角色的演示页，双击即可打开。
核心用发布版（只接受封装文件、导出名已替换），模型和贴图都用项目密钥封装。
需要先运行过 ./build.sh 的前半部分。"""
import subprocess

from buildlib import b64, build, bundle, fill, root, sealed

subprocess.run(["python3", str(root / "demo/make_placeholder.py"),
                str(build / "placeholder.json"), str(build / "placeholder.png")], check=True)
subprocess.run(["python3", str(root / "tools/mimusc.py"),
                str(build / "placeholder.json"), str(build / "placeholder.mimus")], check=True)
fill("demo/template.html", "demo.html", {
    "__WASM__": b64(build / "mimus2d_core_release.wasm"),
    "__MODEL__": b64(sealed("model", build / "placeholder.mimus")),
    "__TEXTURE__": b64(sealed("texture", build / "placeholder.png")),
    "__SCRIPT__": bundle("demo/demo.ts", "demo.js"),
})
