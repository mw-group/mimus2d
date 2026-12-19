#!/usr/bin/env python3
"""把模型、贴图和别的附带文件打成一个模型包（之后通常再用 mimus_seal.py 封装）。

用法： python3 tools/mimus_pack.py <输出.mimp> <model.mimus> [贴图.png ...] [名字=文件 ...]

- 第一个参数之后的第一个文件是模型；写成“名字=文件”的是别的附带文件；其余的按顺序当作贴图。
- 包里每份数据按 8 字节对齐，核心直接在包的内存里读模型，不拷贝。
"""
import pathlib
import struct
import sys

MODEL, TEXTURE, OTHER = 1, 2, 3


def pack(entries):
    """entries: [(类型, 名字, 数据 bytes), ...] → 包的 bytes"""
    table = 16 + 16 * len(entries)
    names, name_at = bytearray(), []
    for _, name, _ in entries:
        name_at.append(table + len(names))
        names += name.encode("utf-8") + b"\0"
    pos = table + len(names)
    body, rows = bytearray(), []
    for (kind, _, data), at in zip(entries, name_at):
        pad = (-(pos + len(body))) % 8
        body += b"\0" * pad
        rows.append(struct.pack("<IIII", kind, at, pos + len(body), len(data)))
        body += data
    total = pos + len(body)
    return b"MIMP" + struct.pack("<III", 1, len(entries), total) + b"".join(rows) + bytes(names) + bytes(body)


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    entries = [(MODEL, pathlib.Path(argv[2]).name, pathlib.Path(argv[2]).read_bytes())]
    for a in argv[3:]:
        if "=" in a:
            name, path = a.split("=", 1)
            entries.append((OTHER, name, pathlib.Path(path).read_bytes()))
        else:
            entries.append((TEXTURE, pathlib.Path(a).name, pathlib.Path(a).read_bytes()))
    out = pack(entries)
    pathlib.Path(argv[1]).write_bytes(out)
    print(f"{argv[1]}: {len(out)} 字节，{len(entries)} 个文件")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
