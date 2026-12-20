#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SIM="$ROOT/build/sim"
IDX="$ROOT/build/index_sim"
OUT="$ROOT/results/results.csv"

mkdir -p "$ROOT/results"

if [[ ! -x "$SIM" || ! -x "$IDX" ]]; then
  echo "Binaries not found in $ROOT/build. Run cmake build or make first." >&2
  exit 1
fi

echo "workload,index,frames,policy,hits,misses,evictions,writebacks,hit_ratio" > "$OUT"

for trace in zipf_reads scan_pollution mixed; do
  for frames in 32 128; do
    for policy in lru clock lru2 arc; do
      line=$("$SIM" "$ROOT/traces/${trace}.trace" "$frames" "$policy")
      IFS=',' read -r pol fr hits misses evicts wbs ratio <<< "$line"
      echo "${trace},none,${fr},${pol},${hits},${misses},${evicts},${wbs},${ratio}" >> "$OUT"
    done
  done
done

for spec in "idx_point:hash" "idx_point:btree" "idx_range:btree"; do
  ops="${spec%%:*}"
  idx_type="${spec##*:}"
  for frames in 32 128; do
    for policy in lru clock lru2 arc; do
      mapfile -t lines < <("$IDX" "$ROOT/traces/${ops}.ops" "$idx_type" "$frames" "$policy")
      if [[ "$frames" -eq 32 && "$policy" == "lru" ]]; then
        echo "${ops},${idx_type}: ${lines[0]}" > "$ROOT/results/struct_${ops}_${idx_type}.txt"
      fi
      IFS=',' read -r pol fr hits misses evicts wbs ratio <<< "${lines[1]}"
      echo "${ops},${idx_type},${fr},${pol},${hits},${misses},${evicts},${wbs},${ratio}" >> "$OUT"
    done
  done
done

echo "Wrote $(wc -l < "$OUT") lines (header + 48 runs) to $OUT"
