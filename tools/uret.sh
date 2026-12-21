#!/bin/sh
# Bütün gövdeleri ve modülleri paralel üretir, ardından valtorre.vkit dosyasını derler.
#   sh tools/uret.sh [gövde ...]      gövde adı verilmezse hepsi + modüller ("mods" yalnız modüller demektir)
# JOBS: aynı anda çalışan Blender sayısı (varsayılan 4). BLENDER: blender.exe yolu.
cd "$(dirname "$0")/.." || exit 1
B=${BLENDER:-"/c/Program Files/Blender Foundation/Blender 5.0/blender.exe"}
OUT=build/generated_kit_src; LOG=build/uret_log; mkdir -p "$LOG"; rm -f "$LOG"/*.txt
LIST=${*:-"mods corteo rocca sovrana solenne lucerna strale ondina gemma sferza"}
export B OUT LOG
printf '%s\n' $LIST | xargs -P "${JOBS:-4}" -I{} sh -c '
  if [ {} = mods ]; then a="--mods-only"; else a="--only {}"; fi
  "$B" -b --factory-startup --python-exit-code 1 --python tools/blender_gen/generate_all.py -- "$OUT" $a > "$LOG/{}.txt" 2>&1 \
    && echo "tamam {}" || { echo "HATA {}"; grep -A12 Traceback "$LOG/{}.txt"; touch "$LOG/hata"; }'
if [ -f "$LOG/hata" ]; then rm "$LOG/hata"; exit 1; fi
build/Release/kitbuild.exe "$OUT" valtorre.vkit | tail -3
