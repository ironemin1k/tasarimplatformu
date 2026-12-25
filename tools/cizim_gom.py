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
# drawings of cars that have their own builder (surface by surface, vk_net): tools/yuzeyler/NAME.txt -> core/vk_NAME_text.inc
for f in sorted(root.glob("yuzeyler/*.txt")):
    t = "\n".join(l for l in (" ".join(x.split("#", 1)[0].split()) for x in f.read_text(encoding="utf-8").split("\n")) if l)
    parts = [t[i:i + 12000] for i in range(0, len(t), 12000)]
    (root.parent / "core" / f"vk_{f.stem}_text.inc").write_text("// written by tools/cizim_gom.py from tools/yuzeyler - change it there\n" + "\n".join(f'R"~({p})~"' for p in parts) + "\n", encoding="utf-8")
    print(f.stem, len(t), "bytes")
