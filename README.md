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
| `web/` | 网页端的薄接口和演示（后续） |
| `docs/` | 架构与文件格式说明 |

## 构建与测试

    ./build.sh          # 原生测试 + WASM 构建 + WASM 对比测试

需要 clang（带 wasm32 目标）、wasm-ld、python3、node。

## 状态

见 `docs/FEATURES.md`（完整功能列表与推进顺序）。
