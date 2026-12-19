"""mimusrig —— 自动绑定用的函数库：从分层 PNG 生成网格和关键形状。只在我们自己这边运行。

对应 docs/FEATURES.md 的 G3–G8。用法见 demo/morphe/rig_v01.py。

坐标约定：输入都是画布像素（左上角为原点，y 向下）。每个函数返回的偏移量可以直接
写进模型 JSON 的 "adds"（叠加式关键形状）。
"""
import math

from PIL import Image


# —— G3：按图层的不透明区域铺网格 ——

def make_mesh(image_path, rect, atlas, canvas_size, cell=None, target_cells=10, min_cell=8):
    """给一张图层铺三角网格。

    rect：图层在画布上的包围矩形 [左, 上, 宽, 高]；atlas：它在图集里的 [左, 上, 宽, 高]。
    只保留盖到不透明像素的格子，所以网格大致贴着图的轮廓。
    返回 (点列表 [(x, y), ...]（画布坐标）, uv 平铺列表, 索引列表)。
    """
    x0, y0, w, h = rect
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
            uvs.extend([(atlas[0] + xs[i]) / canvas_size, (atlas[1] + ys[j]) / canvas_size])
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

    def turn_adds(self, pts, depth, curved, yaw_param="HeadX", pitch_param="HeadY"):
        """生成转头、点头两组叠加（各 3 个关键形状）。"""
        return [
            {"axes": [{"param": yaw_param, "keys": [-1, 0, 1]}],
             "keyforms": [{"points": self.turn_delta(pts, depth, curved, yaw_amount=v)} for v in (-1, 0, 1)]},
            {"axes": [{"param": pitch_param, "keys": [-1, 0, 1]}],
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


# —— 小工具 ——

def flat(pts, origin=(0.0, 0.0)):
    """点列表 → 平铺的数，并换算成以 origin 为原点的坐标（给挂在轴心下的网格用）。"""
    return [c for (x, y) in pts for c in (x - origin[0], y - origin[1])]


def squash_y(pts, line_y, factor, dy=0.0):
    """把点在竖直方向上向 line_y 压扁，再整体下移 dy。闭眼、嘴的开合用。"""
    return [(x, line_y + (y - line_y) * factor + dy) for (x, y) in pts]
