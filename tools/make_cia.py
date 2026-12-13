#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts a DSi ROM into a CIA for the 3DS HOME menu (custom firmware only, the signatures are not valid).

Takes certificates, ticket and TMD from another homebrew CIA of the same kind and replaces title ID, sizes and hashes."""
import hashlib, os, struct, sys

TEMPLATE = os.environ.get("CIA_TEMPLATE", os.path.expanduser("~/3ds-builds/dsidl-0.1.1/dsidl.cia"))

def align(x):
    return (x + 63) & ~63

def parse(cia):
    header, _, _, certs, ticket, tmd, meta, content = struct.unpack("<IHHIIIIQ", cia[:0x20])
    off = align(header)
    parts = {"header": cia[:header]}
    for name, size in (("certs", certs), ("ticket", ticket), ("tmd", tmd), ("content", content)):
        parts[name] = cia[off:off + size]
        off += align(size)
    parts["meta"] = cia[off:off + meta]
    return parts

def title_id(srl):
    low, high = struct.unpack("<II", srl[0x230:0x238])
    return struct.pack(">II", 0x00048000 | (high & 0xFFFF), low)

def main():
    srl = open(sys.argv[1], "rb").read()
    p = parse(open(TEMPLATE, "rb").read())
    tid = title_id(srl)

    ticket = bytearray(p["ticket"])
    ticket[0x1DC:0x1E4] = tid

    tmd = bytearray(p["tmd"])
    assert struct.unpack(">H", tmd[0x1DE:0x1E0])[0] == 1, "Template must have one content"
    assert len(tmd) == 0xB04 + 0x30
    tmd[0x18C:0x194] = tid
    assert struct.unpack(">H", tmd[0xB04 + 6:0xB04 + 8])[0] & 1 == 0, "Template must not be encrypted"
    tmd[0xB04 + 8:0xB04 + 0x10] = struct.pack(">Q", len(srl))
    tmd[0xB04 + 0x10:0xB04 + 0x30] = hashlib.sha256(srl).digest()
    tmd[0x204 + 4:0x204 + 0x24] = hashlib.sha256(tmd[0xB04:0xB34]).digest()
    tmd[0x1E4:0x204] = hashlib.sha256(tmd[0x204:0xB04]).digest()

    header = bytearray(p["header"])
    struct.pack_into("<I", header, 0x14, 0) # No meta data.
    struct.pack_into("<Q", header, 0x18, len(srl))

    out = b""
    for part in (bytes(header), p["certs"], bytes(ticket), bytes(tmd), srl):
        out += part.ljust(align(len(part)), b"\0")
    open(sys.argv[2], "wb").write(out)
    print("built ...", os.path.basename(sys.argv[2]), "title", tid.hex())

if __name__ == "__main__":
    main()
