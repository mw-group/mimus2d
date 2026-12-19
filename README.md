# Mimus2D

自研的 2D 角色动画技术：把分层立绘变成会眨眼、张嘴、转头的角色。
不依赖 Live2D / Inochi2D，不读取 .moc3，使用自己的模型格式 `.mimus`。

## 结构

| 目录 | 内容 |
|---|---|
| `include/mimus2d.h` | 对外的 C 接口（唯一的公开头文件） |
| `core/src/` | 核心：读模型、按参数算顶点。受约束的 C++（无异常、无 RTTI、无标准库、不分配内存） |
| `tools/mimusc.py` | 模型编译器：JSON 描述 → 二进制 `.mimus`（只在我们自己这边运行） |
| `tests/` | 自动测试（原生 + WASM） |
| `web/src/mimus2d.ts` | 网页框架层：加载核心和模型，WebGL 绘制 |
| `web/demo.html` | 演示页，**双击即可打开**（核心、模型、贴图都内嵌在里面） |
| `demo/` | 生成占位角色的脚本（程序画的测试图） |
| `web/morphe_v02.html` | Morphe v02 测试页（半身 + 全身），**双击即可打开** |
| `web/morphe.html` | Morphe v01 测试页 |
| `web/src/motion.ts` | 动画小工具：弹簧、平滑噪声、眨眼（暂时在框架层） |
| `demo/morphe/` | Morphe 的绑定脚本（`rig_v02.py`）和素材评估（`ASSET_REVIEW_V02.md`） |
| `docs/` | 架构、文件格式、功能列表、安全处理（`SECURITY.md`） |
| `tools/mimusrig.py` | 自动绑定函数库：铺网格、按深度转头、头发摆动（只在我们自己这边运行） |
| `tools/mimus_seal.py` | 把模型或贴图加密封装（只在我们自己这边运行） |
| `keys/` | 项目密钥，**不进 git** |

## 构建与测试

    ./build.sh          # 原生测试 + WASM 构建 + WASM 对比测试

需要 clang（带 wasm32 目标）、wasm-ld、g++、python3（带 Pillow 和 cryptography）、node。
演示页还需要先在 `web/` 里运行一次 `npm install`。

只想看效果不需要构建：直接打开 `web/demo.html`。

## 状态

见 `docs/FEATURES.md`（完整功能列表与推进顺序）。

## 关于 web/ 下的几个 HTML

`web/demo.html`、`web/morphe.html`、`web/morphe_v02.html` 是构建出来的成品，不进 git：
里面的模型和贴图每次构建都重新加密，字节完全不同，放进 git 会让仓库每次增大十几 MB。
它们由构建脚本生成后直接放在 `web/` 目录里。
