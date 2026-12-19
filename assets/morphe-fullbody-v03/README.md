# Morphe H09 · 正面全身 v03

[默认合成](morphe_full.png) · [图层清单](layers.json) · [左 v02 / 右 v03](previews/neutral-v02-v03.png) · [取下发夹](previews/hairpin-hidden.png) · [左转 17° / 正面 / 右转 17°](previews/turn-17.png)

## 读取与绑定

- 59 个图层，55 个默认显示。文件名、顺序、开关、轴点和角色原点沿用 v02。按 `layers.json` 的 `layers` 数组从后往前读取。L / R 表示画面左右。
- 透明 PNG 为 RGBA8、直通 Alpha。整图按左上角对齐，向右为 x 正方向，向下为 y 正方向。每个 `rect` 是该 PNG 非零 Alpha 的 [x, y, 宽, 高]。轴点 `pivot` 位于同一坐标系中，重新绑定请使用新版矩形。
- 所有图层和合成图都为 2048×2048。两侧内束保留了手臂外侧的小卷，发尾伸到袖子后面。
- `previews/` 只供审图。单层图裁到可见范围后加灰蓝底和留白，放大三倍便于检查。请勿将预览或默认合成图作为图层载入。

## 九层修订

| 独立预览 | 补绘内容 |
| --- | --- |
| [fringe_L.png](previews/check-fringe_L.png) | 根部向内延伸 35 px，按发流收尖 |
| [fringe_R.png](previews/check-fringe_R.png) | 根部向内延伸 41 px，复原发夹下的发纹及高光 |
| [hair_side_L.png](previews/check-hair_side_L.png) | 根部向内延伸 52 px，按发流收尖 |
| [hair_side_R.png](previews/check-hair_side_R.png) | 根部向内延伸 61 px，复原发夹下的发纹及高光 |
| [hair_back.png](previews/check-hair_back.png) | 由发旋至发梢连续补绘，保留耳后细卷 |
| [hair_long_L_inner.png](previews/check-hair_long_L_inner.png) | 内束连贯补画，复原遮挡处及卷梢 |
| [hair_long_L_outer.png](previews/check-hair_long_L_outer.png) | 外束延伸到后发下方，补齐弧形发梢 |
| [hair_long_R_inner.png](previews/check-hair_long_R_inner.png) | 内束连贯补画，复原遮挡处及卷梢 |
| [hair_long_R_outer.png](previews/check-hair_long_R_outer.png) | 外束延伸到后发下方，补齐弧形发梢 |

延伸量比较 v02 和 v03 发根朝内一侧的非透明边界，左束取右界，右束取左界。发梢逐渐收尖，各高度的重叠宽度不同。中刘海、呆毛、星夹、投影、五官和其他图层均直接复制。

## 复核记录与局限

- 50 张未改图层与 v02 文件逐字节相同。核对了全部图层的尺寸、通道、矩形、轴点、默认开关和层序。按默认可见层做普通 Alpha 合成，与 v03 基准图的 RGBA 逐像素一致。
- 九张单层预览分别检查了根部、两侧和发梢。清理了游离的小像素，每层非零 Alpha 只剩一个连通区域。隐藏独立星夹后检查了右侧发纹。重新绘制的耳后发流、肩边卷梢和发夹下高光与 v02 仍有细微差异。与 v02 默认图在 128 灰底上比较，2048² 画面 RGB 通道平均绝对差 0.385/255，Alpha ≥ 128 的轮廓交并比为 99.03%。
- 在临时目录调用现有 `rig_v02.py`、`mimusc.py` 和 Mimus2D 原生核心。2048² 图集打包成功。在原鬓发深度 0.10 和临时测试值 0.06 下各跑 15 组固定姿势，包含左右 17°、俯仰、同向和反向摆发。检查了变形顶点与按引擎网格在本地绘制的测试帧。未见原来耳上方的断面。转头三联图使用现有 0.10 设置。
- 头转到极限时近侧耳根会显出较宽的肤色过渡，发束反向摆到极限时偶有发束间隙。耳层和绑定参数均未改动。未测试连续物理播放、WebGL、Unity 或真机。临时模型和图集未随素材交付。

<details>
<summary>补绘提示词与制作方式</summary>

使用内置 ImageGen 编辑参考图。只取头发所需的绘制内容，以 v02 为坐标基准做曲线分层、发流对齐、边界清理和色调校正。下列为制作时的英文提示词，参考图包括原画、拆件和修订中的工作图。

**发夹下的发丝**

Edit this precise transparent sprite as a surgical restoration. Remove ONLY the entire golden star-shaped hair clip from the right side of the image, including any contact shadow. Fill the entire area that was beneath it with seamless sharp dark violet anime hair strands continuing from the adjacent bangs. Follow the curvature down from the crown to the temple, silk-like highlights and crisp thin flowing dark outlines, preserving the exact existing crisp brushwork and strand divisions. It must look as though she never wore a hair clip. All other pixels, especially framing, scale, position and full hair silhouette, face, ears, ahoge and clothing, remain identical to the input. Same square full canvas. Transparent background.

