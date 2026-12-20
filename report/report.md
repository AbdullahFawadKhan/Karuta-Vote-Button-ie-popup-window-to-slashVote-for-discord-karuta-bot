# PageForge Lite: A Trace-Driven Study of Buffer Replacement Policies and Index Structures

**Authors:** [Student Name 1], [Student Name 2], [Student Name 3], [Student Name 4 (if any)]  
**Affiliation:** FCSE, GIK Institute, Topi, Pakistan (`email@giki.edu.pk`)  
**Course:** Advanced DBMS, supervised by Ahsan Shah  
**Date:** December 2026

---

## Abstract

A database management system keeps its pages on disk and caches a small working set in memory, so both the page-replacement policy and the index structure determine how often disk reads occur. We built a trace-driven simulator in C++17 that implements four replacement policies—least recently used (LRU), Clock, LRU-2, and Adaptive Replacement Cache (ARC)—behind a single interface, along with an extendible hash index and a B+tree whose buckets and nodes are stored as pages. Every index operation emits a stream of page reads and writes into the buffer pool, letting us run 48 experiments across 32 and 128 frames on skewed-read, scan-heavy, mixed, and indexed workloads. On raw buffer traces, LRU-2 achieves the highest hit ratio on skewed reads (0.7606 at 128 frames) and mixed accesses (0.5222), while both LRU-2 and ARC prevent scan pollution (0.3880 vs. 0.3400 for LRU and Clock). On indexed workloads, ARC wins every run (0.7721 on hash point lookups and 0.7758 on B+tree point lookups at 128 frames), while extendible hashing needs 2.00 page accesses per lookup versus 6.00 for the B+tree. We recommend ARC with extendible hashing for point lookups (128 frames), ARC with B+tree for analytics range scans (128 frames), and ARC or Clock with hashing for the 32-frame edge device depending on memory budget.

*Index Terms—buffer pool, page replacement, LRU-K, ARC, extendible hashing, B+tree, trace-driven simulation*

---

## I. Introduction

Database systems store data on disk but operate on pages in memory. The buffer pool sits between the two and hides disk latency. Two design choices shape how well it works: which page the pool evicts when it is full, and how the index organizes data so that queries touch the right pages. These two choices interact directly. A B+tree hits its root and upper internal levels on every lookup, which keeps them hot in memory, while a long range scan touches many leaf pages once and can push hotter pages out of the pool.

**Problem.** We need to choose a buffer replacement policy and an index structure for three clients with conflicting needs: an edge device with very little memory (32 frames), a fast-lookup application that wants the highest hit ratio on skewed point reads (128 frames), and an analytics user whose range scans and long sequential scans must not flush hot pages out of memory (128 frames).

**Contributions.** This report covers four things:
- A C++17 simulator that runs LRU, Clock, LRU-2, and ARC behind one policy interface.
- An extendible hash index and a B+tree whose buckets and nodes are individual pages, producing page-access streams for the buffer pool.
- A 48-run study across three buffer traces and three index workloads at 32 and 128 frames.
- A policy and index recommendation for each client with its memory and CPU cost. Our strongest finding is that this history-forgetting version of LRU-2 locks up on phase-shifting index workloads (0.5360 vs. 0.7758 for ARC on B+tree point lookups at 128 frames), whereas ARC stays robust across both raw traces and index runs.

The rest of the report is organized as follows. Section II summarizes related work, Section III describes the simulator design, Section IV outlines the experimental setup, Section V presents the results, Section VI explains why each policy wins or loses and gives our recommendations, Section VII notes limitations, and Section VIII concludes.

---

## II. Background and Related Work

### A. Buffer Management

A buffer pool holds a fixed number of page frames. If a requested page is already in the pool, it is a hit; otherwise it is a miss and loaded from disk. When the pool is full, one page is evicted, and if it was modified (dirty), it must be written back [1]. Real DBMS buffer pools also track a pin count so pages currently in use by a thread cannot be evicted. We leave pinning out here because the simulator is single-threaded and each access finishes before the next one begins.

### B. Replacement Policies

