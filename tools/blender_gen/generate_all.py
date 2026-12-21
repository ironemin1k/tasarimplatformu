# tools/blender_gen/generate_all.py
# Master headless Blender 5.0 generator: builds all 9 copyright-free vehicle archetypes (.glb + .bays.json),
# 12 standalone 3D wheel rims, and 44 conformal 3D modular parts into <out_dir>.
#
# Usage:
#   blender.exe --background --factory-startup --python tools/blender_gen/generate_all.py -- <out_dir> [--only slug | --mods-only]

import sys
import os
import time

THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if THIS_DIR not in sys.path:
    sys.path.insert(0, THIS_DIR)

from archetypes import ARCHETYPES
from body_builder import build_vehicle_archetype
from modules_builder import generate_all_modules


def main():
    argv = sys.argv
    args = argv[argv.index("--") + 1:] if "--" in argv else []
    out_dir = args[0] if args else os.path.join(os.path.dirname(THIS_DIR), "..", "build", "generated_kit_src")
    out_dir = os.path.abspath(out_dir)
    only = None
    if "--only" in args:
        idx = args.index("--only")
        if idx + 1 < len(args):
            only = args[idx + 1]

    t0 = time.time()
    bodies_dir = os.path.join(out_dir, "bodies")
    os.makedirs(bodies_dir, exist_ok=True)

    for cfg in ARCHETYPES:
        if "--mods-only" in args:
            break
        if only and cfg["slug"] != only:
            continue
        glb_p = os.path.join(bodies_dir, f"{cfg['slug']}.glb")
        bay_p = os.path.join(bodies_dir, f"{cfg['slug']}.bays.json")
        build_vehicle_archetype(cfg, glb_p, bay_p)

    if not only:
        generate_all_modules(out_dir)

    print(f"=== ALL ASSETS GENERATED IN {time.time() - t0:.1f}s AT {out_dir} ===", flush=True)


if __name__ == "__main__":
    main()