**后发底稿**

Correct this isolated game puppet BACK HAIR sprite. Redraw as a SINGLE unified flowing curtain from crown through the entire length to the tips. Very importantly REMOVE the two outward horns, flicks, looped wings, pigtails, buns and stray tufts on the sides of the head entirely. Keep the top half smooth round continuous oval dome that flows seamlessly down past the sides of the head into the longer part, with no extra volume at the temples. Gentle long wide subtly wavy S-shaped tendrils across the back taper individually to fine elegant points at the bottom. Full dense hair in the center, without splits into two halves. Long vertically oriented silhouette, fuller at the upper half than the lower half. Same anime painting style, dark deep indigo-purple hair with subtle cool lilac highlights and crisp dark linework as the reference, relatively dark, especially along outer edges, rich detail and fine strands. No character, no face, no neck or clothing, no accessories. Isolated on transparent. IMPORTANT the complete entire silhouette is visible inside the image, leave transparent margins at the top and bottom and both sides, no part cropped.

**长发**

Repair exactly TWO individual long locks of dark cool violet anime hair from this damaged sprite sheet. Keep the two separate hair locks on transparent, one thin lock on the left, one broader double lock on the right, both following precisely the sweeping S path of the originals. Preserve all the existing curve, color and highlights of the middle sections. Repair the two cut roots by making EACH lock begin with one elegant, thin, tapered curved point at its top right, the strands flowing downwards, smoothly following the same direction as the existing highlights, NO seams, NO braids and NO strands going sideways at the top. Complete both cropped lower ends by drawing into the blank space underneath, continue round the sweeping bends ending in fine delicate tapered curled tips pointing up slightly toward the right. Each separate clump of hair should look continuous, clean and flawless from root to tip. Use the same thin dark outline, rich violet anime hair brushstrokes, and subtle lilac highlights as the existing image. No other objects, no text. No background, leave a clear transparent margin around the two isolated shapes.

**耳后卷发与后发衔接**

Finish and repair THIS exact isolated layer of very dark cool violet anime hair, shown from behind. This is a high-precision inpainting repair: the right and left edges halfway down have small errors where two locks cross. Repaint these awkward short abrupt seams to make every strand flow continuously and naturally all the way from the crown to the bottom. In the middle of each side keep the slim loose LIGHT PURPLE SICKLE-SHAPED wisps in exactly the same positions (one on each side, crescent shape with a sliver of transparent space, from 33% to 54% down the image). Right under each of those crescent wisps, transition smoothly inwards to the rest of the long hair by rounding the angular cut edges and finish the two small locks with elegant wispy tapered tips pointing INWARDS at 59% down the image. No seams or triangular patches, no horizontal interruption anywhere. Preserve the silhouette and all other areas including crown and bottom perfectly. Preserve very dark violet colors, same highlights, same thin lineart, clean anime. Hair only, no background, no face or head, retain actual alpha transparency, entire shape within image.

**长发内束底稿**

Design a single complete cutout of the long dark purple wavy INNER tress of hair that goes from the top right of the image behind the ear over to the left behind the shoulder, and finishes at the bottom with a little upturned curl. Isolate only that tendril. Reconstruct the wavy dark strand hidden by her ear, shoulder and upper arm. Make a complete anime game puppet hair sprite, sweeping from top RIGHT to lower LEFT with two gentle waves following the reference, keeping dark indigo plum shading, cool pale silver lilac silk highlights along the left edge of the tress, no flyaway hair, a single narrow tapered point at the very top. Keep the small dark split lower curled tips at the bottom like the original. Remove the body, face, headphones, clothes, bangs, ear, the small flared out horizontal locks and other hair. No character, no text. One long single wavy flowing lock of hair in isolation, in same clean anime style on transparent. Entire lock within image, transparent margin on all sides. Portrait ratio.

**内束弯曲处**

Repair just this one isolated dark violet tress for a 2D game character. Preserve the current framing, overall silhouette, scale, lengths and position. A single narrow lock of long wavy indigo hair that runs from top right toward bottom left in a long flowing loose S-shape. Where there is currently a distorted angular zigzag at about 65 percent down from the top, RESTORE a perfectly smooth flow of silky hair from the root to the tips. Keep the one fine separate strand that splits off into the left little loop at 70 percent of the height running alongside. At the very very bottom finish the main tress with a single fine delicate tapered point curling toward the LEFT. Rich DARK cool muted violet color just like the original and a subtle single cool streak of lilac highlights. Same graceful anime ink style. No seams, no braiding, no abrupt zigzag edges. One sprite only. Portrait aspect 1:2 on TRANSPARENT, no outline glow or shadow, margin around the entire tress.

</details>

