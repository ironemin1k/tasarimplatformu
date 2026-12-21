#!/bin/sh
# kontrol.sh - runs every check on the kit, one process per body, JOBS at a time
#   tools/kontrol.sh [kit] [random settings per body] [output folder]
KIT=${1:-valtorre.vkit}; N=${2:-20}; OUT=${3:-build/kontrol}; JOBS=${JOBS:-5}
BIN=build/Release; [ -d "$BIN" ] || BIN=build
mkdir -p "$OUT"; rm -f "$OUT"/*.txt
export KIT N OUT BIN
{
  echo "$BIN/lamptest 50 1 > $OUT/lamptest.txt 2>&1"
  for b in 0 1 2 3 4 5 6 7 8; do
    echo "SWEEP_BODY=$b $BIN/sweep $KIT $N > $OUT/sweep_$b.txt 2>&1"
    echo "$BIN/isect_kit $KIT $b > $OUT/isect_$b.txt 2>&1"
    echo "$BIN/audit $KIT $b > $OUT/audit_$b.txt 2>&1"
    echo "$BIN/normcheck $KIT $b > $OUT/norm_$b.txt 2>&1"
  done
} | tr '\n' '\0' | xargs -0 -P "$JOBS" -I{} sh -c "{}"
echo "== lamptest"; tail -1 "$OUT/lamptest.txt"
echo "== sweep"; grep -h "ayar," "$OUT"/sweep_*.txt | grep -v "^toplam"
echo "== isect_kit (visible crossings: factory, max, min)"; cat "$OUT"/isect_*.txt | grep "visible from outside: body" | sed 's/.*(visible/(visible/' | sort | uniq -c
echo "== audit"; grep -h "ucgen |" "$OUT"/audit_*.txt
echo "== normcheck (LOD0)"; grep -h "factory" "$OUT"/norm_*.txt | awk '{print $3}' | sort -n | sed -n '1p;$p' | tr '\n' ' '; echo
