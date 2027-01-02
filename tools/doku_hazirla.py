#!/usr/bin/env python3
"""Scanned materials of the cabin: Poly Haven scans (CC0) -> the last section of valtorre.vkit.

    python3 tools/doku_hazirla.py valtorre.vkit [folder for the downloads]
    python3 tools/doku_hazirla.py valtorre.vkit [folder] --ekle NAME ...     only these are made anew and put behind the others, which stay as they are

Every scan becomes two pictures that repeat without a seam:
  A  R, G: tangent space normal (y up)   B: roughness as a factor (its rough end = 1)
  B  dyed materials: R: tone (sqrt(brightness / mean / 2))   G: occlusion, 1024 at most;   wood: RGB: colour factor, coded the same way
The material's own colour stays with the car: the scan only says where it is lighter, darker, rougher.
One more record carries the studio's road (a Poly Haven panorama, CC0): wood = 2, size = its width, metres = height of the camera,
A = the panorama without its sun, colour c = sqrt(x / (x + 1)), B = 12 f32: direction to the sun, light of the sun, light of the sky on flat
ground, share of u where +z lies, 1 if u grows towards +x, 0. A game that brings its own surroundings can leave it out: --yolsuz
Section at the end of the file: { str name, u8 wood, u16 size, f32 metres, u32 bytes A, A.jpg, u32 bytes B, B.jpg } * count, then
"DOKU" u32 count, u32 offset of the section. Readers that do not know it never look there.
Needs numpy and Pillow.
"""
import concurrent.futures, hashlib, io, json, os, struct, subprocess, sys
import numpy as np
from PIL import Image, ImageFile

ImageFile.MAXBLOCK = 1 << 26

#        scan                     size  wood  gloss/tone smoothing over a share of the tile (0: keep all of it)
SCANS = [("leather_red_02",        2048, 0, 0.10),    # full grain leather: seats; the moulded dash skin wears the same grain, smaller
         ("leather_white",         1024, 0, 0.10),    # smooth nappa: door cards, sport seats, hard plastic
         ("fabric_leather_02",     2048, 0, 0.16),    # creased leather of an older car
         ("scuba_suede",           1024, 0, 0.12),    # suede: sport headliner
         ("cotton_jersey",         1024, 0, 0.10),    # knitted headliner
         ("poly_wool_herringbone", 1024, 0, 0.10),    # woven trim, seat belts
         ("caban",                 1024, 0, 0.10),    # cut pile carpet
         ("dirty_carpet",          1024, 0, 0.08),    # loop pile floor mats
         ("natural_walnut_veneer", 2048, 1, 0),       # figured walnut
         ("smoked_walnut_veneer",  1024, 1, 0),       # straight walnut
         ("rubber_tiles",          1024, 0, 0.25),    # black rubber: what a computed tyre lacks, its skin: bloom, rubbed places, the finest grain
         ("blue_metal_plate",      1024, 0, 0.25)]    # worn sheet steel: scratches and stains for brake discs

# a plain piece cut out of a larger scan: resolution it is taken from, left and upper corner and side as parts of the picture. Its edges are blended over a quarter of the side, so that it repeats.
PIECE = {"rubber_tiles": ("8k", 0.0125, 0.0450, 0.170), "blue_metal_plate": ("8k", 0.315, 0.520, 0.300)}


ROAD = ("derelict_airfield_01", 1.6, 0.5, 1)    # height of the camera, turn, mirrored: the runway lies along z and the sun stands before the car, on the side the first view shows


def fetch(url, out):
    subprocess.run(["curl", "-sf", "-m", "120", "--retry", "3", "-A", "asset-fetch/1.0", url, "-o", out], check=True)


def scan(name, folder):
    os.makedirs(folder + "/raw", exist_ok=True); os.makedirs(folder + "/meta", exist_ok=True)
    j = f"{folder}/meta/{name}.json"
    if not os.path.exists(j): fetch("https://api.polyhaven.com/files/" + name, j)
    files = json.load(open(j)); got = {}
    for key, maps in (("n", ["nor_gl"]), ("arm", ["arm"]), ("c", ["Diffuse", "coll1"])):
        m = next(k for k in maps if k in files); res, kind = (PIECE[name][0], "jpg") if name in PIECE else ("2k", "png"); f = files[m][res][kind]; o = f"{folder}/raw/{name}_{m}.{kind}"
        if not (os.path.exists(o) and hashlib.md5(open(o, "rb").read()).hexdigest() == f["md5"]): fetch(f["url"], o)
        got[key] = o
    j = f"{folder}/meta/{name}_info.json"
    if not os.path.exists(j): fetch("https://api.polyhaven.com/info/" + name, j)
    return got, json.load(open(j))["dimensions"][0] / 1000.0