LRU evicts the page that has gone unused the longest. Clock approximates LRU using one reference bit per frame and a rotating hand [2]. LRU-K ranks pages by the time of their *K*-th most recent access so that one-time sequential scans do not easily displace repeatedly accessed pages [3]. 2Q [4] and ARC [5] separate pages seen once from pages seen more than once, and ARC uses two ghost lists to tune the balance between recency and frequency automatically. Earlier work by Chou and DeWitt [6] also showed that naive policies like LRU perform poorly on repeated sequential scans compared to scan-aware strategies such as DBMIN, which motivate testing our policies under `scan_pollution.trace`.

### C. Indexing

Extendible hashing uses a directory of bucket pointers that doubles when needed and splits only the overflowing bucket [7]. A B+tree keeps all keys in linked leaf pages and stores routing keys in internal nodes to support ordered range queries [8], [9]. A hash lookup only reads the directory and one bucket (2 page accesses), whereas a B+tree lookup descends from root to leaf (*h* page accesses), though linked leaves let the B+tree answer range queries that hashing cannot.

### D. Trace-Driven Evaluation and Workloads

Replacement policies are commonly tested on synthetic or recorded access traces. Skewed popularity is modeled with a Zipf distribution [11], where a few hot pages get most requests, while the working-set model [10] explains why caching that small hot set captures most hits. In our workloads, `zipf_reads`, the non-scan portion of `mixed`, and the skewed lookups in `idx_point`/`idx_range` follow Zipf skew, while the 30-page hot set in `scan_pollution` is a uniform working set repeated across rounds.

---

## III. Design of the Simulator

### A. Simulation Model and Assumptions

Pages are represented by integer IDs without payload data. The pool tracks only residency and a dirty bit per resident page. A `W` access marks the page dirty on a hit or on load after a miss. Evicting a dirty page increments the write-back counter and clears its dirty flag. Pages still in the pool at the end of a trace are not flushed. Disk latency, CPU timing, concurrency, and page pinning are not modeled. We also assume comment lines (`#`) and blank lines are skipped, and that `idx_point` and `idx_range` keys are non-negative integers so low-bit masking matches `hash(k) = k`.

### B. Buffer Pool Manager

Every policy shares the same access loop: on a hit, increment `hits`, call `RecordAccess(p)`, and mark dirty if `op == 'W'`. On a miss, increment `misses`; if the pool is full, call `Evict()`, increment `evictions` (and `writebacks` if the victim was dirty), remove the victim, and then load `p` with `RecordAccess(p)`. The shared interface (`ReplacementPolicy`) defines `RecordAccess(PageId)`, `Evict()`, `Remove(PageId)`, and `Size()`. For ARC, we added a small helper hook (`SetPendingPage`) called right before `Evict()` on a miss so ARC can check whether the incoming page is in `B1` or `B2` and update `p` before selecting the victim, leaving the other three policies untouched.

### C. Replacement Policies

Table II summarizes the four policies and our concrete data structures.

**Table II. Cost and implementation of the four policies.**

| Policy | Time per access | Extra memory | Data structures used |
| --- | --- | --- | --- |
| LRU | O(1) | List links + hash entry | `std::list` + `std::unordered_map` |
| Clock | O(1) amortized | 1 ref bit per frame + map | `std::vector<Frame>` ring + `hand_` + `std::unordered_map` |
| LRU-2 | O(1) access, O(N) evict | Timestamps + count per page | `std::unordered_map<PageId, History>` |
| ARC | O(1) | Up to 2N page IDs across lists | Four `std::list`s (`T1, T2, B1, B2`) + `std::unordered_map` |

Tie-breaks and exact rules:
- **LRU:** `std::list` keeps MRU at the front and LRU at the back; evicts `back()`.
- **Clock:** Free frames are filled in order `0, 1, ..., N-1`. Hand starts at 0. On eviction, the hand clears `ref = 1` bits and advances until finding `ref = 0`; the new page takes that slot with `ref = 1` and the hand advances to `(slot + 1) % N`.
- **LRU-2:** Time is the 0-based access counter. Pages with fewer than 2 accesses are evicted first, breaking ties by earliest first access (`first_time`). Otherwise we evict the page with the oldest second-most-recent access (`second_last_time`). History is erased on eviction.
- **ARC:** Starts with `p = 0.0` (stored as `double`). On a hit in `T1` or `T2`, the page moves to MRU of `T2`. On a ghost hit in `B1`, `p = min(c, p + max(|B2|/|B1|, 1))`; on a ghost hit in `B2`, `p = max(0, p - max(|B1|/|B2|, 1))`. If `|T1| == c` and `B1` is empty on a Case IV miss, the LRU of `T1` is evicted and dropped rather than added to `B1`.

