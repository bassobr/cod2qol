#!/usr/bin/env python3
"""Generate a forwarding .def for the mss32.dll proxy.

Reads the export table of the user's original mss32.dll (pure-Python PE parser,
no dependencies) and writes one forwarder per export to mss32_orig.dll,
preserving ordinals.

usage: tools/gen_def.py <path/to/original/mss32.dll> [out.def] [--target mss32_orig]
"""
import struct
import sys


def rva_to_off(sections, rva):
    for va, vsize, raw, rsize in sections:
        if va <= rva < va + max(vsize, rsize):
            return rva - va + raw
    raise ValueError(f"RVA {rva:#x} outside sections")


def read_cstr(data, off):
    end = data.index(b"\0", off)
    return data[off:end].decode("ascii")


def exports(path):
    data = open(path, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE file")
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    if struct.unpack_from("<H", data, opt)[0] != 0x10B:
        raise ValueError("expected a 32-bit PE")
    exp_rva, exp_size = struct.unpack_from("<II", data, opt + 96)
    sections = []
    for i in range(nsec):
        s = opt + opt_size + i * 40
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, s + 8)
        sections.append((va, vsize, raw, rsize))

    e = rva_to_off(sections, exp_rva)
    (base, nfuncs, nnames, funcs_rva, names_rva, ords_rva) = struct.unpack_from("<IIIIII", data, e + 16)
    funcs = struct.unpack_from(f"<{nfuncs}I", data, rva_to_off(sections, funcs_rva))
    names = struct.unpack_from(f"<{nnames}I", data, rva_to_off(sections, names_rva)) if nnames else ()
    ords = struct.unpack_from(f"<{nnames}H", data, rva_to_off(sections, ords_rva)) if nnames else ()

    by_index = {}
    for name_rva, idx in zip(names, ords):
        by_index[idx] = read_cstr(data, rva_to_off(sections, name_rva))
    out = []
    for idx, frva in enumerate(funcs):
        if frva == 0:
            continue
        out.append((base + idx, by_index.get(idx)))
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    target = "mss32_orig"
    if "--target" in sys.argv:
        target = sys.argv[sys.argv.index("--target") + 1]
        args.remove(target)
    if not args:
        print(__doc__)
        sys.exit(1)
    src = args[0]
    dst = args[1] if len(args) > 1 else "src/proxy/exports.def"

    lines = ["LIBRARY mss32", "EXPORTS"]
    named = 0
    for ordinal, name in exports(src):
        if name:
            # GNU ld: "exportname = module.symbol @ordinal" creates a forwarder.
            lines.append(f"  {name} = {target}.{name} @{ordinal}")
            named += 1
        else:
            lines.append(f"  ord{ordinal} = {target}.#{ordinal} @{ordinal} NONAME")
    open(dst, "w").write("\n".join(lines) + "\n")
    print(f"{dst}: {len(lines) - 2} exports ({named} named) -> {target}.dll")


if __name__ == "__main__":
    main()
