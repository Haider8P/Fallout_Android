#!/usr/bin/env python3
"""Generates gen/ (recompiled C) for the Fallout 3 port from your own files.
Usage: python tools/regen_gen_fallout3.py GAME_DIR
GAME_DIR needs Fallout3.exe, d3dx9_42.dll, D3DCompiler_42.dll, binkw32.dll,
libvorbis.dll and libvorbisfile.dll (the DirectX DLLs may be in redist/).
Needs: pip install capstone==5.0.9 pefile==2024.8.26"""
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "tools")
# (file, module name in gen/, load address): bases keep clear of the exe
# (0x400000-0x151F000) and the guest stacks at 0x10000000; see runtime/modules.c.
MODULES = [
    ("d3dx9_42.dll", "d3dx9", "08000000", "functions_d3dx.json"),
    ("d3dcompiler_42.dll", "d3dc", "09000000", "functions_d3dc.json"),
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


def run(*args, cwd=ROOT):
    print(">", " ".join(args), flush=True)
    subprocess.check_call([sys.executable, *args], cwd=cwd, env=dict(os.environ, LIFT_GAME="fallout3"))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    game = os.path.abspath(sys.argv[1])
    an = os.path.join(ROOT, "analysis")
    os.makedirs(an, exist_ok=True)
    os.makedirs(os.path.join(ROOT, "gen"), exist_ok=True)
    exe = find(game, "fallout3.exe")
    run("discover.py", exe, os.path.join(an, "functions.json"), cwd=TOOLS)
    for f, mod, base, js in MODULES:
        run("discover.py", find(game, f), os.path.join(an, js), base, cwd=TOOLS)
    run("tools/lift.py", exe, "analysis/functions.json", "gen", "exe")
    for f, mod, base, js in MODULES:
        run("tools/lift.py", find(game, f), "analysis/" + js, "gen", mod, base)
    with open(os.path.join(ROOT, "gen", "GAME"), "w") as f:
        f.write("fallout3\n")
    print("gen/ is ready")


main()
