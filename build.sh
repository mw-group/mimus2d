#!/usr/bin/env bash
# 原生测试（带越界检查）+ WASM 构建 + 原生/WASM 对比。
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

CORE="core/src/model.cpp core/src/eval.cpp core/src/behave.cpp core/src/motion.cpp core/src/pack.cpp core/src/seal.cpp core/src/crypto.cpp"
STRICT="-std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti"
KEY="${MIMUS_KEY:-keys/dev.key}"

echo "== 密钥"
# 开发用的密钥只在本机生成，不进 git。正式项目用 MIMUS_KEY 指定自己的密钥文件。
[ -f "$KEY" ] || python3 tools/gen_key_inc.py --new "$KEY"
python3 tools/gen_key_inc.py "$KEY" build/mimus_key.inc
KEYED="-DMIMUS_HAVE_KEY -Ibuild"

echo "== 编译测试模型"
python3 tests/make_models.py build/basic.json build/behave.json build/motion.json build/extra.json build/v15.json build/v16.json
python3 tools/mimusc.py build/v16.json build/v16.mimus
python3 tools/mimusc.py build/v15.json build/v15.mimus
python3 tools/mimusc.py build/extra.json build/extra.mimus
python3 tools/mimusc.py build/motion.json build/motion.mimus
python3 tools/mimusc.py build/basic.json build/basic.mimus
python3 tools/mimusc.py build/behave.json build/behave.mimus
python3 demo/make_placeholder.py build/placeholder.json build/placeholder.png
python3 tools/mimus_seal.py "$KEY" model build/basic.mimus build/basic.sealed
python3 tools/mimus_seal.py "$KEY" texture build/placeholder.png build/placeholder.png.sealed
echo "模型包测试用的附带文件" > build/notes.txt
python3 tools/mimus_pack.py build/v15.mimp build/v15.mimus build/placeholder.png notes.txt=build/notes.txt
python3 tools/mimus_seal.py "$KEY" pack build/v15.mimp build/v15.mimp.sealed

