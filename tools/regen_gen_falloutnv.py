#!/usr/bin/env python3
"""Generates gen/ (recompiled C) for the Fallout: New Vegas port from your own files.
Usage: python tools/regen_gen_falloutnv.py GAME_DIR
GAME_DIR needs FalloutNV.exe, d3dx9_38.dll, binkw32.dll, libvorbis.dll and
libvorbisfile.dll (the DirectX DLL may be in redist/). The exe may be the Steam
one (1.4.0.525): its SteamStub wrapper is removed first with
tools/steamstub_unpack.py into analysis/FalloutNV.unpacked.exe, and the phone
decrypts the user's own Steam exe the same way at load (runtime/steamstub.c).
A DRM-free exe (GOG/Epic) is lifted as is.
Needs: pip install capstone==5.0.9 pefile==2024.8.26 cryptography"""
import math, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "tools")
# (file, module name in gen/, load address): same bases as Fallout 3, clear of the
# exe (0x400000-0x147B000) and the guest stacks at 0x10000000; see runtime/modules.c.
MODULES = [
    ("d3dx9_38.dll", "d3dx9", "08000000", "functions_d3dx.json"),
    ("binkw32.dll", "bink", "0A000000", "functions_bink.json"),
    ("libvorbis.dll", "vorbis", "0B000000", "functions_vorbis.json"),
    ("libvorbisfile.dll", "vorbisf", "0C000000", "functions_vorbisf.json"),
]


def find(game, name):
    for d in (game, os.path.join(game, "redist"), os.path.join(game, "Redist")):
        if os.path.isdir(d):
            for f in os.listdir(d):
                if f.lower() == name:
                    return os.path.join(d, f)
    sys.exit("missing %s in %s" % (name, game))


def check_exe(path):
    """Refuse an exe whose code is still encrypted: it would lift to garbage."""
    import pefile
    pe = pefile.PE(path, fast_load=True)
    names = [s.Name.rstrip(b"\0").decode(errors="replace") for s in pe.sections]
    text = next((s for s in pe.sections if s.Name.startswith(b".text")), None)
    data = text.get_data() if text else b""
    ent = 0.0
    if data:
        counts = [0] * 256
        for b in data:
            counts[b] += 1
        ent = -sum(c / len(data) * math.log2(c / len(data)) for c in counts if c)
    if ".bind" in names or ent > 7.5:
        sys.exit("%s still has encrypted code (sections %s, .text entropy %.2f) and cannot be "
                 "recompiled." % (path, ", ".join(names), ent))


def run(*args, cwd=ROOT):
    print(">", " ".join(args), flush=True)
    subprocess.check_call([sys.executable, *args], cwd=cwd, env=dict(os.environ, LIFT_GAME="falloutnv"))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    game = os.path.abspath(sys.argv[1])
    exe = find(game, "falloutnv.exe")
    an = os.path.join(ROOT, "analysis")
    os.makedirs(an, exist_ok=True)
    sys.path.insert(0, TOOLS)
    import steamstub_unpack
    if steamstub_unpack.has_bind(exe):
        out = os.path.join(an, "FalloutNV.unpacked.exe")
        steamstub_unpack.unpack(exe, out)
        exe = out
    check_exe(exe)
    os.makedirs(os.path.join(ROOT, "gen"), exist_ok=True)
    run("discover.py", exe, os.path.join(an, "functions.json"), cwd=TOOLS)
    for f, mod, base, js in MODULES:
        run("discover.py", find(game, f), os.path.join(an, js), base, cwd=TOOLS)
    run("tools/lift.py", exe, "analysis/functions.json", "gen", "exe")
    for f, mod, base, js in MODULES:
        run("tools/lift.py", find(game, f), "analysis/" + js, "gen", mod, base)
    with open(os.path.join(ROOT, "gen", "GAME"), "w") as f:
        f.write("falloutnv\n")
    print("gen/ is ready")


main()