### D. Extendible Hash Index

The directory lives on page 0 (`global_depth = 1`), and the initial buckets live on pages 1 and 2 (`local_depth = 1`). Each bucket holds at most 4 keys, indexed by the low `global_depth` bits of `key`. On a full-bucket insert, if `local_depth == global_depth`, the directory doubles and `global_depth` increments. A new bucket takes the next page ID, keys with bit `local_depth` set move to it, matching directory entries are updated, and the split logs `W old_bucket`, `W new_bucket`, and `W directory` before retrying from `0 R`.

Worked example from `idx_tiny_hash.ops`: inserting 4 (`00100₂`), 8 (`01000₂`), 12 (`01100₂`), and 16 (`10000₂`) fills bucket 1 (all have bit 0 = 0). Inserting 20 (`10100₂`) overflows bucket 1 while `global_depth = 1` and `local_depth = 1`. The directory doubles to depth 2 (`doublings = 1`), creating bucket 3 (`local_depth = 2`), and writes `1 W, 3 W, 0 W`. Because all four existing keys also have bit 1 = 0, none move out of bucket 1. Retrying `I 20` (`0 R`) overflows bucket 1 a second time: the directory doubles to depth 3 (`doublings = 2`), creating bucket 4 (`local_depth = 3`), moving keys 4 and 12 (bit 2 = 1) to bucket 4 while 8 and 16 (bit 2 = 0) remain in bucket 1, and writing `1 W, 4 W, 0 W`. The final retry reads `0 R` and inserts 20 into bucket 4 (`4 W`). After the remaining ops (`I 1, I 3, G 12, G 5, D 8, G 8`), the final structure matches `hash,3,4,2,2,1,30` and all 30 accesses match the expected dump line for line.

### E. B+tree Index

Each node holds at most 4 keys. The initial root is an empty leaf on page 1. A leaf with 5 keys splits into 3 (left) and 2 (right), copying the right leaf's first key up as the separator and logging `W new_leaf`. An internal node with 5 keys keeps 2 keys (3 children) on the left, pushes key index 2 up, and gives the last 2 keys (3 children) to a new right node, logging `W new_node`. A root split adds a new root with 1 key and increases the height by 1 (`W new_root`). Delete removes the key from the leaf lazily without borrowing or merging. On the large workloads (`idx_point.ops` and `idx_range.ops`), inserting 2,000 keys grows the tree to **height 6** with **936 nodes**.

### F. Coupling Indexes to the Buffer Pool

Each index operation produces a sequence of `(page_id, R|W)` accesses sent through `BufferPool`. A hash lookup always emits 2 accesses (`A_hash = 2`: directory then bucket). A B+tree lookup emits `h` accesses (`A_B+tree = h`: one read per level from root to leaf). With the directory page (hash) or root and upper levels (B+tree) cached in the buffer pool, the effective number of misses per lookup is lower than the raw access count.

---

## IV. Experimental Setup

### A. Workloads

Table III lists the eight supplied files.

**Table III. Workloads used in the experiments.**

| File | Accesses / ops | Distinct pages | Models |
| --- | ---: | ---: | --- |
| `tiny.trace` | 24 | 7 | Hand-check validation (4 writes) |
| `zipf_reads.trace` | 5,000 | 459 | Skewed point reads (e.g., page 306 hit 750×) |
| `scan_pollution.trace` | 2,500 | 330 | 5 rounds of 200 reads on 30 hot pages + 300-page scan |
| `mixed.trace` | 5,500 | 857 | 25 rounds of 160 skewed accesses (383 writes) + 60-page scan |
| `idx_tiny_hash.ops` | 11 | 5 | Hash split & doubling check |
| `idx_tiny_btree.ops` | 21 | 9 | B+tree split, range scan & delete check |
| `idx_point.ops` | 6,000 | 711 (hash) / 936 (B+tree) | 2,000 inserts + 4,000 skewed lookups (90% hit) |
| `idx_range.ops` | 4,020 | 936 (B+tree) | 2,000 inserts + 20 rounds of (100 lookups + 1 range scan) |

