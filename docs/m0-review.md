# M0 code review and parity audit

This review records the 2004 baseline. The [TU migration](phase-1.md#tu-15-migration)
supersedes its admission and behaviour decisions.

**Proceed to the M1 desktop host after the review fixes pass both x86
jobs and merge.** Keep the host independently linkable without physics,
the game, online credentials or retail files. The evidence supports work
on desktop services. The game has yet to boot from this branch.

## Review scope

Self-review of the [combined M0 changes](https://github.com/OpenCommunityEdition/OpenH2/compare/9a07a07...f6b54e4)
from the Phase 1 base through PR #9, plus the corrections below.
Reviewed the workflow, x86 probes, inventory and comparison readers, local
service, heap benchmarks, dependency evidence, tests and guides against the
[milestone criteria](phase-1.md#code-review-at-every-milestone).
[Windows and Linux CI](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51880018907)
passed on `f6b54e4`. Check the review PR's own run separately.

- **Xbox matching.** The Git trees for `versions/`, `config/` and
  `tools/` are unchanged. The [Profile list](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json)
  has 788 distinct C/C++ paths in seven groups, exactly the sep27 source
  inventory. No matching inputs changed. Development inputs were unavailable
  for `ninja progress` or fresh September 15 and September 27 object checks.
- **Native builds.** The [workflow](../.github/workflows/port.yml) checks PE32
  and ELF32, runs isolated code and benchmarks two heaps. It builds no
  desktop game or SDL3 host. The only Step 8 file in the tree is GuvenHuso's
  credited benchmark allocator, byte-identical to the archive copy.
- **Runtime.** Local Windows x86 used Clang 23.1.4 and the
  [audited USA/Europe disc](m0-retail.md#disc-inventory). Unicorn 2.1.4
  executed bounded Shipping routines. No full retail session ran. The
  configured xemu executable, firmware and hard disk were unavailable.
  Linux evidence comes from asset-free hosted jobs. No hardware, GPU,
  headset or real peer result is inferred from CI.

## Corrections found during review

| Reproduction on the merged branch | Correction and regression |
| --- | --- |
| Two identical traces with blank camera, audio event, channel or matchmaking rule labels returned `pass`. | [Validate required labels](../port/tools/compare.py) and [channel names](../port/tools/compare_media.py) before comparing. Blank object IDs and field names also block. [Tests](../port/tests/test_comparisons.py) cover all five tools. |
| The matchmaking fixture labelled both inputs `sep27`, so it could not identify either ruleset independently. | Share the [two pinned IDs](../port/tests/comparison_cases.py) with the local service tests. The x86 probe checks each against initialised data. Changing either ID blocks comparison. |
| A synthetic file could reuse the volume descriptor, root directory or Maps directory. | [Check all occupied ranges together](../port/tools/retail_inventory.py). [Three overlap cases](../port/tests/test_retail_inventory.py) now fail before hashing. Rereading the ISO produced the same complete JSON inventory, including all 81 files, 30 caches and 71 shared references. |

The blank-label and overlap tests failed on the original readers and
passed after correction. The local suite passed all 30 tests. The cleanup
consolidates string validation and rule IDs. No changes to engine limits,
timing, protocols, dependencies or benchmark workloads. No performance
improvement claimed.

## Evidence by platform

Results below describe the stated comparison only. See the
[initial matrix](m0-retail.md#initial-parity-matrix) for callers, input and
first divergence, and the [release matrix](phase-1.md#parity-review) for
the wider in-game requirements.

| Check | Windows x86 | Linux x86 | What remains open |
| --- | --- | --- | --- |
| [Five comparisons](m0-comparisons.md#run-the-checks) | Verified fixtures | Verified fixtures in CI | Connect real producers. Equal traces pass twice, missing traces block and deliberate changes differ. |
| [Build admission](m0-retail.md#build-and-admission-results) | Verified Profile and Shipping separately | Verified Profile in CI | Different executable types. Shipping uses 4, Profile uses 3. Keep protocol 2, build 9809 and the range check. Neither desktop has joined a game. |
| [Ranking and matchmaking](m0-network-services.md#client-cases) | Verified isolated client cases and retail subset | Verified sep27 and fixtures in CI | Both builds agree on four blocks, seven hoppers, 7,500 XP deltas, 50 entries, 49 midpoint boundaries and 36 ordered comparisons. Party, expansion, scoring of candidate sessions, swaps and weighted draws still need Shipping replays. |
| [Step 8 host](m0-step8.md#patch-inventory) | Filtered patch check passed | Host untested | Of 318 patch entries, 128 port entries and 13 sep27 edits still apply after excluding physics and the old workflow. No edits applied. The earlier compile survey found 51 game units blocked by missing physics headers. |
| [Audio](m0-mcpx.md#reproduce-the-mixer-result) | Step 8 mixer only | Synthetic captures only | 9,662 mixer checks passed, yet front, rear and overhead impulses were identical. No retail PCM. Preserve the light four-channel HRTF requirement, listener routing, reverb and a single Doppler shift. |
| [Havok](m0-havok.md#reproduce-the-inventory) | Source inventory repeated, solver blocked | Solver blocked | Reproduced 1,436 upstream rows, 713 sources, 1,122 paths and 851 recorded boundary calls. Provenance, licence scope, startup data and interface coverage still gate integration. |
| [Network heaps](m0-network-allocator.md#selection-checks) | Verified isolated benchmarks | Verified isolated benchmarks in CI | No selection. Both handle the 1 MiB mixed case. At 64 KiB Kirk rejected 2,050 requests and Step 8 rejected 30. Step 8 still lacks production interface coverage. |
| [Online features](m0-network-services.md#feature-inventory-and-acceptance-tests) | Local fixture only | Local fixture only | No deployed service, historical ordering, live arbitration, voice or mixed-platform game. Keep disputes unresolved in the fixture. |

The [comparison tests](../port/tests/test_comparisons.py) locate a shifted
quad at tick 31, swapped channels at tick 14, a late contact at tick 9,
the 7,750 XP demotion at tick 1 and an extra random draw at tick 1.
Retain these failure cases when replacing synthetic input with captures.

## Handoff

| Owner | Next acceptance test |
| --- | --- |
| M1 build and platform | Confirm origin, scope and notices for the [Step 8 host subset](m0-step8.md#provenance-and-notices) before publishing it. Build the same host in the test and eventual game. Open the disc read-only locally, handle a missing path, close and restart. CI must work without a disc. |
| M1 rendering and input | Present a Vulkan frame, resize, minimise, restore and recreate the swapchain. Trace independent mouse, keyboard and gamepad events through focus loss and reconnect on each OS. Record device and driver details. |
| M1 audio | Capture known PCM before SDL3 conversion and check actual playback separately. Fail visibly on device loss, drain callbacks, reopen and restart without a detached silent worker. |
| M1 networking | Start offline with the service absent. Exercise identity, guest slots, sign-out and interruption. Check separate player, playlist and clan records. Verify admission against TU Debug. |
| M2 engine and dependencies | Resolve the [Havok gates](m0-havok.md#startup-data-and-remaining-gates) and [heap tests](m0-network-allocator.md#selection-checks) before linking either candidate. Trace first actual allocations and a fixed physics tick through TU Debug callers. |
| Reference and later integration | Once a runnable TU Debug environment with retail data is available, record its settings, boot, menu, gameplay and exit. Repeat per map, mode and service on both desktops. Keep [missing observations](m0-comparisons.md#tu-debug-evidence-still-needed) open until measured. |