echo "== 原生测试（AddressSanitizer + UBSan）"
# 带越界检查的构建默认用 g++（有些 clang 安装不带 sanitizer 运行库），可用 SAN_CXX 覆盖
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_core.cpp -o build/test_core
./build/test_core build/basic.mimus build/basic.sealed build/placeholder.png build/placeholder.png.sealed
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_behave.cpp -o build/test_behave
./build/test_behave build/behave.mimus
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_motion.cpp -o build/test_motion
./build/test_motion build/motion.mimus
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_extra.cpp -o build/test_extra
./build/test_extra build/extra.mimus
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_v15.cpp -o build/test_v15
./build/test_v15 build/v15.mimus
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_v16.cpp -o build/test_v16
./build/test_v16 build/v16.mimus
${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_pack.cpp -o build/test_pack
./build/test_pack build/v15.mimp build/v15.mimp.sealed build/v15.mimus build/placeholder.png build/notes.txt
${SAN_CXX:-g++} $STRICT $SAN $KEYED -DMIMUS_SEALED_ONLY $CORE tests/test_pack.cpp -o build/test_pack_sealed
./build/test_pack_sealed build/v15.mimp build/v15.mimp.sealed build/v15.mimus build/placeholder.png build/notes.txt
${SAN_CXX:-g++} $STRICT $SAN $KEYED -DMIMUS_SEALED_ONLY $CORE tests/test_core.cpp -o build/test_core_sealed
./build/test_core_sealed build/basic.mimus build/basic.sealed build/placeholder.png build/placeholder.png.sealed

echo "== WASM 构建"
WASM="--target=wasm32 -O2 -nostdlib -ffreestanding -fvisibility=hidden -Wl,--no-entry -Wl,--export-dynamic -Wl,--export=__heap_base -Wl,--strip-all"
# 开发版：明文和封装的模型都接受，导出名可读
clang++ $STRICT $WASM $KEYED $CORE core/src/wasm_rt.cpp -o build/mimus2d_core.wasm
# 发布版：只接受封装的模型，导出名换成无含义的短名字
clang++ $STRICT $WASM $KEYED -DMIMUS_SEALED_ONLY $CORE core/src/wasm_rt.cpp -o build/mimus2d_core_release_named.wasm
python3 tools/wasm_rename_exports.py build/mimus2d_core_release_named.wasm build/mimus2d_core_release.wasm build/export_map.json
# SIMD 版：同样的源码，让编译器一次算 4 个数。老浏览器（2023 年以前的 Safari 等）不认识，所以单独一个文件，默认不用
clang++ $STRICT $WASM -msimd128 $KEYED $CORE core/src/wasm_rt.cpp -o build/mimus2d_core_simd.wasm
echo "   开发版 $(wc -c < build/mimus2d_core.wasm) 字节，发布版 $(wc -c < build/mimus2d_core_release.wasm) 字节，SIMD 版 $(wc -c < build/mimus2d_core_simd.wasm) 字节"

echo "== 原生与 WASM 对比"
clang++ $STRICT -O2 $KEYED $CORE tests/dump.cpp -o build/dump
./build/dump build/basic.mimus > build/dump_native.txt
node tests/wasm_dump.mjs build/mimus2d_core.wasm build/basic.mimus > build/dump_wasm.txt
python3 tests/compare.py build/dump_native.txt build/dump_wasm.txt
./build/dump build/motion.mimus > build/dump_native_motion.txt
node tests/wasm_dump.mjs build/mimus2d_core.wasm build/motion.mimus > build/dump_wasm_motion.txt
python3 tests/compare.py build/dump_native_motion.txt build/dump_wasm_motion.txt
./build/dump build/extra.mimus > build/dump_native_extra.txt
node tests/wasm_dump.mjs build/mimus2d_core.wasm build/extra.mimus > build/dump_wasm_extra.txt
python3 tests/compare.py build/dump_native_extra.txt build/dump_wasm_extra.txt
./build/dump build/v15.mimus > build/dump_native_v15.txt
node tests/wasm_dump.mjs build/mimus2d_core.wasm build/v15.mimus > build/dump_wasm_v15.txt
python3 tests/compare.py build/dump_native_v15.txt build/dump_wasm_v15.txt
for t in basic motion extra v15; do
  node tests/wasm_dump.mjs build/mimus2d_core_simd.wasm build/$t.mimus > build/dump_simd_$t.txt
done
python3 tests/compare.py build/dump_native.txt build/dump_simd_basic.txt
python3 tests/compare.py build/dump_native_motion.txt build/dump_simd_motion.txt
python3 tests/compare.py build/dump_native_extra.txt build/dump_simd_extra.txt
python3 tests/compare.py build/dump_native_v15.txt build/dump_simd_v15.txt



if [ -d web/node_modules ]; then
  echo "== 演示页"
  python3 web/build_demo.py
else
  echo "== 跳过演示页（先在 web/ 里运行 npm install）"
fi
MORPHE_ASSETS="${MORPHE_ASSETS:-assets}"
if [ -d web/node_modules ] && [ -f "$MORPHE_ASSETS/morphe-fullbody-v01/model.json" ]; then
  echo "== Morphe v01 测试页"
  python3 web/build_morphe.py "$MORPHE_ASSETS/morphe-fullbody-v01"
fi
if [ -d web/node_modules ] && [ -f "$MORPHE_ASSETS/morphe-bust-v02/layers.json" ]; then
  echo "== Morphe v02 测试页"
  python3 web/build_morphe_v02.py "$MORPHE_ASSETS"
fi
if [ -d web/node_modules ] && [ -f "$MORPHE_ASSETS/morphe-bust-v03/layers.json" ]; then
  echo "== Morphe v03 测试页（含 v02 对比）"
  python3 web/build_morphe_v03.py "$MORPHE_ASSETS"
fi
if [ -d web/node_modules ] && [ -f "$MORPHE_ASSETS/morphe-bust-v04/layers.json" ]; then
  echo "== Morphe v04 测试页（含 v03 对比）"
  python3 web/build_morphe_v04.py "$MORPHE_ASSETS"
fi
if [ -f build/morphe_v04_bust.mimus ] && [ -f build/morphe_v04_full.mimus ]; then
  REAL="build/morphe_v04_bust.mimus build/morphe_v04_full.mimus"
  echo "== 真实模型测试（Morphe v04，AddressSanitizer + UBSan）"
  ${SAN_CXX:-g++} $STRICT $SAN $KEYED $CORE tests/test_real.cpp -o build/test_real
  ./build/test_real $REAL
  # 规模更大的一档：把全身模型的网格复制成 4 份（240 个网格、一万多个顶点）
  python3 tests/make_big.py build/morphe_v04_full.json build/big.json 4
  python3 tools/mimusc.py build/big.json build/big.mimus > /dev/null
  ./build/test_real build/big.mimus
  for k in bust full; do
    ./build/dump build/morphe_v04_$k.mimus > build/dump_native_real_$k.txt
    node tests/wasm_dump.mjs build/mimus2d_core.wasm build/morphe_v04_$k.mimus > build/dump_wasm_real_$k.txt
    python3 tests/compare.py build/dump_native_real_$k.txt build/dump_wasm_real_$k.txt
    node tests/wasm_dump.mjs build/mimus2d_core_simd.wasm build/morphe_v04_$k.mimus > build/dump_simd_real_$k.txt
    python3 tests/compare.py build/dump_native_real_$k.txt build/dump_simd_real_$k.txt
  done
  echo "== 性能基准"
  clang++ $STRICT -O2 $KEYED $CORE tests/bench.cpp -o build/bench
  python3 tests/bench_report.py $REAL build/big.mimus
  if [ -f web/morphe_v04.html ] && [ -d tests/visual/ref ] && python3 -c "import playwright, PIL" 2>/dev/null \
     && { [ -x /usr/bin/google-chrome ] || [ -x /usr/bin/chromium ] || [ -x /usr/bin/chromium-browser ]; }; then
    echo "== 画面回归测试"
    python3 tests/visual_test.py
  else
    echo "== 跳过画面回归测试（需要 Chrome、playwright 和已生成的 morphe_v04.html）"
  fi
fi
echo "== 全部通过"
