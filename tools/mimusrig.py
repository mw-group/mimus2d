"""mimusrig —— 自动绑定用的函数库：从分层 PNG 生成网格和关键形状。只在我们自己这边运行。

对应 docs/FEATURES.md 的 G2–G9。用法见 demo/morphe/rig_v02.py。

坐标约定：输入都是画布像素（左上角为原点，y 向下）。每个函数返回的偏移量可以直接
写进模型 JSON 的 "adds"（叠加式关键形状）。
"""
import math

from PIL import Image


# —— G3：按图层的不透明区域铺网格 ——

def pack_atlas(layers, src_dir, size=4096, pad=3, scale=1.0):
    """G2：把每个图层裁到它的包围矩形，拼进一张图集。

    layers：[{"id", "file", "rect": [左, 上, 宽, 高]}, ...]。
    返回 (图集图像, {图层 id: [图集里的 左, 上, 宽, 高]})。scale 小于 1 时整体缩小后再拼。
    做法是最简单的“按高度排序，一行一行往下排”；放不下时报错，由调用方调小 scale 或加大 size。
    """
    import pathlib
    src_dir = pathlib.Path(src_dir)
    items = []
    for l in layers:
        x, y, w, h = l["rect"]
        img = Image.open(src_dir / l["file"]).convert("RGBA").crop((x, y, x + w, y + h))
        if scale != 1.0:
            img = img.resize((max(1, round(w * scale)), max(1, round(h * scale))), Image.LANCZOS)
        items.append((l["id"], img))
    items.sort(key=lambda it: -it[1].height)
    atlas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    where = {}
    x = y = pad
    row_h = 0
    for lid, img in items:
        if x + img.width + pad > size:
            x = pad
            y += row_h + pad
            row_h = 0
        if y + img.height + pad > size or img.width + 2 * pad > size:
            raise ValueError(f"图集 {size}×{size} 放不下（排到 {lid} 时满了）")
        atlas.paste(img, (x, y))
        where[lid] = [x, y, img.width, img.height]
        x += img.width + pad
        row_h = max(row_h, img.height)
    return atlas, where


def make_mesh(image_path, rect, atlas, atlas_size, cell=None, target_cells=10, min_cell=8):
    """给一张图层铺三角网格。

    rect：图层在画布上的包围矩形 [左, 上, 宽, 高]；atlas：它在图集里的 [左, 上, 宽, 高]
    （宽高可以和 rect 不同，表示图集里是缩放过的）；atlas_size：图集的边长。
    只保留盖到不透明像素的格子，所以网格大致贴着图的轮廓。
    返回 (点列表 [(x, y), ...]（画布坐标）, uv 平铺列表, 索引列表)。
    """
    x0, y0, w, h = rect
    sx, sy = atlas[2] / w, atlas[3] / h
    alpha = Image.open(image_path).getchannel("A").crop((x0, y0, x0 + w, y0 + h))
    if cell is None:
        cell = max(min_cell, int(round(max(w, h) / target_cells)))
    nx = max(1, int(math.ceil(w / cell)))
    ny = max(1, int(math.ceil(h / cell)))
    xs = [min(i * cell, w) for i in range(nx + 1)]
    ys = [min(j * cell, h) for j in range(ny + 1)]

    keep = [[False] * nx for _ in range(ny)]
    for j in range(ny):
        for i in range(nx):
            box = (max(xs[i] - 1, 0), max(ys[j] - 1, 0), min(xs[i + 1] + 1, w), min(ys[j + 1] + 1, h))
            if box[2] > box[0] and box[3] > box[1] and alpha.crop(box).getextrema()[1] > 8:
                keep[j][i] = True
    if not any(any(r) for r in keep):
        keep[0][0] = True

    index = {}
    pts, uvs, idx = [], [], []

    def vertex(i, j):
        if (i, j) not in index:
            index[(i, j)] = len(pts)
            pts.append((float(x0 + xs[i]), float(y0 + ys[j])))
            uvs.extend([(atlas[0] + xs[i] * sx) / atlas_size, (atlas[1] + ys[j] * sy) / atlas_size])
        return index[(i, j)]

    for j in range(ny):
        for i in range(nx):
            if keep[j][i]:
                a, b, c, d = vertex(i, j), vertex(i + 1, j), vertex(i, j + 1), vertex(i + 1, j + 1)
                idx.extend([a, b, c, b, d, c])
    return pts, uvs, idx


# —— G4、G5：按深度转头 ——

