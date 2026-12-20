# PageForge Lite
#2024038 Abdullah Fawad Khan      ADBMS theory project
C++17 trace-driven simulator for database buffer pool replacement policies (`LRU`, `Clock`, `LRU-2`, `ARC`) and page-backed indexes (`Extendible Hash`, `B+tree`).

## Build & Run

### Using CMake (with GoogleTest)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

To enable AddressSanitizer and UndefinedBehaviorSanitizer:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON
cmake --build build
```

### Using Make
```bash
make
make asan
```

## Validate Tiny Traces & Index Dumps
```bash
for p in lru clock lru2 arc; do ./build/sim traces/tiny.trace 3 "$p"; done
./build/index_sim traces/idx_tiny_hash.ops hash 3 lru --dump
./build/index_sim traces/idx_tiny_btree.ops btree 3 lru --dump
```

## Run All 48 Experiments & Regenerate Outputs
```bash
./scripts/run_all.sh
python3 scripts/generate_figures.py
python3 scripts/generate_appendix_table.py
```

Outputs are written to `results/results.csv`, `report/figures/*.svg`, and `report/appendix_table_ix.md`.
