# M0 network heap comparison

This directory builds two isolated x86 test executables. Neither is linked
into OpenH2. Read the [M0 decision criteria](../../../docs/phase-1.md#m0-network-allocator-comparison)
before interpreting the results. The sep27 fixtures verify earlier code.
Repeat the comparison with TU Debug allocation lifetimes before selection.

## Inputs and credit

| Candidate | Source, permission and scope |
| --- | --- |
| GuvenHuso · Step 8 | [Original rockall_heap.cpp](step8/rockall_heap.cpp) from the [pinned Step 8 archive](../../../docs/phase-1.md#step-8-foundation), SHA-256 `88ce9494b7e9927564e425f016a12ccd64cf88982b1e1208b04eeaa77ded416e`. The project confirmed permission to publish this standalone file under [OpenH2's AGPLv3](../../../LICENSE) with attribution for benchmarking. Preserve GuvenHuso's credit and the original file. No other Step 8 file is included. |
| Kirklandsig and halo2-decompiled contributors | [pages.c](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/pages.c) and [symbol_names.h](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/compat/symbol_names.h) at `75c48a9959e816cf8410e22a317778d2ecd3c321`. [run.py](run.py) verifies both SHA-256 values before compilation. Read them from a local repository. No upstream source or binary is vendored for this candidate. |

[Original page work and tests](https://github.com/kirklandsig/halo2-decompiled/commit/8b8ee888a5edef0f26e617d39e67908164a2e8b5)
describe an independent replacement. The [symbol header](https://github.com/kirklandsig/halo2-decompiled/commit/c2b86838c5f0d92963f09412d7017b796b35ba1e)
selects platform symbol spellings. Reviewed the subsequent allocator
changes through [3963ffa9a](https://github.com/kirklandsig/halo2-decompiled/commit/3963ffa9a889cd2e24aad7f87ab5053ca097cabf)
and the [upstream tests](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/pages_test.cpp).
Their [factory](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/pages_test_factory.cpp)
includes a game implementation. The benchmark supplies its own page provider
and uses the [sep27 header](../../../versions/02.09.27.09809/source/memory/rockall_heap.h)
instead. Step 8's local `test_heap` checks reuse and exhaustion. Both
upstream suites informed the review and remain outside this build.

The [upstream grant](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LEGAL.md#licence-scope)
is GPL-3.0-or-later for the contributors' work. The two inputs have no
separate licence override. Their dependencies here are standard C headers,
the host runtime, Clang's x86 calling conventions and the lock shim.
Neither candidate needs Rockall SDK material. Keep the comparison local
or in CI without distributing binaries. Before shipping any combination,
preserve authorship, notices, licence texts, change records and corresponding
source, including applicable remote source access under the
[version 3 terms](../../../docs/m0-havok.md#history-and-licence-limits).
Recheck distribution rights for the selected files and any new dependencies.
The XDK linking exception gives no permission to distribute Rockall.

## Run the pair

Use the [x86 CI prerequisites](../../../.github/workflows/port.yml) and a Git
repository containing Kirk's pinned commit. From the OpenH2 root run

```sh
python port/benchmarks/network_heap/run.py ../halo2-decompiled
```

The runner reads Git blobs, checks all three input hashes, takes the
[cache tables](../../../versions/02.09.27.09809/source/memory/rockall_heap.cpp#L297-L354)
from sep27 and compiles both candidates in one temporary directory.
Check the compiler output and PE32 or ELF32 verification. The last 16
CSV rows summarise six alternating trials. Keep comparisons within the
same runner. Timing is observational. Invariant failures stop the job.

- [Kirk](kirk.cpp) uses a [4 KiB page provider](pages.c) with a reserved
  first page, first-fit contiguous runs and a page counter. Keep the
  [allocator slots](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/README.md#network-pages)
  for allocation, query, release, compaction and disposal. Retry once
  after compaction as [sep27 does](../../../versions/02.09.27.09809/source/memory/rockall_heap.cpp#L375-L398).
  Dispose with flag zero and free the separate holder with its paired C allocator.
- [Step 8](step8.cpp) adds a test-only live-block walk because the
  submitted file omits `verify_pointer`. Its size accessor assumes valid
  input. Never pass it a foreign or released pointer. Backend page accounting
  is also absent. The 24-byte critical section occupies space in the arena.
- [Both](benchmark.cpp) use the same [uncontended lock](locks.h), a
  4 KiB-aligned arena, the 16-byte fixed heap interface and 32-bit
  pointers and longs. The game requests single-threaded access. No
  contention or OS lock lifecycle is being measured.
