#!/usr/bin/env python3
# Writes core/vk_pages_data.inc from tools/cizimler/*.txt: one page a car, first line "#! NAME | CLASS NUMBER".
# Run it after changing a page:  python3 tools/cizim_gom.py
import pathlib
root = pathlib.Path(__file__).resolve().parent
pages = []
for f in sorted(root.glob("cizimler/*.txt")):
    text = f.read_text(encoding="utf-8").replace("\r\n", "\n")
    head, body = text.split("\n", 1)
    if not head.startswith("#!"):
        raise SystemExit(f"{f.name}: first line must be '#! NAME | CLASS'")
    name, cls = (x.strip() for x in head[2:].split("|"))
    lines = []
    for l in body.split("\n"):
        l = l.split("#", 1)[0].strip()
        if l:
            lines.append(" ".join(l.split()))
    pages.append((name, int(cls), "\n".join(lines)))
out = ["// written by tools/cizim_gom.py from tools/cizimler/*.txt - change the pages there"]
for name, cls, t in pages:
    parts = [t[i:i + 12000] for i in range(0, len(t), 12000)]      # compilers limit the length of one literal
    out.append(f'{{"{name}", {cls}, ' + "\n".join(f'R"~({p})~"' for p in parts) + "},")
(root.parent / "core" / "vk_pages_data.inc").write_text("\n".join(out) + "\n", encoding="utf-8")
print(len(pages), "pages")
# hand drawn cars (surface by surface): tools/yuzeyler/NAME.txt. The Levriero has its own builder and text; every other file is a page
# of vk_hand, first line "#! NAME | WHAT IT IS | NUMBER"; the number is what a saved recipe carries, so it never changes.
def clean(f):
    return "\n".join(l for l in (" ".join(x.split("#", 1)[0].split()) for x in f.read_text(encoding="utf-8").replace("\r\n", "\n").split("\n")) if l)
def literal(t):
    return "\n".join(f'R"~({t[i:i + 12000]})~"' for i in range(0, len(t), 12000))
hands = []
for f in sorted(root.glob("yuzeyler/*.txt")):
    t = clean(f)
    if f.stem == "levriero":
        (root.parent / "core" / f"vk_{f.stem}_text.inc").write_text("// written by tools/cizim_gom.py from tools/yuzeyler - change it there\n" + literal(t) + "\n", encoding="utf-8")
    else:
        head = f.read_text(encoding="utf-8").split("\n", 1)[0]
        if not head.startswith("#!"):
            raise SystemExit(f"{f.name}: first line must be '#! NAME | WHAT IT IS | NUMBER'")
        name, kind, no = (x.strip() for x in head[2:].split("|"))
        hands.append((int(no), name, kind, t))
    print(f.stem, len(t), "bytes")
hands.sort()
if [h[0] for h in hands] != list(range(2, 2 + len(hands))):
    raise SystemExit(f"numbers must run from 2 without a hole: {[h[0] for h in hands]}")
(root.parent / "core" / "vk_hand_pages.inc").write_text("// written by tools/cizim_gom.py from tools/yuzeyler/*.txt - change the pages there\n" + "".join(f'{{"{n}", "{k}", {literal(t)}}},\n' for _, n, k, t in hands), encoding="utf-8")
# pages the cars share (seats and the like): tools/yuzeyler/ortak/NAME.txt, taken in with "ekle NAME"
shared = [(f.stem, clean(f)) for f in sorted(root.glob("yuzeyler/ortak/*.txt"))]
(root.parent / "core" / "vk_hand_shared.inc").write_text("// written by tools/cizim_gom.py from tools/yuzeyler/ortak/*.txt - change the pages there\n" + "".join(f'{{"{n}", {literal(t)}}},\n' for n, t in shared), encoding="utf-8")
print(len(shared), "shared pages")