def load(path, piece=None):
    im = Image.open(path)
    if piece:
        w = im.size[0]; x, y, n = (int(round(q * w)) for q in piece[1:]); m = n // 4
        a = np.asarray(im.crop((x, y, x + n, y + n)).convert("RGB"), np.float64) / 255.0; k = n - m; f = np.linspace(0, 1, m + 2)[1:-1]; f = f * f * (3 - 2 * f)
        b = a[:k].copy(); b[:m] = a[:m] * f[:, None, None] + a[k:] * (1 - f)[:, None, None]; c = b[:, :k].copy(); c[:, :m] = b[:, :m] * f[None, :, None] + b[:, k:] * (1 - f)[None, :, None]; return c
    a = np.asarray(im if im.mode in ("RGB", "I;16", "L", "RGBA") else im.convert("RGB"), np.float64)
    a = a / (65535.0 if a.max() > 255 else 255.0)
    return a[..., :3] if a.ndim == 3 else np.repeat(a[..., None], 3, 2)


def shrink(a, n):
    h, w = a.shape[:2]
    if (h, w) == (n, n): return a
    if h % n == 0 and w % n == 0: return a.reshape(n, h // n, n, w // n, -1).mean((1, 3))
    return np.stack([np.asarray(Image.fromarray(a[..., c].astype(np.float32)).resize((n, n), Image.BOX), np.float64) for c in range(a.shape[2])], 2)


def smooth(a, share):     # repeats at the edges
    n = a.shape[0]; f = np.fft.fftfreq(n); g = np.exp(-2 * (np.pi * share * n / 2.5) ** 2 * (f[:, None] ** 2 + f[None, :] ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a, axes=(0, 1)) * g[..., None], axes=(0, 1)))


def jpg(a, q, sub=0):     # sub: a photograph, colour stored coarser than light; else three independent channels
    o = io.BytesIO(); Image.fromarray((a * 255 + 0.5).clip(0, 255).astype(np.uint8), "RGB").save(o, "JPEG", quality=q, subsampling=sub, optimize=True, keep_rgb=not sub); return o.getvalue()


def prepare(name, size, wood, share, folder):
    f, metres = scan(name, folder); q = PIECE.get(name); metres *= q[3] * .75 if q else 1
    n = shrink(load(f["n"], q) * 2 - 1, size); arm = shrink(load(f["arm"], q), size); c = shrink(np.where((x := load(f["c"], q)) <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4), size)
    s = n[..., :2] / np.maximum(n[..., 2:], 0.2)                 # slopes
    s -= smooth(s, share) if share else s.mean((0, 1))           # folds of the piece on the scanner's table would repeat visibly
    z = 1 / np.sqrt(1 + (s ** 2).sum(-1, keepdims=True)); nxy = s * z * 0.5 + 0.5
    r = arm[..., 1:2]; r = r / np.maximum(1e-3, smooth(r, share)) * r.mean() if share else r; r = r / np.percentile(r, 97)
    a = np.concatenate([nxy, r], 2)
    if wood: b = np.sqrt(np.clip(c / c.mean((0, 1)), 0, 2) / 2)
    else:
        l = (c * [0.2126, 0.7152, 0.0722]).sum(-1, keepdims=True); l = l / np.maximum(1e-4, smooth(l, share))
        o = arm[..., 0:1]; o = o / np.percentile(o, 95)
        b = np.concatenate([np.sqrt(np.clip(l / l.mean(), 0, 2) / 2), np.clip(o, 0, 1), np.full_like(l, 0.5)], 2)
        b = shrink(b, min(size, 1024))
    A, B = jpg(a, 90), jpg(b, 86)
    print(f"{name:24s} {size} {metres * 1000:.0f} mm  {len(A) // 1024} + {len(B) // 1024} KB  slope {np.sqrt((s ** 2).mean()):.3f}  tone {b[..., 0].std():.3f}", flush=True)
    t = name.encode()
    return struct.pack("<B", len(t)) + t + struct.pack("<BHf", wood, size, metres) + struct.pack("<I", len(A)) + A + struct.pack("<I", len(B)) + B


def hdr(path):
    b = open(path, "rb").read(); i = b.index(b"\n\n") + 2; j = b.index(b"\n", i); t = b[i:j].split(); h, w = int(t[1]), int(t[3]); i = j + 1
    d = np.frombuffer(b, np.uint8); out = np.empty((h, w, 4), np.uint8)
    for y in range(h):
        i += 4
        for c in range(4):
            x = 0
            while x < w:
                n = int(d[i]); i += 1
                if n > 128: n -= 128; out[y, x:x + n, c] = d[i]; i += 1
                else: out[y, x:x + n, c] = d[i:i + n]; i += n
                x += n
    return out[..., :3].astype(np.float32) * np.ldexp(np.float32(1), out[..., 3:].astype(np.int32) - 136)


