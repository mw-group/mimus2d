# Morphe · H09 蓝色飞行服全身分层 v01

这是一份正面全身试验模型，供 Mimus2D 试动作。图层左右按画面划分。原五视图、游戏资源、Unity 与 Mimus2D 工程均保持原样。

## 查看

双击 [preview.html](preview.html)，无需服务和联网。初始播放轻微呼吸、眨眼与视线移动。点「说话」切换面部近景，点「活动手脚」看关节，点「网格」检查网格。拖滑杆暂停，点「归位」回到睁眼闭嘴正面站姿。图层下拉框会单独放大所选 PNG 的静态内容，包括默认隐藏的闭眼和嘴。无 WebGL 时仅提供简化的仿射显示，正式校对应启用 WebGL。

## 给 Mimus2D

- 直接加载 [morphe.mimus](morphe.mimus) 与唯一的纹理 [atlas.png](atlas.png)，纹理索引为 0。无需把 48 张大 PNG 同时加载进运行时。图集坐标从左上开始，RGBA8 直通 Alpha，上传时使用项目渲染器的预乘选项。
- [model.json](model.json) 是 mimusc 的模型源。项目根目录可用下面的命令在本地重新编译，替换输出路径即可。
- [layers.json](layers.json) 的 files、layers 从后到前排列。default 是基准状态的 44 个文件名，另外 4 张为左右闭眼、半张嘴、张嘴。每一层都是同原点、未裁切的 2048 × 2048 PNG。rect 是全画布内非透明像素的包围矩形，atlas 是对应的纹理矩形。二者都按 [左, 上, 宽, 高] 记录。pivot 是该部件在画布中的参考轴点，实际运动链以 model.json 的 parent、deformers 与 keyforms 为准。
- [morphe_full.png](morphe_full.png) 是从这组 PNG 默认可见层用普通 source-over 逐层合成的基准图，不能再放进运行图层下方。每步按直通 RGBA8 四舍五入。眼珠是完整的圆，模型绘制时由同侧眼白作遮罩。眉毛在刘海之下。
- [motion-example.mjs](motion-example.mjs) 提供与预览相同的示例参数曲线。用秒数调用 values(t, 'idle')、values(t, 'talk') 或 values(t, 'move')。逐个按参数名 setParam，再执行 update 和 draw。动画计时和发丝跟随由宿主驱动。模型本身保存绑定与关键形状。

```sh
python3 mimus2d/tools/mimusc.py codex/assets/mimus2d/morphe-fullbody-v01/model.json /tmp/morphe-h09.mimus
```

## 操作范围

| 部位 | 参数 | 用法 |
| --- | --- | --- |
| 身体 | BodyX / BodyZ / Breath | 重心、腰部角度、呼吸 |
| 头脸 | HeadX / HeadY / HeadZ | 小幅左右转脸、上下、歪头。鼻尖、眼眉、发束各用不同位移 |
| 双眼 | EyeOpenL/R / EyeBallX/Y / BrowL/R | 眼睛 1 睁开、0 闭合。左右可单独眨眼 |
| 嘴 | MouthOpen | 0 闭嘴，0.46 微张，1 张开 |
| 头发和耳机 | HairSwing / Fringe / Curl / Phones | 长发、刘海、呆毛与耳机独立跟随 |
| 双臂 | Arm / Elbow / Wrist | 参数名末尾加 L 或 R，分别转动肩、肘、腕。右腕带智能手环 |
| 双腿 | Thigh / Knee / Ankle / Foot / Lift | 各加 L 或 R，髋、膝、踝、脚尖与轻抬脚。袜筒和猫头拖鞋分层 |

完整范围和中立值见 layers.json 的 parameters。模型有 20 个轴心和 1 个面部格子变形器。

## 素材来源与限制

原 H09 五视图的正面像分辨率较低。用内置 image_gen 参照正面站姿与修订后的面部得到一张统一高清透明母图，详见 [generation-prompts.json](generation-prompts.json)。所有零件基于这同一张图分离。发量、布褶、脸型等细节和五视图原像素存在差别。基准图按拆层成品重新合成。

补齐了后发、耳后、额头、颊侧、颈部、肩领、腕根、髋膝与袜筒的遮挡区域，部分使用邻近颜色和渐变延展。另补眼白、闭眼睫毛、两种说话口形与刘海投影。分离细节见 layers.json 中的 reconstructed。创可贴留在脸上，星形发夹跟随刘海，袖袋和裤袋跟随对应衣片。手指、脚趾没有单独拆分。

适合正面待机、对话和小幅肢体动作。没有制作背身、侧身切换、大幅屈肘、完整走跑循环或音素同步。多项参数同时推到极限时，肩、肘、手腕、发束或膝盖可能出现局部接缝与穿插。尚未在游戏或 Unity 中接入。

## 实测

- [validation.json](validation.json) 记录每层的透明像素检查和校验值。48 层均为 2048 × 2048 RGBA8，四边透明，图集内容已逐层核对。默认层合成与交付基准图逐像素一致。
- 项目编译器输出的模型通过 mimus_validate。用项目 WASM 核心跑了 581 组姿态，含 512 组随机取值、逐项端点、全最小和全最大。33 个参数均分别产生变化，48 个网格均有变化。数值检查覆盖有限坐标、画布范围和三角形方向，不能保证复杂姿态下绝无视觉穿插。
- 使用项目 Mimus2D WebGL 渲染器在本机 Chrome 打开离线页。检查全身、单层、面部说话、闭眼、抬臂、抬脚、网格和滑杆。另测 390 × 844 浏览器视口，无横向溢出。未做真机、其他浏览器和 Unity 测试。
