#!/usr/bin/env python3
"""把模型或贴图封装成加密文件（ChaCha20-Poly1305，RFC 8439）。只在我们自己这边运行。

用法： python3 tools/mimus_seal.py <密钥文件> <model|texture|pack> <输入> <输出>

封装后的布局（小端）：
  0  "MIMX"
  4  u16 版本 = 1
  6  u16 类型（1 模型，2 贴图，3 模型包）
  8  12 字节随机数（每次封装都不同）
  20 u32 明文长度
  24 8 字节 0（核心解封后在这里盖记号）
  32 密文
  末尾 16 字节认证标签（覆盖文件头和密文，任何一个比特被改都会校验失败）
"""
import os
import struct
import sys

KINDS = {"model": 1, "texture": 2, "pack": 3}


def seal(key, kind, plain, nonce=None):
    try:
        from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
    except ImportError:
        sys.exit("需要 Python 的 cryptography 包： pip install cryptography")
    if len(key) != 32:
        sys.exit("密钥必须正好 32 字节")
    nonce = nonce or os.urandom(12)
    header = b"MIMX" + struct.pack("<HH", 1, kind) + nonce + struct.pack("<I", len(plain)) + b"\0" * 8
    return header + ChaCha20Poly1305(key).encrypt(nonce, plain, header)


def main(argv):
    if len(argv) != 5 or argv[2] not in KINDS:
        print(__doc__)
        return 2
    key = open(argv[1], "rb").read()
    out = seal(key, KINDS[argv[2]], open(argv[3], "rb").read())
    with open(argv[4], "wb") as f:
        f.write(out)
    print(f"{argv[4]}: {len(out)} 字节（已封装）")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