Why these workloads separate the policies: `zipf_reads` tests whether a policy keeps hot pages without scan noise; `scan_pollution` directly punishes recency-only policies (LRU, Clock) with a 300-page sequential scan that exceeds both pool sizes; `mixed` adds dirty write-backs (383 writes) and shorter 60-page scans; `idx_point` compares hash vs. B+tree under a phase shift (bulk inserts followed by skewed lookups); and `idx_range` tests how periodic leaf-linked range scans affect hot tree nodes.

### B. Metrics and Run Matrix

We measure `hit_ratio = H / (H + M)` and `write_back_rate = W / (H + M)`, plus index structure metrics (`global_depth`, `buckets`, `splits`, `doublings` for hash; `height`, `nodes`, `leaf_splits`, `internal_splits`, `range_keys` for B+tree). We ran all 48 combinations: 4 policies × 2 frame counts (32 and 128) × 6 workload/index pairs (`zipf_reads`, `scan_pollution`, `mixed`, `idx_point` hash, `idx_point` B+tree, `idx_range` B+tree). We use 32 frames to represent a memory-constrained edge device and 128 frames for the fast-lookup and analytics servers.

### C. Implementation, Validation, and Reproducibility

The simulator is written in C++17 using only the STL (with GoogleTest cases in `tests/test_pageforge.cpp` and a `CMakeLists.txt` build). We compiled with `g++ 12.2.0` (`-std=c++17 -O2 -Wall -Wextra -Wpedantic`) with zero warnings and also built and ran the tiny validation traces with `-fsanitize=address,undefined` with zero sanitizer errors. Notice that `cmake` was not installed in the container environment used to run the experiments, so the bundled `Makefile` produced the binaries; `CMakeLists.txt` is included for standard CMake builds with GoogleTest. All 48 experiments are scripted by `scripts/run_all.sh`, and Appendix A is generated directly from `results/results.csv` by `scripts/generate_appendix_table.py`. Exact commands are in Appendix B.

---

## V. Results

### A. Validation on the Tiny Traces

Table IV compares our simulator output against the expected values on `tiny.trace` with 3 frames. All four policies match exactly.

**Table IV. Validation on `tiny.trace`, 3 frames (H/M/E/WB).**

| Policy | Expected | Ours | Match |
| --- | --- | --- | --- |
| LRU | 4/20/17/4 (0.1667) | 4/20/17/4 (0.1667) | Exact |
| Clock | 3/21/18/4 (0.1250) | 3/21/18/4 (0.1250) | Exact |
| LRU-2 | 9/15/12/3 (0.3750) | 9/15/12/3 (0.3750) | Exact |
| ARC | 6/18/15/4 (0.2500) | 6/18/15/4 (0.2500) | Exact |

Both tiny index dumps also match `expected/idx_tiny_hash_page_accesses.txt` (`hash,3,4,2,2,1,30`) and `expected/idx_tiny_btree_page_accesses.txt` (`btree,3,9,5,1,1,8,56`) line by line with zero diffs.

### B. Buffer Pool Results

Table V and Fig. 2 summarize the hit ratios on the three buffer traces.

**Table V. Hit ratio by policy and buffer trace (best in bold).**

| Trace | Frames | LRU | Clock | LRU-2 | ARC |
| --- | ---: | ---: | ---: | ---: | ---: |
| `zipf_reads` | 32 | 0.4700 | 0.4498 | **0.5718** | 0.5542 |
| `zipf_reads` | 128 | 0.7232 | 0.7130 | **0.7606** | 0.7410 |
| `scan_pollution` | 32 | 0.3400 | 0.3400 | **0.3880** | **0.3880** |
| `scan_pollution` | 128 | 0.3400 | 0.3400 | **0.3880** | **0.3880** |
| `mixed` | 32 | 0.3111 | 0.3024 | **0.4140** | 0.3955 |
| `mixed` | 128 | 0.4500 | 0.4353 | **0.5222** | 0.5040 |

![Fig. 2. Buffer pool hit ratio by policy at 128 frames.](figures/fig2_buffer_128.svg)

*Fig. 2. Hit ratio by policy at 128 frames on the three buffer pool traces.*

