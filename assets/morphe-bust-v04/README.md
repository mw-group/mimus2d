# Morphe H09 · 对话半身 v04

[默认合成](morphe_bust_full.png) · [下移取景](previews/body-extension.png) · [腮红关闭和开启](previews/blush-off-on.png) · [图层清单](layers.json)

## 交付与坐标

41 层，36 层默认可见。PNG 为 RGBA8 直通 Alpha，左上角对齐，向右为 x 正方向，向下为 y 正方向。L、R 按画面左右。按 layers 数组由后向前合成，rect 是非零 Alpha 外接矩形 [x, y, 宽, 高]。沿用 v03 的画布、原点、轴点、已有 order 及默认可见清单。previews 仅供审图。

| 图层与单层预览 | 延伸或新增 | rect | pivot |
| --- | --- | --- | --- |
| [body.png](previews/check-body.png) | 向下延长 320 px，补画两侧衣袖、布贴、袖袋、反光条和拉链 | [275,1585,1497,783] | [1029,1958] |
| [blush.png](previews/check-blush.png) | 新增独立双颊红晕 | [712,1259,628,151] | [1024,1206] |

- body 与原来五层长发及后发共六层列入 overscan.layers。源图 2048×2368，offset 为 [0,0]。其余源图 2048×2048。打图集和建网格时请读取完整 rect，合成后按 [0,0,2048,2048] 取景。下移最多 320 px，衣服画到新图底边。
- blush 放在 face 之后、eye_white_L 之前，order 13.5，defaultVisible 为 false。保留 face 上的淡红和创可贴。建议按 face 的深度和曲面绑定，默认透明度 0，脸红参数单独控制双颊。
- 现有 rig_v03.py 没有为 blush 指定头部归属和初始透明度。测试只在临时副本补上这两项。请 Claude 在接入时处理，别把新层当作躯干。

## 核验

- 39 个未改图层逐文件与 v03 相同。body 的前 2048 行逐像素相同。按默认可见层合成后取原画框，RGBA 与本套合成图、v03 合成图均逐像素一致。
- 已核对尺寸、Alpha、rect、pivot、层序和默认开关。单独看过衣服接缝、图案和双颊。body 连通，blush 有两个连通区域。原有领内和耳机遮盖区保留 v03 的补绘形状。
- 使用临时绑定副本、mimusc 和原生核心完成 4096² 图集、41 张网格与 9 组固定参数的加载及顶点检查。腮红对照用静态叠图演示。未接入正式绑定、WebGL 或 Unity，未做连续播放和真机测试。

<details>
<summary>补绘方法和提示词</summary>

使用内置 ImageGen。半身衣服沿用旧图前 2048 行，按原来的拉链、两枚布贴和肩部接缝对齐新增布料。双颊从同一张透明腮红图对位、调整色调与透明度。

#### 飞行服

Precise outpaint for a transparent 2D game jacket layer. Use FIRST image as the exact edit target, keep the exact same placement and scale. The SECOND image shows the same clothing on the character for the exact patch design ONLY. Fill the blank band below the cut across the chest at 69% height of image 1, down to the bottom edge. Finish the cat-face and coffee-mug sewn patches naturally where they are cut off. Continue the blue shoulders into both upper sleeves, narrow silver piping in a V across chest BELOW patches, and the straight centered silver chunky zipper. Match those patches, perspective, scale, fine dark contours, and luminous cobalt silk anime fabric. Straight front, same width, no tilt. Keep the original part exactly including the weird neck cutout. Transparent surroundings. This is JUST the isolated blue jacket torso clothing layer. No head, hair, neck, hands, headphones, skin, labels, letters or background. Do not shrink the jacket to fit a waistband, it should continue off the bottom of the frame. Wide horizontal image.

#### 双颊

Transparent background. An isolated anime character facial expression OVERLAY sprite, only two soft semi-transparent coral pink watercolor airbrush blush patches, a mirrored pair of separated horizontal ellipse-shaped diffused warm rose glows. The color and opacity gently fall off radially to completely transparent all around the edges. Hair-free, faceless, no skin base, absolutely NO eyes, face, nose, or mouth. Inside each blush, three very thin short peach-red parallel diagonal tick strokes at low contrast. Very minimal. Pure smooth alpha falloff, no particles, no texture noise, no outline, no hard contour, no text. A wide horizontal transparent PNG, both small blush marks floating at 25% and 75% width, level on one row, blank space between.

</details>
