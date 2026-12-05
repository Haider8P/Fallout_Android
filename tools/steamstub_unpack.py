#!/usr/bin/env python3
"""Removes SteamStub (Variant 2.1, x86) from a Steam FalloutNV.exe (or TESV.exe)
and writes a plain PE that discover.py / lift.py can read.

Usage: steamstub_unpack.py FalloutNV.exe FalloutNV.unpacked.exe

Python twin of runtime/steamstub.c + tools/steamstub-unpack (project tools):
same per-build table, same checks. The phone runs runtime/steamstub.c on the
user's own Steam exe at load time, so the lifted code (from this output) and
the code in guest memory match byte for byte.
Needs: pip install pefile cryptography
"""
import struct
import sys

# name, appid, payload offsets (oep, aes key, aes iv, stolen bytes), plaintext .text[0:16]
PROFILES = [
    ("TESV.exe", 72850, 0xD2C, 0xA58, 0xC88, 0xC98, bytes.fromhex("c20400cccccccccccccccccccccccccc")),
    ("FalloutNV.exe", 22380, 0x254, 0x938, 0x468, 0x478, bytes.fromhex("558bec8b450850e8140000008bc8e82d")),
]


def steam_xor(d):
    d = bytearray(d)
    key = struct.unpack_from("<I", d, 0)[0]
    for x in range(4, len(d) - 3, 4):
        v = struct.unpack_from("<I", d, x)[0]
        struct.pack_into("<I", d, x, v ^ key)
        key = v
    return bytes(d)


def pe_checksum(b, csum_off):
    s = 0
    n = len(b)
    for i in range(0, n, 2):
        if i in (csum_off, csum_off + 2):
            continue
        s += b[i] | ((b[i + 1] << 8) if i + 1 < n else 0)
        s = (s & 0xFFFF) + (s >> 16)
    s = (s & 0xFFFF) + (s >> 16)
    return (s + n) & 0xFFFFFFFF


def has_bind(path):
    import pefile
    pe = pefile.PE(path, fast_load=True)
    return any(s.Name.startswith(b".bind") for s in pe.sections)


def unpack(src, dst):
    """Returns the profile name. Raises SystemExit on an unknown build."""
    import pefile
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    data = bytearray(open(src, "rb").read())
    pe = pefile.PE(data=bytes(data), fast_load=True)
    ib = pe.OPTIONAL_HEADER.ImageBase
    secs = pe.sections
    bind = next((s for s in secs if s.Name.startswith(b".bind")), None)
    if bind is None:
        sys.exit("%s has no .bind section: not SteamStub-protected" % src)
    if bind is not secs[-1]:
        sys.exit(".bind is not the last section: unknown layout")
    braw, bsz = bind.PointerToRawData, bind.SizeOfRawData
    hdr = prof = None
    for base in range(0, bsz - 0x40 + 1, 4):
        w = steam_xor(data[braw + base:braw + base + 0x40])
        for p in PROFILES:
            for af in (0x2C, 0x28):
                if struct.unpack_from("<I", w, af)[0] == p[1]:
                    hdr, prof = (w, af), p
                    break
            if prof:
                break
        if prof:
            break
    if not prof:
        sys.exit("SteamStub header with a known AppID not found")
    w, af = hdr
    pdva, pds = struct.unpack_from("<II", w, af - 8)
    off = pe.get_offset_from_rva(pdva - ib)
    pay = steam_xor(data[off:off + pds])
    name, _, o_oep, o_key, o_iv, o_st, prologue = prof
    key = pay[o_key:o_key + 32]
    ecb = lambda b: Cipher(algorithms.AES(key), modes.ECB()).decryptor().update(b)
    iv = ecb(pay[o_iv:o_iv + 16])
    stolen = pay[o_st:o_st + 16]
    text = secs[0]
    enc = (text.Misc_VirtualSize + 15) & ~15
    enc = min(enc, text.SizeOfRawData & ~15)
    tr = text.PointerToRawData
    ct = stolen + bytes(data[tr:tr + enc - 16])
    pt = Cipher(algorithms.AES(key), modes.CBC(iv)).decryptor().update(ct)
    if pt[:16] != prologue:
        sys.exit("decrypt verification failed: not a %s build this tool knows" % name)
    data[tr:tr + enc] = pt
    oep = struct.unpack_from("<I", pay, o_oep)[0]
    # PE fix-up: entry, drop .bind, SizeOfImage, security dir, checksum
    peo = struct.unpack_from("<I", data, 0x3C)[0]
    fh = peo + 4
    nsec, = struct.unpack_from("<H", data, fh + 2)
    optsz, = struct.unpack_from("<H", data, fh + 16)
    opt = fh + 20
    last = opt + optsz + 40 * (nsec - 1)
    struct.pack_into("<I", data, opt + 16, oep - ib)
    data[last:last + 40] = bytes(40)
    struct.pack_into("<H", data, fh + 2, nsec - 1)
    struct.pack_into("<I", data, opt + 56, bind.VirtualAddress)
    struct.pack_into("<II", data, opt + 128, 0, 0)
    del data[braw:]
    struct.pack_into("<I", data, opt + 64, pe_checksum(data, opt + 64))
    open(dst, "wb").write(data)
    print("steamstub: %s decrypted (%d bytes of code), entry VA %#x -> %s" % (name, enc, oep, dst))
    return name


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    unpack(sys.argv[1], sys.argv[2])