def road(folder):
    name, height, turn, flip = ROAD; j = f"{folder}/meta/{name}.json"; o = f"{folder}/raw/{name}_8k.hdr"
    if not os.path.exists(j): fetch("https://api.polyhaven.com/files/" + name, j)
    f = json.load(open(j))["hdri"]["8k"]["hdr"]
    if not (os.path.exists(o) and hashlib.md5(open(o, "rb").read()).hexdigest() == f["md5"]): fetch(f["url"], o)
    a = hdr(o); h, w = a.shape[:2]
    th, az = (np.arange(h) + 0.5) / h * np.pi, ((np.arange(w) + 0.5) / w - turn) * 2 * np.pi * (1 if flip else -1)
    dw = (np.sin(th) * (np.pi / h) * (2 * np.pi / w)).astype(np.float32)[:, None]
    y, x = np.unravel_index(a.sum(-1).argmax(), (h, w)); sun = np.array([np.sin(th[y]) * np.sin(az[x]), np.cos(th[y]), np.sin(th[y]) * np.cos(az[x])])
    c = (np.sin(th)[:, None] * (np.sin(az) * sun[0] + np.cos(az) * sun[2])[None] + np.cos(th)[:, None] * sun[1]).astype(np.float32)
    disc, ring = c > np.cos(np.radians(3.0)), (c > np.cos(np.radians(3.4))) & (c <= np.cos(np.radians(3.0)))
    glow = a[ring].mean(0); light = ((a[disc] - glow) * np.broadcast_to(dw, (h, w))[disc][:, None]).sum(0)
    a[disc] = glow; sky = (a[:h // 2] * (dw[:h // 2] * np.cos(th[:h // 2])[:, None])[..., None]).sum((0, 1))
    A = jpg(np.sqrt(np.clip(a, 0, 14) / (np.clip(a, 0, 14) + 1)), 88, 2); B = np.array([*sun, *light, *sky, turn, flip, 0], "<f4").tobytes()
    print(f"{name:24s} {w}  {len(A) // 1024} KB  sun {np.degrees(np.arcsin(sun[1])):.1f} deg up, {np.degrees(np.arctan2(sun[0], sun[2])):.0f} round, {light.round(2)}  sky {sky.round(2)}", flush=True)
    t = ("road:" + name).encode()
    return struct.pack("<B", len(t)) + t + struct.pack("<BHf", 2, w, height) + struct.pack("<I", len(A)) + A + struct.pack("<I", len(B)) + B


def main():
    Image.MAX_IMAGE_PIXELS = None; add = sys.argv[sys.argv.index("--ekle") + 1:] if "--ekle" in sys.argv else []; sys.argv = sys.argv[:sys.argv.index("--ekle")] if add else sys.argv
    away = "--yolsuz" in sys.argv; args = [a for a in sys.argv[1:] if a != "--yolsuz"]
    kit = args[0]; folder = args[1] if len(args) > 1 else "dokular_ham"
    d = open(kit, "rb").read()
    if add:      # the records that are there stay byte for byte; those of the same name are replaced
        assert d[-12:-8] == b"DOKU"; count, at = struct.unpack("<II", d[-8:]); i, old = at, []
        for _ in range(count):
            j = i; i += 1 + d[i]; name = d[j + 1:i].decode(); i += 7
            for _ in range(2): i += 4 + struct.unpack("<I", d[i:i + 4])[0]
            if name not in add: old.append(d[j:i])
        new = [prepare(*next(q for q in SCANS if q[0] == n), folder) for n in add]; out = b"".join(old + new); open(kit, "wb").write(d[:at] + out + b"DOKU" + struct.pack("<II", len(old) + len(new), at)); print(f"{kit}: {len(d)} -> {at + len(out) + 12} bytes"); return
    if d[-12:-8] == b"DOKU": d = d[:struct.unpack("<I", d[-4:])[0]]
    with concurrent.futures.ProcessPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        last = None if away else pool.submit(road, folder); out = b"".join(pool.map(prepare, *zip(*SCANS), [folder] * len(SCANS))) + (last.result() if last else b"")
    open(kit, "wb").write(d + out + b"DOKU" + struct.pack("<II", len(SCANS) + (not away), len(d)))
    print(f"{kit}: {len(d)} + {len(out) + 12} bytes")


if __name__ == "__main__": main()
