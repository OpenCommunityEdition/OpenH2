# M0 network allocator comparison

**Keep selection open.** Kirk's page allocator is the stronger candidate
for mixed 1 MiB traffic. GuvenHuso's Step 8 first-fit heap is the stronger
candidate for small reservations and short searches. Neither has yet
demonstrated both the capacity and interface behaviour needed for a
single replacement. Keep both out of the game while resolving the
[remaining checks](#selection-checks).

| Question | Finding on both desktops |
| --- | --- |
| Can either handle the large-heap search and replication cases? | Both accepted every request. Step 8 completed more operations per second in each. |
| Which handles many concurrent sizes faster? | On the 1 MiB mixed trace both completed all 4,096 requests. Kirk's throughput was 2.82× Step 8 on Windows and 2.16× on Linux. Its release path took longer, including both size queries. |
| What happens under pressure? | On the 64 KiB mixed trace Kirk rejected 2,050 requests and Step 8 rejected 30. In the large fragmented trace Kirk rejected 258 and Step 8 rejected 224. These are synthetic pressure tests. No retail failure rate has been established. |
| Does capacity recover? | Both returned to the initial maximum request after exhaustion and partial search cleanup. All completed replays ended with zero live blocks and zero requested bytes. |

## How to read the results

The [network memory owner](../versions/02.09.27.09809/source/networking/network_memory.cpp#L223-L239)
uses 64 KiB for campaign and 1 MiB otherwise. It creates a single-threaded
fixed heap over a caller-owned buffer. [Accounting](../versions/02.09.27.09809/source/networking/network_memory.cpp#L844-L934)
queries size once per successful allocation and twice before release.
The benchmark includes those queries. It maintains a live count and
requested byte total. Game statistics, rendering and online services
are outside the timed runs.

| Seeded or fixed workload | Sequence per replay | Capacity checkpoint |
| --- | --- | --- |
| Search | 256 cycles of the [seeker's three allocations](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L373-L380) and [cancellation](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L536-L551). Two 50 × 524-byte arrays plus [150](../versions/02.09.27.09809/source/networking/network_configuration.cpp#L190) × [8-byte identifiers](../versions/02.09.27.09809/source/networking/transport/transport_security.h#L17-L20). | After the first three attempts. The small heap is a stress case. Matchmaking uses the large heap. |
| Replication | 512 rounds with four pairs of [motion and prediction](../versions/02.09.27.09809/source/networking/replication/replication_control_view.cpp#L292-L335) requests, 52 and 64 bytes. | Eight blocks live. |
| Mixed | 4,096 requests of 1–1,500 bytes. Seed `0x9809` selects sizes and replacements across 64 or 512 slots. Release the previous occupant before replacement. | Before final cleanup. |
| Holes | Fill three quarters of the nominal capacity with 1,024-byte requests, release alternating blocks and try 1,536 bytes in their place. | Before refilling holes. |

Record sizes came from Clang's Windows x86 layout dump of the sep27
callers with Step 8's port includes and its replacement physics excluded.
Both targets replay those same sizes. The request sequences are synthetic.
Actual campaign and multiplayer distributions remain unmeasured.

The [benchmark](../port/benchmarks/network_heap/README.md) alternates
candidate order over six trials. Each trial checks payload bytes,
four-byte alignment, sizes and live pointers, then replays capacity
separately so compaction cannot bias the timings. Eight fresh heaps
measure latency and another eight measure throughput per case and trial.
The CSV reports the median of the six trial results. Timing uses
QueryPerformanceCounter on Windows and CLOCK_MONOTONIC on Linux.
Do not compare absolute speeds across hosts.

Throughput counts successful allocations plus releases per second.
Elapsed time includes failed attempts, loop overhead, heap creation
and teardown. Latencies cover successful operations including size
queries, with clock overhead. Read failure counts alongside rates.
Different failure rates mean different amounts of successful work.

## Capacity and memory

[Hosted run 51878025536](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51878025536)
at `880927c` used Clang 20.1.8 on Windows Server 2025 and Clang 18.1.3
on Ubuntu 24.04, with `-O2 -msse2`. Each pair shared one runner and
compiler configuration. Both jobs verified 32-bit x86 images. All
capacity columns agreed between platforms. Values are bytes, except
request counts.

| Heap | Case | Candidate | Failed / attempted | Peak live | Outside | Peak total | Largest request |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 64 KiB | Search | Kirk | 256 / 768 | 27400 | 148 | 65684 | 16384 |
| 64 KiB | Search | Step 8 | 0 / 768 | 53600 | 16 | 65552 | 11824 |
| 64 KiB | Replication | Kirk | 0 / 4096 | 464 | 676 | 66212 | 32768 |
| 64 KiB | Replication | Step 8 | 0 / 4096 | 464 | 16 | 65552 | 64848 |
| 64 KiB | Mixed | Kirk | 2050 / 4096 | 35870 | 2672 | 68208 | 2048 |
| 64 KiB | Mixed | Step 8 | 30 / 4096 | 55333 | 16 | 65552 | 10960 |
| 64 KiB | Holes | Kirk | 18 / 72 | 49152 | 512 | 66048 | 12288 |
| 64 KiB | Holes | Step 8 | 14 / 72 | 49152 | 16 | 65552 | 15568 |
| 1 MiB | Search | Kirk | 0 / 768 | 53600 | 152 | 1048728 | 970752 |
| 1 MiB | Search | Step 8 | 0 / 768 | 53600 | 16 | 1048592 | 994864 |
| 1 MiB | Replication | Kirk | 0 / 4096 | 464 | 676 | 1049252 | 1036288 |
| 1 MiB | Replication | Step 8 | 0 / 4096 | 464 | 16 | 1048592 | 1047888 |
| 1 MiB | Mixed | Kirk | 0 / 4096 | 404170 | 19236 | 1067812 | 290816 |
| 1 MiB | Mixed | Step 8 | 0 / 4096 | 404170 | 16 | 1048592 | 583440 |
| 1 MiB | Holes | Kirk | 258 / 1152 | 786432 | 7232 | 1055808 | 258048 |
| 1 MiB | Holes | Step 8 | 224 / 1152 | 786432 | 16 | 1048592 | 249808 |

- **Peak live** counts requested bytes. **Peak total** counts the entire
  reserved arena plus maximum allocator storage outside it. Both include
  the 16-byte heap object in the outside column. Kirk also needs a 52-byte
  holder, a four-byte shared lock and each live or cached span's 28-byte
  header plus four bytes per slot. These are allocator storage sizes.
  Host malloc overhead, executable tables, stack and test buffers are
  excluded. Process RSS was not measured.
- **Largest request** is the largest usable payload at the checkpoint.
  A separate replay considers reusable slots and probes contiguous capacity
  with normal retry behaviour. On an empty 64 KiB heap the limits were
  32,768 for Kirk and 65,488 for Step 8. At 1 MiB they were 1,044,480
  and 1,048,528. With only 1,024-byte requests the small heaps held 60
  and 62 blocks, the large heaps 1,020 and 1,008 respectively.
- **Teardown** left no dynamic allocator storage outstanding. The page
  provider checked zero leased pages, no linked spans and balanced span
  allocation and release counts before freeing the holder. Its shared
  four-byte lock has process lifetime. Step 8 uses the caller's arena
  for all block headers and locking. Each replay destroys the 16-byte
  heap object. The harness retains and reuses the arena.

### Why the 64 KiB search fails

The [page provider](../port/benchmarks/network_heap/pages.c) reserves
4,096 bytes as [sep27 does](../versions/02.09.27.09809/source/memory/rockall_heap.cpp#L31-L58).
The [large size table](../versions/02.09.27.09809/source/memory/rockall_heap.cpp#L333-L352)
rounds each 26,200-byte request to a 32,768-byte slot. Two slots need
65,536 bytes before the identifier cache. Only 61,440 bytes are available.
Compaction cannot return the first live slot. Step 8 rounds to 16 bytes
and fits all three. In the mixed test many partially occupied page spans
can strand space in the wrong size classes. Compare the first failed
allocation with TU Debug before changing any class, heap size or limit.

## Throughput and latency

Rates are millions of successful operations per second. Allocation and
release cells give median / 99th percentile in nanoseconds. Each trial
uses nearest-rank percentiles. The median across an even number of
trials can end in 0.5. A Windows zero means the two clock reads fell
within one 100 ns timer tick. It does not mean the operation was free.

| Heap | Case | Candidate | Windows rate | Allocate | Release | Linux rate | Allocate | Release |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 KiB | Search | Kirk | 19.66 | 100 / 100 | 0 / 100 | 23.54 | 50 / 61 | 50 / 60 |
| 64 KiB | Search | Step 8 | 106.81 | 0 / 100 | 0 / 100 | 113.71 | 30 / 41 | 30 / 41 |
| 64 KiB | Replication | Kirk | 54.98 | 0 / 100 | 0 / 100 | 42.35 | 40 / 51 | 50 / 60 |
| 64 KiB | Replication | Step 8 | 97.88 | 0 / 100 | 0 / 100 | 108.91 | 30 / 41 | 30 / 41 |
| 64 KiB | Mixed | Kirk | 9.80 | 100 / 400 | 100 / 100 | 11.81 | 70 / 175 | 60 / 81 |
| 64 KiB | Mixed | Step 8 | 18.18 | 100 / 200 | 0 / 100 | 15.38 | 130 / 281 | 30.5 / 41 |
| 64 KiB | Holes | Kirk | 26.63 | 0 / 100 | 100 / 100 | 27.54 | 40 / 81 | 50 / 70.5 |
| 64 KiB | Holes | Step 8 | 21.56 | 100 / 200 | 0 / 100 | 29.54 | 70 / 120 | 30 / 41 |
| 1 MiB | Search | Kirk | 53.73 | 0 / 100 | 0 / 100 | 41.47 | 40 / 51 | 50 / 60 |
| 1 MiB | Search | Step 8 | 97.26 | 0 / 100 | 0 / 100 | 114.01 | 30 / 41 | 30 / 41 |
| 1 MiB | Replication | Kirk | 54.85 | 0 / 100 | 0 / 100 | 42.56 | 40 / 51 | 50 / 60 |
| 1 MiB | Replication | Step 8 | 96.78 | 0 / 100 | 0 / 100 | 109.70 | 30 / 41 | 30 / 41 |
| 1 MiB | Mixed | Kirk | 5.44 | 200 / 400 | 200 / 500 | 6.50 | 140 / 300 | 180 / 400 |
| 1 MiB | Mixed | Step 8 | 1.93 | 900 / 3150 | 0 / 100 | 3.01 | 581 / 1933 | 30 / 41 |
| 1 MiB | Holes | Kirk | 3.50 | 0 / 400 | 200 / 500 | 4.22 | 40 / 310 | 191 / 431 |
| 1 MiB | Holes | Step 8 | 1.37 | 1100 / 1900 | 0 / 100 | 1.65 | 891 / 1692.5 | 30 / 41 |

## Selection checks

1. **Kirk.** Keep the original class tables and retry policy in the
   comparison. Replay actual campaign and multiplayer allocations, including
   the first failure with each live set. Determine whether page rounding,
   retained spans and out-of-arena metadata reproduce the TU Debug limits
   and whether every caller receives its required alignment.
2. **Step 8.** The [benchmark adapter](../port/benchmarks/network_heap/step8.cpp)
   supplies a live-pointer walk for the check at
   [network_heap_verify_block](../versions/02.09.27.09809/source/networking/network_memory.cpp#L901-L912).
   The original lacks this method and backend page reporting. Verify the
   required semantics and cost of a production implementation. Permission
   here covers publication of the standalone file for benchmarking.
3. **Both.** The [source and licence review](../port/benchmarks/network_heap/README.md#inputs-and-credit)
   covers these isolated builds. Confirm distribution scope before adoption.
   The tests exercise the fixed heap interface directly. They exclude
   real channel, queue and online task lifetimes, per-block type statistics,
   operating system lock behaviour and retail Rockall internals. No protocol
   changes or Xbox source edits were made. Follow [the M0 criteria](phase-1.md#m0-network-allocator-comparison)
   for selection, then repeat through real callers in M2 and under full
   multiplayer load in M5.
