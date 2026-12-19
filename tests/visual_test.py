#!/usr/bin/env python3
"""画面回归测试：把 Morphe v04 摆成一组固定的姿势，截图，和 tests/visual/ref/ 里的基准图比较。

生活里的例子：装修完拍一组照片存档，以后每次动了水电，再站在同样的位置拍一遍，
两组照片逐张对比，哪里变了一眼就能看出来。这里的“照片”就是基准图。

用法：
  python3 tests/visual_test.py            比较；有差别就失败，差别图写到 build/visual/
  python3 tests/visual_test.py --update   画面是有意改的：用现在的结果覆盖基准图

需要 Chrome 和 Python 的 playwright、Pillow；需要先生成 web/morphe_v04.html。
画面是用软件渲染（不经过显卡）出的，所以同一台机器上每次结果相同；换机器可能有极小的差别，
因此比较时允许少量像素有轻微不同。
"""
import asyncio
import json
import pathlib
import sys

from PIL import Image, ImageChops
from playwright.async_api import async_playwright

root = pathlib.Path(__file__).resolve().parent.parent
ref_dir, out_dir = root / "tests/visual/ref", root / "build/visual"
cases = json.loads((root / "tests/visual/cases.json").read_text(encoding="utf-8"))
update = "--update" in sys.argv
CHROME = next((p for p in ("/usr/bin/google-chrome", "/usr/bin/chromium", "/usr/bin/chromium-browser") if pathlib.Path(p).exists()), None)
SIZE = 450            # 基准图的边长（页面上的画布是 900，缩一半存）
LEVEL = 24            # 一个像素的颜色差超过这个数（0..255）才算“不同”
ALLOWED = 0.0001      # 不同的像素不超过 0.01%（约 20 个像素）算通过

SET_POSE = """(d) => {
  document.querySelectorAll('#params .row').forEach((r) => {
    const n = r.querySelector('.name').title, i = r.querySelector('input');
    if (n in d) i.value = d[n] === 'max' ? i.max : d[n] === 'min' ? i.min : d[n];
  });
}"""
# 脸部特写：对准“脸”这一层的中心（两套素材的画布大小不同，不能写死坐标）
FACE = """(scale) => {
  const t = window.mimusTest; t.zoom(0, 0, 0);
  const v = document.getElementById('view');
  const k = [...v.options].findIndex((o) => o.textContent.includes('脸'));
  if (k >= 0) { v.value = String(k); v.dispatchEvent(new Event('change')); }
  return k;
}"""


async def shoot():
    shots = {}
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path=CHROME, args=["--use-gl=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"])
        pg = await b.new_page(viewport={"width": 1240, "height": 900}, device_scale_factor=1)
        errors = []
        pg.on("pageerror", lambda e: errors.append(str(e)))
        await pg.goto((root / "web/morphe_v04.html").as_uri() + "?test")
        await pg.wait_for_function("window.mimusTest", timeout=180000)
        await pg.evaluate("(() => { const e = document.getElementById('idle'); e.checked = false; e.dispatchEvent(new Event('change')); })()")
        await pg.evaluate("document.getElementById('fps').style.display = 'none'")     # 帧率的数字每次不同，不能进截图
        box = await pg.locator("canvas").first.bounding_box()
        for c in cases:
            await pg.evaluate(f"window.mimusTest.select('v04', '{c['kind']}')")
            await pg.evaluate("document.getElementById('reset').click()")
            await pg.evaluate(f"window.mimusTest.expression({json.dumps(c.get('expr'))})")
            await pg.evaluate("(() => { window.mimusTest.zoom(0, 0, 0); const v = document.getElementById('view'); v.value = '0'; v.dispatchEvent(new Event('change')); })()")
            if "zoom" in c:
                z = c["zoom"]
                await pg.evaluate(f"window.mimusTest.zoom({z[0]}, {z[1]}, {z[2]})")
            if "face" in c:
                await pg.evaluate(FACE, c["face"])
            # 先回到默认姿势等物理停稳（上一个姿势留下的摆动不能带进这一张），再摆姿势，再等它停稳
            await pg.evaluate("window.mimusTest.settle(30)")
            await pg.evaluate(SET_POSE, c.get("pose", {}))
            await pg.evaluate("window.mimusTest.settle(30)")
            png = await pg.screenshot(clip=box)
            tmp = out_dir / f"{c['name']}.raw.png"
            tmp.write_bytes(png)
            shots[c["name"]] = Image.open(tmp).convert("RGB").resize((SIZE, SIZE), Image.BOX)
            tmp.unlink()
        await b.close()
    return shots, errors


def main():
    if not CHROME:
        sys.exit("找不到 Chrome")
    out_dir.mkdir(parents=True, exist_ok=True)
    shots, errors = asyncio.run(shoot())
    if errors:
        sys.exit("页面报错: " + "; ".join(errors[:3]))
    if update:
        ref_dir.mkdir(parents=True, exist_ok=True)
        for old in ref_dir.glob("*.png"):
            if old.stem not in shots:
                old.unlink()
        for name, im in shots.items():
            im.save(ref_dir / f"{name}.png")
        print(f"画面回归测试：已更新 {len(shots)} 张基准图")
        return
    failed = []
    worst = 0.0
    for name, im in shots.items():
        ref = ref_dir / f"{name}.png"
        if not ref.exists():
            failed.append(f"{name}：没有基准图（先运行 --update）")
            continue
        d = ImageChops.difference(im, Image.open(ref).convert("RGB")).convert("L").point(lambda v: 255 if v > LEVEL else 0)
        share = d.histogram()[255] / (SIZE * SIZE)
        worst = max(worst, share)
        if share > ALLOWED:
            im.save(out_dir / f"{name}.now.png")
            d.save(out_dir / f"{name}.diff.png")
            failed.append(f"{name}：{share * 100:.2f}% 的像素不同（现在的图和差别图在 build/visual/）")
    if failed:
        sys.exit("画面回归测试失败：\n  " + "\n  ".join(failed))
    print(f"画面回归测试：{len(shots)} 张全部一致（差别最大的一张有 {worst * 100:.3f}% 的像素不同，允许 {ALLOWED * 100:.2f}%）")


main()
