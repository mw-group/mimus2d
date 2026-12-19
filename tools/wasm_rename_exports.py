#!/usr/bin/env python3
"""把 WASM 的导出名（mimus_update 之类）换成没有含义的短名字，并输出对照表。

用法： python3 tools/wasm_rename_exports.py in.wasm out.wasm map.json
对照表给框架层用；没有对照表的人只能看到 a、b、c… 这样的名字。
"""
import json
import random
import sys


def leb(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def read_leb(buf, pos):
    result = shift = 0
    while True:
        b = buf[pos]
        pos += 1
        result |= (b & 0x7F) << shift
        shift += 7
        if not b & 0x80:
            return result, pos


def short_name(i):
    letters = "abcdefghijklmnopqrstuvwxyz"
    s = ""
    i += 1
    while i:
        i, r = divmod(i - 1, 26)
        s = letters[r] + s
    return s


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 2
    buf = open(argv[1], "rb").read()
    if buf[:8] != b"\0asm\x01\0\0\0":
        sys.exit("不是 WASM 文件")
    out = bytearray(buf[:8])
    pos = 8
    mapping = {}
    while pos < len(buf):
        sid = buf[pos]
        size, body = read_leb(buf, pos + 1)
        section = buf[body:body + size]
        if sid == 7:   # 导出段
            count, p = read_leb(section, 0)
            entries = []
            for _ in range(count):
                n, p = read_leb(section, p)
                name = section[p:p + n].decode("utf-8")
                p += n
                kind = section[p]
                index, p2 = read_leb(section, p + 1)
                entries.append((name, kind, section[p + 1:p2]))
                p = p2
            ids = list(range(count))
            random.SystemRandom().shuffle(ids)
            new = bytearray(leb(count))
            for (name, kind, index), i in zip(entries, ids):
                short = short_name(i)
                mapping[name] = short
                new += leb(len(short)) + short.encode() + bytes([kind]) + index
            section = bytes(new)
        out += bytes([sid]) + leb(len(section)) + section
        pos = body + size
    open(argv[2], "wb").write(out)
    json.dump(mapping, open(argv[3], "w"), sort_keys=True)
    print(f"{argv[2]}: {len(out)} 字节，改名 {len(mapping)} 个导出")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