On `zipf_reads`, LRU-2 leads by 1.76 percentage points over ARC at 32 frames (0.5718 vs. 0.5542) and by 1.96 points at 128 frames (0.7606 vs. 0.7410), and beats LRU by 10.18 points at 32 frames. On `mixed`, LRU-2 again wins at both sizes (0.4140 at 32 frames, 0.5222 at 128 frames), and also cuts dirty write-backs dramatically—from 326 (LRU) down to 162 at 32 frames, and from 205 down to 88 at 128 frames. On `scan_pollution`, both LRU-2 and ARC hit 0.3880 (970 hits, 1,530 misses) at **both** 32 and 128 frames, beating LRU and Clock (0.3400, 850 hits) by 4.80 percentage points. Moving from 32 to 128 frames gives no gain on `scan_pollution` because the 30 hot pages already fit in 32 frames and the 300-page scan is larger than 128 frames.

### C. Index Structure

Table VI shows the structure of both indexes after `idx_point.ops`.

**Table VI. Index structure after `idx_point.ops` (2,000 inserts, 4,000 lookups).**

| Index | Measure | Value |
| --- | --- | ---: |
| Extendible hash | global depth | 12 |
| Extendible hash | buckets | 710 |
| Extendible hash | splits / doublings | 708 / 11 |
| Extendible hash | page accesses per lookup | 2.00 |
| B+tree | height | 6 |
| B+tree | nodes | 936 |
| B+tree | leaf / internal splits | 681 / 249 |
| B+tree | page accesses per lookup | 6.00 |

Both indexes find 3,620 of the 4,000 lookups (matching the ~90% existing-key mix). Measuring the insert and lookup phases separately confirms Eq. (3) exactly: hash lookups emit 8,000 accesses across 4,000 gets (`2.00` per lookup), and B+tree lookups emit 24,000 accesses (`6.00` per lookup). The hash directory grew to `2^12 = 4,096` entries for only 710 buckets—about 5.8× more directory entries than buckets—because `hash(k) = k` with no mixing causes low-bit clusters to split repeatedly.

On `idx_range.ops`, the 2,000 inserts build the exact same height-6, 936-node B+tree. The 20 range scans return 4,112 keys (~205.6 keys per scan) and add 1,546 accesses (~77.3 page accesses per scan), bringing total accesses to 26,205.

### D. Indexes Through the Buffer Pool

Table VII lists hit ratios for all index runs, Fig. 3 compares hash and B+tree on `idx_point` at 128 frames, and Fig. 4 shows the effect of range scans and pool size on the B+tree.

**Table VII. Hit ratio of index workloads (best in bold).**

| Index / workload | Frames | LRU | Clock | LRU-2 | ARC |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hash, `idx_point` | 32 | 0.6594 | 0.6551 | 0.6336 | **0.6797** |
| Hash, `idx_point` | 128 | 0.7618 | 0.7595 | 0.7042 | **0.7721** |
| B+tree, `idx_point` | 32 | 0.4926 | 0.4733 | 0.4157 | **0.5729** |
| B+tree, `idx_point` | 128 | 0.7420 | 0.7319 | 0.5360 | **0.7758** |
| B+tree, `idx_range` | 32 | 0.4654 | 0.4490 | 0.4008 | **0.5384** |
| B+tree, `idx_range` | 128 | 0.6843 | 0.6726 | 0.5273 | **0.7291** |

![Fig. 3. Hash vs B+tree on idx_point at 128 frames.](figures/fig3_index_point_128.svg)

*Fig. 3. Hash against B+tree on `idx_point.ops` at 128 frames.*

![Fig. 4. B+tree on idx_range at 32 and 128 frames.](figures/fig4_btree_range.svg)

*Fig. 4. B+tree on `idx_range.ops`: effect of range scans and buffer pool size.*

ARC wins **every** indexed workload at both 32 and 128 frames. On `idx_point` at 128 frames, ARC reaches 0.7758 on B+tree and 0.7721 on hash—though note the B+tree still generates 2.47× more total page accesses (36,659 vs. 14,832), so in absolute misses the hash index has far fewer (3,380 misses vs. 8,218 misses!). On `idx_point/btree`, the root page (414) is accessed 5,121 times and upper internal pages like 109 (1,915×) and 413 (1,609×) remain very hot. Adding periodic range scans (`idx_range`) lowers B+tree hit ratio across every policy (e.g., ARC drops from 0.7758 to 0.7291 at 128 frames, and from 0.5729 to 0.5384 at 32 frames) because each ~77-page leaf scan brings in cold pages once.

---

## VI. Discussion and Recommendations

### A. Why Each Policy Wins or Loses

