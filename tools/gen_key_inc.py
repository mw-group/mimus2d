#!/usr/bin/env python3
"""把 32 字节的项目密钥变成核心编译时用的 mimus_key.inc。

密钥不以明文出现在二进制里：拆成两份（每次构建随机）、再打乱存放顺序。
这只是提高门槛：密钥最终必须在运行时拼出来，有决心的人能从二进制里取到。

用法： python3 tools/gen_key_inc.py keys/项目.key build/mimus_key.inc
       python3 tools/gen_key_inc.py --new keys/项目.key      # 生成一把新密钥
"""
import os
import random
import sys


def main(argv):
    if len(argv) == 3 and argv[1] == "--new":
        if os.path.exists(argv[2]):
            sys.exit(f"{argv[2]} 已经存在，不覆盖")
        os.makedirs(os.path.dirname(argv[2]) or ".", exist_ok=True)
        with open(argv[2], "wb") as f:
            f.write(os.urandom(32))
        os.chmod(argv[2], 0o600)
        print(f"新密钥: {argv[2]}（不要提交到 git，不要发给别人）")
        return 0
    if len(argv) != 3:
        print(__doc__)
        return 2
    key = open(argv[1], "rb").read()
    if len(key) != 32:
        sys.exit("密钥必须正好 32 字节")
    rnd = random.SystemRandom()
    order = list(range(32))
    rnd.shuffle(order)
    a = [rnd.randrange(256) for _ in range(32)]
    # 核心里： key[order[i]] = a[i] ^ b[31 - i]
    b = [0] * 32
    for i in range(32):
        b[31 - i] = key[order[i]] ^ a[i]
    arr = lambda v: ", ".join(str(x) for x in v)
    with open(argv[2], "w") as f:
        f.write("// 由 tools/gen_key_inc.py 生成，不要提交到 git\n")
        f.write(f"static volatile u8 kShareA[32] = {{{arr(a)}}};\n")
        f.write(f"static volatile u8 kShareB[32] = {{{arr(b)}}};\n")
        f.write(f"static volatile u8 kOrder[32] = {{{arr(order)}}};\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