class Head:
    """把头近似成一个被压扁的球。center：脸的中心；radius：球的半径（像素）。

    生活里的例子：在气球上贴贴纸，转动气球。贴在正面中央的贴纸横向移动得最多，
    贴在边缘的几乎不动、只是变窄；贴在气球背面的往反方向走。
    每个点的“前后位置” z 决定它移动多少：

        新 x = x·cos(角度) + z·sin(角度)

    flatten 把球压扁（1 = 正圆球）。真按球算，五官会移动得过头，看起来像面具在滑。
    """

    def __init__(self, center, radius, flatten=0.75, yaw_deg=16.0, pitch_deg=11.0):
        self.cx, self.cy = center
        self.r = radius
        self.flatten = flatten
        self.yaw = yaw_deg
        self.pitch = pitch_deg

    def depth_at(self, x, y, depth, curved):
        z = depth
        if curved:
            dx, dy = x - self.cx, y - self.cy
            z += self.flatten * math.sqrt(max(self.r * self.r - dx * dx - 0.55 * dy * dy, 0.0))
        return z

    def turn_delta(self, pts, depth, curved, yaw_amount=0.0, pitch_amount=0.0):
        """yaw_amount / pitch_amount：-1..1，对应参数 HeadX / HeadY 的值。
        yaw 为正 = 脸转向画面右；pitch 为正 = 低头。返回每个点的偏移 [dx, dy, ...]。"""
        a = math.radians(self.yaw * yaw_amount)
        b = math.radians(self.pitch * pitch_amount)
        out = []
        for (x, y) in pts:
            dx, dy = x - self.cx, y - self.cy
            z = self.depth_at(x, y, depth, curved)
            out.append(dx * math.cos(a) + z * math.sin(a) - dx)
            out.append(dy * math.cos(b) + z * math.sin(b) - dy)
        return out

    def turn_adds(self, pts, depth, curved, yaw_param="HeadX", pitch_param="HeadY", smooth=False):
        """生成转头、点头两组叠加（各 3 个关键形状）。smooth：中间走曲线，经过正面时不会折一下。"""
        return [
            {"axes": [{"param": yaw_param, "keys": [-1, 0, 1], "smooth": smooth}],
             "keyforms": [{"points": self.turn_delta(pts, depth, curved, yaw_amount=v)} for v in (-1, 0, 1)]},
            {"axes": [{"param": pitch_param, "keys": [-1, 0, 1], "smooth": smooth}],
             "keyforms": [{"points": self.turn_delta(pts, depth, curved, pitch_amount=v)} for v in (-1, 0, 1)]},
        ]


# —— 头发等悬垂物的摆动 ——

def swing_delta(pts, root_y, length, amp, power=1.5, upward=False, lift=0.12, start=0.0):
    """一束头发被甩向一侧时每个点的偏移。

    生活里的例子：手里提着一根绳子，上端不动，越往下甩得越开。
    root_y 是不动的那一端；length 是从那里到发梢的长度；amp 是发梢的最大横向位移。
    upward=True 用于向上翘的呆毛（根在下、梢在上）。lift：甩开时发梢略微抬起的比例。
    start：从发束的几成处才开始动（0 = 整束，0.45 = 只有下半段）。配合两节的摆锤链，
    一个参数管整束、另一个只管下半段，发梢就能比发根晚一拍。
    """
    out = []
    for (_, y) in pts:
        t = (root_y - y) if upward else (y - root_y)
        w = min(max((t / length - start) / (1.0 - start), 0.0), 1.2) ** power
        out.append(amp * w)
        out.append(-abs(amp) * w * lift)
    return out


def swing_add(pts, param, root_y, length, amp, **kw):
    return {"axes": [{"param": param, "keys": [-1, 0, 1]}],
            "keyforms": [{"points": swing_delta(pts, root_y, length, amp * v, **kw)} for v in (-1, 0, 1)]}


def offset_add(pts, param, dx, dy):
    """整层平移：参数 -1 → (-dx, -dy)，+1 → (dx, dy)。眼珠、眉毛用。"""
    return {"axes": [{"param": param, "keys": [-1, 0, 1]}],
            "keyforms": [{"points": [c for _ in pts for c in (dx * v, dy * v)]} for v in (-1, 0, 1)]}


# —— 关节处的局部变形 ——