**LRU and Clock.** Both lose on `scan_pollution` because they order pages purely by recency. In every one of the 5 scan rounds, the 300-page sequential scan evicts **all 30 hot pages** (150 hot-page evictions total across the 5 rounds, at both 32 and 128 frames). Each new round then suffers 30 reload misses instead of hitting memory, which costs 120 extra misses (0.3400 vs. 0.3880). On `zipf_reads`, `mixed`, and `idx_point`, Clock trails LRU slightly (usually 0.2–1.9 percentage points) because a single reference bit cannot distinguish pages accessed once from pages accessed frequently between clock sweeps.

**LRU-2.** On `scan_pollution`, LRU-2 evicts **0 hot pages** during all 5 scan rounds: once the 30 hot pages get a second access, every scan page enters with `access_count == 1` and is evicted immediately on the next miss. The same property helps on static skewed traces (`zipf_reads` and `mixed`), where the hot set is present from the start, letting LRU-2 lock those pages in memory and beat ARC. However, LRU-2 **disagrees with textbook expectations on the index workloads**, finishing dead last on every `idx_point` and `idx_range` run (e.g., 0.5360 vs. 0.7758 for ARC on B+tree at 128 frames). Because our implementation drops history upon eviction, once the pool fills with 2-access pages during the insert phase, it **locks out newly created hot pages**: at 128 frames on `idx_point/btree`, 16,869 of 16,881 evictions (99.93%) were 1-access pages and only 12 were warm pages. Late-created upper-level pages such as page 752 (accessed 1,063 times) and page 588 (accessed 653 times) suffered a **100% miss rate**. In memory and CPU cost, LRU-2 also scans all `N` entries on eviction (`O(N)` in our implementation) and stores timestamps per resident page.

**ARC.** ARC avoids both failures. On `scan_pollution`, all 30 hot pages stay promoted in `T2` while the 300-page scan cycles through `T1` and `B1`, so `p` stays at 0.0 and **0 hot pages are evicted** across all 5 rounds. On `idx_point/btree` at 128 frames, ghost hits actually move `p` (1,866 `B1` hits, 489 `B2` hits, peak `p = 27.22`), allowing late-created internal pages to graduate into `T2` instead of being starved. Ghost lists cost up to `2N` extra page IDs of metadata memory, but operations stay `O(1)` per access.

### B. Hash Against B+tree

After `idx_point.ops`, the hash index takes 711 pages total (1 directory + 710 buckets) and 14,832 total accesses (3,380 misses with ARC at 128 frames), while the B+tree takes 936 pages and 36,659 total accesses (8,218 misses with ARC at 128 frames). For point lookups alone, extendible hashing wins decisively in real I/O work—2.00 accesses per lookup vs. 6.00—because the single directory page (page 0, hit 7,416 times) stays pinned in memory by every policy. The B+tree is larger, splits more frequently (930 total splits vs. 708), and pays height traversal on every lookup, but only the B+tree can answer `idx_range.ops` because its keys are ordered and leaves are linked. Hash indexing has no key ordering, so range scans would require reading all 710 buckets.

### C. Recommendation for Each Client

Table VIII summarizes our recommendation for each client.

**Table VIII. Recommended policy and index per client.**

| Client | Frames | Policy | Index | Key evidence |
| --- | ---: | --- | --- | --- |
| Edge device | 32 | Clock (or ARC if metadata fits) | Extendible hash | Clock: 0.6551 hit ratio, 1 bit/frame; ARC: 0.6797 (+2.46 pts) |
| Fast-lookup app | 128 | ARC | Extendible hash | 0.7721 hit ratio, only 3,380 misses (vs. 8,218 on B+tree) |
| Analytics user | 128 | ARC | B+tree | 0.7291 on `idx_range`, 0.3880 on `scan_pollution`, 0 hot evictions |

