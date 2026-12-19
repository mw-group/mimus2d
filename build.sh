#!/usr/bin/env bash
# 原生测试（带越界检查）+ WASM 构建 + 原生/WASM 对比。
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

CORE="core/src/model.cpp core/src/eval.cpp"
STRICT="-std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti"

echo "== 编译测试模型"
python3 tests/make_models.py build/basic.json
python3 tools/mimusc.py build/basic.json build/basic.mimus

echo "== 原生测试（AddressSanitizer + UBSan）"
# 带越界检查的构建默认用 g++（有些 clang 安装不带 sanitizer 运行库），可用 SAN_CXX 覆盖
${SAN_CXX:-g++} $STRICT -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    $CORE tests/test_core.cpp -o build/test_core
./build/test_core build/basic.mimus

echo "== WASM 构建"
clang++ $STRICT --target=wasm32 -O2 -nostdlib -ffreestanding -fvisibility=hidden \
    -Wl,--no-entry -Wl,--export-dynamic -Wl,--export=__heap_base -Wl,--strip-all \
    $CORE core/src/wasm_rt.cpp -o build/mimus2d_core.wasm
echo "   mimus2d_core.wasm: $(wc -c < build/mimus2d_core.wasm) 字节"

echo "== 原生与 WASM 对比"
clang++ $STRICT -O2 $CORE tests/dump.cpp -o build/dump
./build/dump build/basic.mimus > build/dump_native.txt
node tests/wasm_dump.mjs build/mimus2d_core.wasm build/basic.mimus > build/dump_wasm.txt
python3 tests/compare.py build/dump_native.txt build/dump_wasm.txt



if [ -d web/node_modules ]; then
  echo "== 演示页"
  python3 web/build_demo.py
else
  echo "== 跳过演示页（先在 web/ 里运行 npm install）"
fi
MORPHE_DIR="${MORPHE_DIR:-../codex/assets/mimus2d/morphe-fullbody-v01}"
if [ -d web/node_modules ] && [ -f "$MORPHE_DIR/model.json" ]; then
  echo "== Morphe 测试页"
  python3 web/build_morphe.py "$MORPHE_DIR"
fi
echo "== 全部通过"
