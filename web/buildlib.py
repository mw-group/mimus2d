"""两个演示页的构建脚本共用的部分。"""
import base64
import json
import os
import pathlib
import re
import subprocess

root = pathlib.Path(__file__).resolve().parent.parent
build = root / "build"
web = root / "web"
key = pathlib.Path(os.environ.get("MIMUS_KEY", root / "keys/dev.key"))


def b64(path):
    return base64.b64encode(path.read_bytes()).decode("ascii")


def sealed(kind, path):
    """用项目密钥封装一个文件，返回封装后的路径。"""
    out = build / (path.name + ".sealed")
    subprocess.run(["python3", str(root / "tools/mimus_seal.py"), str(key), kind, str(path), str(out)],
                   check=True, stdout=subprocess.DEVNULL)
    return out


def bundle(entry, out_name):
    """类型检查 + 打包成一个脚本，并把核心的导出名换成发布版核心里的短名字。

    这样页面里既没有 mimus_update 这类可读的名字，也不需要附带对照表。
    """
    subprocess.run(["npx", "tsc", "-p", "."], cwd=web, check=True)
    out = build / out_name
    subprocess.run(["npx", "esbuild", entry, "--bundle", "--format=iife", "--target=es2019",
                    "--minify", f"--outfile={out}", "--log-level=warning"], cwd=web, check=True)
    js = out.read_text(encoding="utf-8")
    names = json.loads((build / "export_map.json").read_text())
    for name in sorted(names, key=len, reverse=True):
        if name.startswith("mimus_"):
            js, n = re.subn(r"\b%s\b" % re.escape(name), names[name], js)
    js = re.sub(r"\.memory\b", "." + names["memory"], js)
    left = re.findall(r"mimus_[a-z_]+", js)
    if left:
        raise SystemExit(f"脚本里还有没换掉的导出名: {sorted(set(left))[:5]}")
    return js.replace("</script", "<\\/script")


def fill(template, out, values):
    html = (web / template).read_text(encoding="utf-8")
    for k, v in values.items():
        html = html.replace(k, v)
    path = web / out
    path.write_text(html, encoding="utf-8")
    print(f"{path.relative_to(root)}: {path.stat().st_size} 字节")
