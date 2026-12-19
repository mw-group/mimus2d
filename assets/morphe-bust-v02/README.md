# Morphe H09 · 飞行对话半身 v02

本目录供 Mimus2D 美术拆件和后续绑定使用。只含 40 张分层 PNG、1 张[基准合成图](morphe_bust_full.png)、[图层清单](layers.json)和本说明。未制作绑定、模型、图集或演示程序。

以 v01 蓝色飞行服正面角色为参照制作一张高清半身母图，保留单根弯曲呆毛、蓝眼、画面右侧的星形发夹和创可贴、蓝边耳机与立领。母图原始尺寸为 1254 × 1254，统一排版到 2048 × 2048。脸底不计耳朵为 840 × 1012 像素。最高可见像素在 y=163，留白约 8%。下沿切到前胸，胸章仅露出上部。

## 如何读取

- 全部 PNG 为 2048 × 2048、RGBA8、直通 Alpha。按整张图左上角对齐，x 向右，y 向下。L / R 表示画面左 / 右。
- layers.json 的 files、layers 都按从后到前排列。default 数组直接给出中立态的 36 个文件名。morphe_bust_full.png 用于比对，不参与叠加。
- rect 是非透明像素在共同画布中的 [左, 上, 宽, 高]，pivot 给出可调参考点。canvas.origin 是角色参考点，不要据此偏移任何原图。
- 风格基准为睁眼、闭嘴、头直视前方。两张 eye_closed、mouth_half、mouth_open 共 4 层默认隐藏。闭眼时隐藏同侧眼白、眼珠、高光、上下眼线，仅显示闭眼线。每次只选一个嘴形。
- clipTo 表示运动时虹膜和高光建议使用同侧眼白遮罩。中立态按 PNG 普通叠加即可复核。眼珠与高光现在可以分别控制位移。
- 刘海和鬓发覆盖眉毛。发夹只存在于 hairpin_star.png，运动时可随右刘海根部移动。耳朵在脸底后面，耳机带在颈部后面，四束长发的根部收进整片后发下方。


## 补绘记录

两套共用同一角色设计。半身可见部件从同一张正面母图拆出。补绘时另用基于母图得到的连续后发纹理作遮挡修补素材，按各层原位置嵌合。没有逐层生成不同的角色。合成基准按完成补绘后的中立态重新叠出。

- hair_back 画全头后、颈后和肩内的发束走向与反光。hair_long_L/R 的内外各一束单独切开，每束向上补足根部。星夹下用邻近头发纹理续画，fringe_L/C/R 在根部互相覆盖。shadow_hair_on_face 保留为独立投影。
- face 补脸颊侧缘、额头与五官底色。ear_L/R 补齐耳根。腮红和创可贴留在脸层。眼白、完整圆虹膜和反光点分别出图。保留闭眼、微张、张开这三类基础动作所需的补画。
- 耳罩各自单独切出，重建颈后的 headphone_band。补领口深处、耳机下方肩线与衣料、下巴内和领口内的脖子。
- 详细补绘说明见各层 reconstructed 字段。

## 实测与边界

- 逐张解码并核对通道、透明区、非空矩形及图层顺序。在深底和灰蓝底看过合成与部件，检查了隐藏星夹后的头发。用中立态 PNG 从后向前做直通 Alpha 的 source-over，每层四舍五入到 8 位，和交付合成图相比差异像素为 0。其他合成器的舍入可能相差 1 个色阶。
- 以 Alpha 大于 210 的像素测量。左、右刘海与中束的最大连续横向搭接分别为 167、181 像素，耳朵与脸底分别为 113、114 像素。四个长发根部与后发垂直连续重叠均超过 60 像素。

- 限制：高清重绘与 v01 在发丝、眼睛反光和细微衣褶上有差异。发夹、肩后和耳根下的纹理是推补，移动过远可见局部纹理交界。胸口与下部发尾有意在画布底边截断，向上移动整个角色时应由对话框遮住底边。本轮未做表情差分、元音、手指拆分、绑定后联动或真机验证。未修改 v01、游戏、Unity、数据编辑器或 Mimus2D 工程。

## 美术生成记录

使用内置 image_gen 制作统一半身母图与后发遮挡补绘素材。分层、对齐和验证在本地进行。保留原提示词以便复查。

<details><summary>半身母图提示词</summary>

Identity preserve. 2048 x 2048 SQUARE, transparent background. High resolution production close-up remaster of THIS EXACT SINGLE GAME CHARACTER CUTOUT, from the very top of her one curled forelock down to her upper chest. Reproduce the attached frontal portrait as faithfully as possible while making this a CRYSTAL CLEAR sharp native large anime dialogue painted sprite. Keep Morphe's face, head straight upright and level, both large clear round sapphire/cyan-blue eyes open and looking directly ahead, closed mouth with the exact tiny soft smile, warm cheeks, softly dimensional small nose with a light center. Preserve the original eyelids, pale cheek hatch and beige adhesive bandage on screen RIGHT cheek only. Eyebrows behind the bangs. Keep the exact parting and arrangement of the three sweeping bangs and side locks, long flowing silky blue-violet black hair with lavender sheen down behind both shoulders. One single large curved ahoge with clear unbroken outline, and the exact same single gold five-point star hairpin screen right. Keep the same neck length, two padded black headphones with metallic cyan-blue trim resting on her neck, royal cobalt blue fully zipped flight suit with the same high collar, zipper, silver shoulder stripes, and cat and coffee cloth patches. The face must be VERY LARGE, center composition, total cheek width about half of the image, keep the top curl fully inside the canvas with a small margin. Tight chest crop, can cut the chest patches at bottom. Match the reference's high-quality cel-shaded dimensional glossy highlights with clean fine, confident dark ink tapered hair contour lines, crisp eyelashes, finely detailed soft painted cel shading, sharp edges, natural hair volume. No redesigns. ONE character composite. No text, lettering, extra decoration, shine effects outside, no border, no background, no stand, no watermark, no scenery, no white halo, transparent alpha.

</details>

<details><summary>后发遮挡补绘提示词</summary>

Occlusion repair for the SAME anime cutout. Create ONE inpainting donor of the hidden hair volume from the attached image. Imagine erasing the person in front of the long back hair, revealing the hair behind. Show only the complete flowing rear hair mass, like a view of silky hair from the back, isolated on alpha. Keep the original silky navy-indigo / cool dark violet locks and lilac directional specular streaks, soft painted anime cel shading, bold dark tapered contours, graceful S waves. Fill all the occluded center, including the hidden face, behind the shoulders and ears, with long overlapping LOCKS OF REAL DETAILED HAIR with flowing light reflections from crown to pointed curling lower tips. The hair is continuous, completely solid through its center with no gaps or cutout, fairly dark inside with individual interwoven ribbon shaped strands and flowing narrow highlights. Shape is one rounded crown curving out into a broad, loose waterfall of long hair, with separate wavy tresses curling outward at edges and flowing back toward the middle. NO fringe curling across center, NO cowlick, NO hair accessories or clip, no ears, no face, NO head silhouette showing through, no clothes, no shoulders, no headphones, no skin. Do not add graphics, text or guides. One very detailed isolated long full back hair mass on transparent background. Entire hair visible with air above and below. This is for occlusion texture sampling, not a new character.

</details>