def joint_blend_add(pts, joint, param, keys, band, toward=(0.0, -1.0), angles=None):
    """让肢体靠近关节的那一小段不跟着转，留在上一段肢体里面。

    生活里的例子：弯曲胳膊时，前臂靠近肘部的那一截其实还“塞”在上臂的袖口里，
    只有离开肘部一段距离之后才完全跟着前臂走。没有这个处理的话，前臂是一整块硬板绕着肘转，
    转到大角度时藏在上臂里的那一头会从另一侧戳出来，或者在外侧留下缺口。

    pts：这段肢体的网格点（画布坐标）；joint：关节位置；param/keys：关节的参数和关键值；
    angles：每个关键值对应转了多少度（不给时认为参数值就是度数）；band：从关节往上一段肢体方向多远之内逐渐“不跟着转”；
    toward：上一段肢体所在的方向（默认向上）。
    """
    tx, ty = toward
    kfs = []
    for deg in (angles if angles is not None else keys):
        out = []
        for (x, y) in pts:
            dx, dy = x - joint[0], y - joint[1]
            along = dx * tx + dy * ty                      # 往上一段肢体方向伸进去多远
            u = min(max(along / band, 0.0), 1.0)
            w = u * u * (3 - 2 * u)
            a = math.radians(-deg * w)                     # 伸进去越深，往回转得越多
            out.append(dx * math.cos(a) - dy * math.sin(a) - dx)
            out.append(dx * math.sin(a) + dy * math.cos(a) - dy)
        kfs.append({"points": out})
    return {"axes": [{"param": param, "keys": list(keys)}], "keyforms": kfs}


def joint_follow_add(pts, joint, param, keys, band, toward=(0.0, -1.0), angles=None):
    """joint_blend_add 的另一半：让上一段肢体伸过关节的那一小截跟着下一段一起转。

    生活里的例子：手腕弯的时候，前臂最末端贴着手的那一圈皮肤是跟着手走的。
    joint_blend_add 让“下一段靠近关节的部分少转”，这个函数让“上一段伸过关节的部分跟着转”，
    两边用的是同一条“离关节多远转多少”的曲线，所以两个图层在重叠的地方形状始终一致，
    轮廓线不会在关节处错开一个小台阶。

    pts：上一段肢体的网格点；joint：关节位置；param/keys/angles：关节的参数、关键值和对应的角度；
    band、toward 和 joint_blend_add 用同一组值。
    """
    tx, ty = toward
    kfs = []
    for deg in (angles if angles is not None else keys):
        out = []
        for (x, y) in pts:
            dx, dy = x - joint[0], y - joint[1]
            along = dx * tx + dy * ty                      # 往上一段肢体方向离关节多远（过了关节为负）
            u = min(max(along / band, 0.0), 1.0)
            w = 1 - u * u * (3 - 2 * u)                    # 过了关节 = 1（完全跟着转），往回 band 以内逐渐减到 0
            a = math.radians(deg * w)
            out.append(dx * math.cos(a) - dy * math.sin(a) - dx)
            out.append(dx * math.sin(a) + dy * math.cos(a) - dy)
        kfs.append({"points": out})
    return {"axes": [{"param": param, "keys": list(keys)}], "keyforms": kfs}


# —— 小工具 ——

def flat(pts, origin=(0.0, 0.0)):
    """点列表 → 平铺的数，并换算成以 origin 为原点的坐标（给挂在轴心下的网格用）。"""
    return [c for (x, y) in pts for c in (x - origin[0], y - origin[1])]


def squash_y(pts, line_y, factor, dy=0.0):
    """把点在竖直方向上向 line_y 压扁，再整体下移 dy。闭眼、嘴的开合用。"""
    return [(x, line_y + (y - line_y) * factor + dy) for (x, y) in pts]


# —— 粘合：两个网格在关节附近成对的顶点 ——

def glue_pairs(pts_a, pts_b, center, radius, w=0.5, max_dist=None, bands=((0.5, 1.0), (0.8, 0.6), (1.0, 0.25))):
    """在关节 center 周围 radius 以内，给 a 的每个顶点找 b 里最近的一个顶点配成一对（一个顶点只配一次）。

    返回 [(力度, [[a 的顶点, b 的顶点, w, 间距x, 间距y], ...]), ...]：离关节越远的一圈力度越小，
    这样粘住的部分和没粘的部分之间是渐变的，不会在边界上折一下。
    间距 = 默认姿势下两个顶点的相对位置，核心会一直保持它，所以两个网格的顶点不需要事先对齐。
    """
    import math
    max_dist = max_dist if max_dist is not None else radius * 0.3
    near = lambda p: math.hypot(p[0] - center[0], p[1] - center[1])
    cand = []
    for i, pa in enumerate(pts_a):
        da = near(pa)
        if da > radius:
            continue
        for j, pb in enumerate(pts_b):
            d = math.hypot(pb[0] - pa[0], pb[1] - pa[1])
            if d <= max_dist:
                cand.append((d, i, j, da))
    cand.sort()
    used_a, used_b, out = set(), set(), [[] for _ in bands]
    for d, i, j, da in cand:
        if i in used_a or j in used_b:
            continue
        used_a.add(i)
        used_b.add(j)
        for k, (limit, _) in enumerate(bands):
            if da <= radius * limit:
                out[k].append([i, j, w, pts_b[j][0] - pts_a[i][0], pts_b[j][1] - pts_a[i][1]])
                break
    return [(strength, pairs) for (limit, strength), pairs in zip(bands, out) if pairs]
