# Morphe H09 · 正面全身 v04

[默认合成](morphe_full.png) · [默认姿势对照](previews/neutral-v03-v04.png) · [三种姿势](previews/pose-limits.png) · [腮红关闭和开启](previews/blush-off-on.png) · [图层清单](layers.json)

## 图层与坐标

60 层，55 层默认可见。全部图层 2048×2048，RGBA8 直通 Alpha。左上角对齐，向右为 x 正方向，向下为 y 正方向。L、R 按画面左右。按 layers 数组由后向前合成，rect 是非零 Alpha 外接矩形 [x, y, 宽, 高]。沿用原画布、轴点和已有各层的 order。previews 仅供审图。

| 图层与单层预览 | 与 v03 比较 | rect | pivot |
| --- | --- | --- | --- |
| [upper_arm_L.png](previews/check-upper_arm_L.png) | 肩向上 30 px，向身体 30 px，肘端向下 40 px | [825,545,136,324] | [885,610] |
| [upper_arm_R.png](previews/check-upper_arm_R.png) | 肩向上 30 px，向身体 30 px，肘端向下 40 px | [1086,545,140,338] | [1162,610] |
| [sleeve_L.png](previews/check-sleeve_L.png) | 卷袖上沿向上 30 px | [806,747,117,184] | [861,822] |
| [sleeve_R.png](previews/check-sleeve_R.png) | 卷袖上沿向上 30 px | [1125,747,118,184] | [1187,822] |
| [blush.png](previews/check-blush.png) | 新增独立双颊红晕 | [946,423,154,35] | [1024,408] |

- 延伸量以非零 Alpha 的上、下和朝躯干一侧边界计算。肩部和肘部按弧线收进相邻图层。卷袖沿用 v03 的前后次序，新增上沿逐渐淡入。保留可见的原始褶线，去掉藏在接头处的黑描边和尖角。连同袖袋外侧误切入的碎边一起清理，所以外侧包围盒略有收窄。
- body 从腋下到腰部逐行检查，y=590–850 的左右外轮廓之间没有 Alpha 低于 128 的内部像素，原件直接沿用。两手、前臂、手环、头发、脸底均未改。
- blush 放在 face 之后、eye_white_L 之前，order 32.5，defaultVisible 为 false。保留 face 原有红晕和创可贴。建议用 face 的深度和曲面，默认透明度 0，单独控制腮红强度。现有 rig_v03.py 缺少 blush 的归属，直接绑定全身时会查不到该层。测试在临时副本将它挂到 Head，采用脸底深度并把初始透明度设为零。请 Claude 在接入时处理。

## 关节测试与待接入事项

- [按轴点直接旋转](previews/rigid-v03-v04.png) 与 [原生核心网格对照](previews/engine-v03-v04.png) 都是左 v03、右 v04。为了看清缝隙，局部图隐藏了头发等遮挡层。先绕袖口轴旋转前臂、卷袖及手，再绕上臂轴外展整条手臂。取肩 14°、肘 20°，两侧镜像，分别试了 [手腕 +16° 和 −16°](previews/wrist-limits.png)。
- 直接旋转检查 8 组。用临时绑定副本及原生核心另测 9 组固定姿势，包含默认、肩肘各自极限、同时抬臂、正负手腕、中间值、反向与呼吸。按网格顶点在临时目录绘制帧。目视未见原有的黑刺、肘内侧露底或腋下细缝。左右肘心半径 38 px 圆内及肩腋 y=600–652 两外缘之间的扫描未发现 Alpha 低于 128 的内部缺口。自然张臂后腋下有正常开放空间。
- **现有粘合设置仍有一处变形。** 在 0.50 W 的粘合半径下，右侧灰色针织袖口在最大弯肘时出现折角。[关闭与开启粘合的对照](previews/glue-off-on.png) 使用相同贴图。保留过渡并把半径暂调到 0.30 W，粘合点对由 33 降到 15，折角消失，肘部仍连续。W 是脸宽 185 px。[左 0.50 W、右 0.30 W](previews/glue-radius.png)。三种姿势预览采用 0.30 W。建议 Claude 复核此候选值。正式绑定和引擎均未修改。

## 复核

55 个沿用图层逐文件与 v03 相同。已检查 5 张单层预览、尺寸、透明边缘、rect、pivot、层序和默认开关。四张袖子各为一个连通区，腮红为两块。默认可见图层合成与本套合成图 RGBA 逐像素一致。对比 v03 在 128 灰底上的整幅 RGB 平均绝对差为 0.0694/255，Alpha ≥ 128 轮廓交并比为 99.93%。两版袖褶、袖袋边缘及肩腋轮廓有局部差异。已用 mimusc 打包 2048² 图集并加载 60 张网格。未做正式接入、动态腮红驱动、连续播放、WebGL、Unity 或真机测试。

<details>
<summary>补绘方法和提示词</summary>

使用内置 ImageGen。以上一版的袖片裁图作参考，从同一张布料补绘图中取出四处纹理，按原轴点和褶线做曲线蒙版及接缝过渡。双颊从同一张透明腮红图对位、调整色调与透明度。

#### 飞行服

Precise-object edit, one transparent texture atlas. Repair this wide sprite strip for an anime flight-jacket puppet, same four SEPARATED garment parts, with transparent gaps between. Preserve identical scale, orientation and order from left to right: left blue upper sleeve with zipper seen on edge, left rolled-up blue cuff with gray ribbing, right blue upper sleeve with small silver utility pocket, right rolled-up blue cuff with gray ribbing. Extend the missing hidden cloth at the JOINT ends. On the two longer upper sleeves, round the shoulder caps naturally into the body, remove the circle/triangle construction marks, remove the duplicate rolled cuff folds at bottom and paint a soft, slightly rounded dark blue smooth tucked elbow end in their place. On the two shorter cuff parts, extend the TOP of the blue fabric upwards by about half the part's width in soft vertical fold shapes curving down into the roll. The hidden cloth ends must all be smooth fabric with gentle shading, no black outline, no spikes, no flat cut, no seam across. Keep the blue gradients, rich cobalt highlights and deep indigo crease shadows of the reference. No body, no head, no hands, no arms or skin. No hair fragments, no writing, no diagrams. All parts fully visible with generous room around each on alpha transparency.

#### 双颊

Transparent background. An isolated anime character facial expression OVERLAY sprite, only two soft semi-transparent coral pink watercolor airbrush blush patches, a mirrored pair of separated horizontal ellipse-shaped diffused warm rose glows. The color and opacity gently fall off radially to completely transparent all around the edges. Hair-free, faceless, no skin base, absolutely NO eyes, face, nose, or mouth. Inside each blush, three very thin short peach-red parallel diagonal tick strokes at low contrast. Very minimal. Pure smooth alpha falloff, no particles, no texture noise, no outline, no hard contour, no text. A wide horizontal transparent PNG, both small blush marks floating at 25% and 75% width, level on one row, blank space between.

</details>