- **Edge device (32 frames):** Use **extendible hash** to minimize total page accesses (2.00 vs. 6.00 per lookup). With tight RAM, **Clock** is the safest minimal-overhead pick (0.6551 on `idx_point/hash`, 1 bit per frame, `O(1)` amortized). If 64 ghost page IDs fit comfortably in metadata RAM, **ARC** raises `idx_point/hash` to 0.6797 and protects against scans (`0.3880` on `scan_pollution`) at `O(1)` time per access.
- **Fast-lookup app (128 frames):** Use **ARC + extendible hash**. On `idx_point/hash`, ARC achieves 0.7721 (3,380 misses vs. 3,533 for LRU and 4,387 for LRU-2). Even though ARC hits 0.7758 on B+tree, hash saves 4,838 misses on the exact same 4,000 lookups. Metadata cost is up to 256 ghost page IDs and `O(1)` work per access. (If the workload were purely static skewed reads with zero phase shift, LRU-2 edged ARC by 1.96 points on `zipf_reads`.)
- **Analytics user (128 frames):** Use **ARC + B+tree**. Only the B+tree can answer range scans without scanning every bucket, and ARC handles both `scan_pollution` (0.3880, 0 hot pages evicted) and `idx_range` (0.7291 vs. 0.6843 for LRU and 0.5273 for LRU-2). It costs up to 256 ghost page IDs in memory and `O(1)` time per access.

---

## VII. Threats to Validity and Limitations

The simulator ignores disk latency, seek time, sequential prefetching, and CPU cost, so higher hit ratio does not translate one-to-one into lower runtime. The traces are synthetic and short (2,500–5,500 buffer accesses), and each page holds at most 4 keys—far below real 4–16 KB pages with hundreds of keys, which would give a much flatter B+tree (height 2–3 instead of 6) and a smaller hash directory. The simulator is single-threaded with no page pinning, and deletes are lazy without merging.

One limitation specific to our implementation is **history eviction in LRU-2**: dropping access history when a page leaves memory causes the lockout seen on `idx_point/btree` (pages 752 and 588 missed 100% of the time). Keeping an out-of-pool history table as in O'Neil et al. [3] or a correlated reference period could reverse LRU-2's loss on phase-shifting index traces and change how closely it competes with ARC.

---

## VIII. Conclusion and Future Work

We built and validated a C++17 buffer pool and index simulator supporting LRU, Clock, LRU-2, ARC, extendible hashing, and B+trees, matching all tiny trace and dump baselines exactly. Across 48 runs, ARC is the most consistent policy overall, winning every indexed workload (up to 0.7758 on `idx_point/btree` and 0.7291 on `idx_range` at 128 frames) and matching the optimal 0.3880 on `scan_pollution`, while LRU-2 wins static raw traces (`0.7606` on `zipf_reads`) but suffers from lockout after index bulk inserts (`0.5360`). We recommend ARC with extendible hashing for fast lookups, ARC with B+tree for analytics, and Clock (or ARC) with hashing for the 32-frame edge device. Future work includes adding out-of-pool history to LRU-2, increasing node fan-out to realistic page sizes, and measuring wall-clock latency with a real disk or SSD backend.

---

## Author Contributions

*Replace placeholders before submitting to match your actual team's real Git history and viva prep:*
- [Student Name 1]: Part 1 — simulator core, trace reader, and LRU.
- [Student Name 2]: Part 2 — Clock, LRU-2, and ARC.
- [Student Name 3]: Part 3 — extendible hash index.
- [Student Name 4]: Part 4 — B+tree index. All members: experiments and report.

## Acknowledgment

The authors thank Ahsan Shah for the project design and supplied traces.

---

## References

[1] W. Effelsberg and T. Härder, "Principles of database buffer management," *ACM Trans. Database Syst.*, vol. 9, no. 4, pp. 560–595, 1984.  
[2] F. J. Corbató, "A paging experiment with the Multics system," in *In Honor of Philip M. Morse*, MIT Press, 1969, pp. 217–228.  
[3] E. J. O'Neil, P. E. O'Neil, and G. Weikum, "The LRU-K page replacement algorithm for database disk buffering," in *Proc. ACM SIGMOD*, 1993, pp. 297–306.  
[4] T. Johnson and D. Shasha, "2Q: A low overhead high performance buffer management replacement algorithm," in *Proc. VLDB*, 1994, pp. 439–450.  
[5] N. Megiddo and D. S. Modha, "ARC: A self-tuning, low overhead replacement cache," in *Proc. USENIX FAST*, 2003, pp. 115–130.  
[6] H.-T. Chou and D. J. DeWitt, "An evaluation of buffer management strategies for relational database systems," in *Proc. VLDB*, 1985, pp. 127–141.  
[7] R. Fagin, J. Nievergelt, N. Pippenger, and H. R. Strong, "Extendible hashing—a fast access method for dynamic files," *ACM Trans. Database Syst.*, vol. 4, no. 3, pp. 315–344, 1979.  
[8] R. Bayer and E. McCreight, "Organization and maintenance of large ordered indexes," *Acta Informatica*, vol. 1, no. 3, pp. 173–189, 1972.  
[9] D. Comer, "The ubiquitous B-tree," *ACM Comput. Surv.*, vol. 11, no. 2, pp. 121–137, 1979.  
[10] P. J. Denning, "The working set model for program behavior," *Commun. ACM*, vol. 11, no. 5, pp. 323–333, 1968.  
[11] G. K. Zipf, *Human Behavior and the Principle of Least Effort*. Addison-Wesley, 1949.

