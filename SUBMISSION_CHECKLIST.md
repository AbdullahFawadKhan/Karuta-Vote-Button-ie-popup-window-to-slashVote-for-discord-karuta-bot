# PageForge Lite Submission Checklist

Everything needed for the course submission (based on `PageForge_Lite_Brief__Project_.pdf` and `pageforge_report_template.pdf`):

## Required Code & Build Files
- [x] `CMakeLists.txt` — C++17, STL + GoogleTest, optional `-DENABLE_ASAN=ON`
- [x] `Makefile` — verified fallback build with `g++ 12.2.0` (`-Wall -Wextra -Wpedantic`) and `asan` target
- [x] `src/policy.hpp` — common `ReplacementPolicy` interface
- [x] `src/policies.hpp`, `src/policies.cpp` — LRU, Clock, LRU-2, ARC
- [x] `src/buffer_pool.hpp`, `src/buffer_pool.cpp` — buffer pool loop, dirty flag, write-back tracking, trace loader
- [x] `src/extendible_hash.hpp`, `src/extendible_hash.cpp` — extendible hashing (bucket size 4, directory doubling, split order)
- [x] `src/bplus_tree.hpp`, `src/bplus_tree.cpp` — B+tree (max 4 keys, leaf/internal splits, linked leaves, range scan, lazy delete)
- [x] `src/sim_main.cpp` — `./sim <trace_file> <frames> <policy>`
- [x] `src/index_sim_main.cpp` — `./index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]`
- [x] `tests/test_pageforge.cpp` — GoogleTest unit/regression tests

## Required Traces, Expected Outputs & Scripts
- [x] `traces/tiny.trace`, `zipf_reads.trace`, `scan_pollution.trace`, `mixed.trace`
- [x] `traces/idx_tiny_hash.ops`, `idx_tiny_btree.ops`, `idx_point.ops`, `idx_range.ops`
- [x] `expected/idx_tiny_hash_page_accesses.txt` — exact line-by-line match verified
- [x] `expected/idx_tiny_btree_page_accesses.txt` — exact line-by-line match verified
- [x] `scripts/run_all.sh` — runs all 48 experiments and writes `results/results.csv`
- [x] `scripts/generate_figures.py` — generates Figs. 2, 3, and 4 directly from `results/results.csv`
- [x] `scripts/generate_appendix_table.py` — generates Table IX (Appendix A) directly from `results/results.csv`

## Verification Status (Run & Confirmed)
- [x] `tiny.trace` (3 frames): LRU `4/20/17/4`, Clock `3/21/18/4`, LRU-2 `9/15/12/3`, ARC `6/18/15/4`
- [x] `idx_tiny_hash.ops`: `hash,3,4,2,2,1,30` + exact page-access dump match
- [x] `idx_tiny_btree.ops`: `btree,3,9,5,1,1,8,56` + exact page-access dump match
- [x] Clean compile with `-Wall -Wextra -Wpedantic` and clean ASan/UBSan run
- [ ] Run `ctest --test-dir build` locally on a machine with CMake + GoogleTest installed (CMake was not preinstalled in the build container)

## Report & Before-Submit Edits
- [x] `report/report.md` — structured to match the IEEE template (Abstract, I–VIII, Appendix A & B)
- [x] `report/figures/fig2_buffer_128.svg`, `fig3_index_point_128.svg`, `fig4_btree_range.svg`
- [x] `results/results.csv` — all 48 verified experiment runs
- [ ] Replace `[Student Name 1..4]`, emails, and `Author Contributions` with real team member names
- [ ] Fill in your actual GitHub repository URL and `git rev-parse --short HEAD` commit hash in Appendix B
- [x] `idx_tiny_hash.ops` worked split example verified bit-by-bit in Section III-D of `report/report.md`
- [ ] Export `report/report.md` into the professor's IEEE LaTeX/Word template (4–5 pages excluding appendices) and confirm Fig. 1 class diagram matches your code
- [ ] Prepare each team member for the 15-minute individual viva covering every policy and both indexes

## Uploading to GitHub (Standard Workflow)
Note: Use real current timestamps when committing. Do not backdate commits or alter commit metadata.

```bash
cd pageforge_lite
git init -b main
git add CMakeLists.txt Makefile README.md SUBMISSION_CHECKLIST.md .gitignore src/ tests/ traces/ expected/ scripts/ results/ report/
git commit -m "Add PageForge Lite simulator, tests, experiment results, and report"
git remote add origin https://github.com/<your-username>/<your-repo>.git
git push -u origin main
```

Then run `git rev-parse --short HEAD` and paste the real commit hash into Appendix B of your final PDF report.