---

## Appendix A. Complete Results of the 48 Runs

Generated directly from `results/results.csv` by `scripts/generate_appendix_table.py`. Each cell shows `H / M / WB (hit ratio)`.

| Workload / index | Frames | LRU | Clock | LRU-2 | ARC |
| --- | ---: | --- | --- | --- | --- |
| `zipf_reads` | 32 | 2350/2650/0 (0.4700) | 2249/2751/0 (0.4498) | 2859/2141/0 (0.5718) | 2771/2229/0 (0.5542) |
| `zipf_reads` | 128 | 3616/1384/0 (0.7232) | 3565/1435/0 (0.7130) | 3803/1197/0 (0.7606) | 3705/1295/0 (0.7410) |
| `scan_pollution` | 32 | 850/1650/0 (0.3400) | 850/1650/0 (0.3400) | 970/1530/0 (0.3880) | 970/1530/0 (0.3880) |
| `scan_pollution` | 128 | 850/1650/0 (0.3400) | 850/1650/0 (0.3400) | 970/1530/0 (0.3880) | 970/1530/0 (0.3880) |
| `mixed` | 32 | 1711/3789/326 (0.3111) | 1663/3837/331 (0.3024) | 2277/3223/162 (0.4140) | 2175/3325/208 (0.3955) |
| `mixed` | 128 | 2475/3025/205 (0.4500) | 2394/3106/251 (0.4353) | 2872/2628/88 (0.5222) | 2772/2728/173 (0.5040) |
| `idx_point, hash` | 32 | 9780/5052/2347 (0.6594) | 9717/5115/2347 (0.6551) | 9398/5434/2653 (0.6336) | 10082/4750/2342 (0.6797) |
| `idx_point, hash` | 128 | 11299/3533/1753 (0.7618) | 11265/3567/1753 (0.7595) | 10445/4387/1883 (0.7042) | 11452/3380/1734 (0.7721) |
| `idx_point, B+tree` | 32 | 18057/18602/3541 (0.4926) | 17351/19308/3550 (0.4733) | 15240/21419/3316 (0.4157) | 21002/15657/3487 (0.5729) |
| `idx_point, B+tree` | 128 | 27202/9457/2769 (0.7420) | 26831/9828/2797 (0.7319) | 19650/17009/2437 (0.5360) | 28441/8218/2700 (0.7758) |
| `idx_range, B+tree` | 32 | 12196/14009/3542 (0.4654) | 11766/14439/3551 (0.4490) | 10503/15702/3316 (0.4008) | 14109/12096/3487 (0.5384) |
| `idx_range, B+tree` | 128 | 17933/8272/2771 (0.6843) | 17626/8579/2801 (0.6726) | 13819/12386/2435 (0.5273) | 19106/7099/2702 (0.7291) |

---

## Appendix B. Reproducing the Results

Standard CMake build (with GoogleTest and AddressSanitizer):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DENABLE_ASAN=ON && cmake --build build
ctest --test-dir build --output-on-failure
```

Fallback Make build (verified on `g++ 12.2.0`):

```bash
make && make asan
./build/sim_asan traces/tiny.trace 3 lru
./build/index_sim_asan traces/idx_tiny_hash.ops hash 3 lru --dump
./build/index_sim_asan traces/idx_tiny_btree.ops btree 3 lru --dump
./scripts/run_all.sh
python3 scripts/generate_figures.py
python3 scripts/generate_appendix_table.py
```

*Repository URL:* `[fill in your GitHub repository URL after pushing]`  
*Commit hash:* `[fill in with git rev-parse --short HEAD]`
