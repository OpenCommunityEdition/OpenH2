# M0 retail reference and Profile vs Shipping audit

**TU 1.5 Debug defines the game code and behaviour. The unpatched retail
ISO supplies game data.** The 2004 checks below document the earlier
implementation. Keep all three September builds for code verification only.

The disc executable matches
[Kirk's pinned retail target](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/README.md#L240-L250).
The M2 audit at `9689689` also verified every section against the original
2004 Shipping executable. Use the Shipping map for retail addresses and
the Profile map for [sep27 object matching](#fresh-xbox-object-matching).

## R3 · TU behaviour with retail data

Use [the pinned March 2007 executable](phase-1.md#2007-debug-reference)
and the [USA/Europe disc](#disc-inventory). No format conversion was
needed for the headers and scenario tags tested here.

### Repeat the TU checks

From the repository root with the [desktop compiler](m1-desktop-host.md#build-and-run),
run `python -m unittest discover -s port/tests -p test_tu_cache.py`.
Use `python3` on Linux. Windows CI runs the suite after selecting LLVM
23.1.4 for the MSVC standard library. The [asset-free probe](../port/tests/test_tu_cache.py)
compiles the original TU header checks, build comparison and string ID
loader with isolated storage and read callbacks. It also checks native
tag lookups with a synthetic table.

For the local [executable replay](../port/tests/check_tu_startup.py) use
Unicorn 2.1.4, the ignored `orig/references/tu-1.5-debug/halo2debug.xbe`
and the matching [map](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/config.json).
Run `python port/tests/check_tu_startup.py "path/to/Halo 2.iso"`.
The script checks all three SHA-256 values before replay. It resolves
functions from the map. Global addresses and offsets are specific to this
executable. Only in-memory copies of headers are changed. Keep the executable,
disc and temporary data local.

### Observed on Windows

| Path | TU Debug result |
| --- | --- |
| [Entry](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp#L51-L126) and [shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L47-L107) | `main` entered `shell_initialize` and opened tags before the harness stopped at `main_loop`. The harness supplied launch, preferences, readiness, device and other unrelated startup callbacks. It called disposal separately. |
| [Physical memory](../versions/02.09.27.09809_TU1.5/source/cache/physical_memory_map.cpp#L192-L213) | TU requested `0x30E4000` bytes at physical `0x61000` read-only. The allocator enables writes before the Debug fill. The replay checks page permissions for tag transfers. The earlier writable Shipping reservation would miss this transition. |
| [Fatal startup](m2-physical-memory.md#fatal-startup) | A warning returned normally. A failed physical reservation reached assertion 173 before the shell exception handler. Both runs simulated a returning dump request. The TU executable then entered the halt routine. |
| [Squad status and joins](m0-network-services.md#tu-debug-join-checks) | The pinned TU executable and x86 probe agreed on protocol 2, Debug type 2, build and minimum 9809, 30 build decisions and 19 remote join checks. No packets were sent. |
| [Font selection](m2-integration.md#tu-font-files) | With simulated reads and font loads the TU executable shared two files across eleven IDs. With no Japanese table it selected English and left eight IDs on the fallback after three entries. |
| [Font cache](m2-integration.md#tu-font-cache) | With simulated allocation, page protection and status lines, TU requested six blocks. `font_cache_delete` released five. The desktop also releases the 30 KiB pixel buffer for restart. |
| [Profile records](m2-integration.md#tu-profile-records-and-completion) | The x86 and executable checks matched 13 in-memory results, including failed reads, rejected writes and rollback requests. The [native worker](m2-integration.md#tu-profile-io-on-disk) also exercised disk reads, publication failures and restarts. |
| [Frame and layer order](m0-comparisons.md#tu-frame-and-layer-order) | The executable and x86 tests agreed on five frame transitions and 50 layer decisions. Seven original scene calls checked layer order with simulated renderers. |
| [Audio setup and pitch](m0-mcpx.md#tu-debug-audio-decisions) | The local executable requested light four-channel HRTF and zero device Doppler. The x86 and executable tests agreed on 13 pitch shifts. Device calls were simulated. |
| [Clock and campaign seed](m0-comparisons.md#tu-clock-and-campaign-seed) | Compared 39 frames and 71 completed ticks across 60 Hz, 50 Hz and missing vblank inputs. The elapsed time, fractional tick, game time and simulation seed matched the expected values. |
| [Ranking and playlists](m0-network-services.md#tu-debug-ranking-and-playlists) | The TU and x86 checks agreed on 7,500 pairwise XP deltas, 50 skill entries, 49 demotion midpoints, 16 hopper slots, 116 playlist choices and 36 candidate comparisons. TU skill index 20 drops at 2,875 XP. |
| [Worker order](m2-file-reads.md#tu-worker-order-and-shutdown) | The TU executable with simulated services and x86 worker agreed on task IDs, priority change, retry and retirement order. The desktop test also checks shutdown with a retry outstanding and an empty queue after restart. |
| [Queued map reads](m2-file-reads.md#tu-queued-map-reads) | The native worker read headers, retried after 256 KiB and handled short reads and failed seeks across 27 campaign and multiplayer maps. Repeated after restart with fresh handles. |
| [Map copies](m2-file-reads.md#tu-map-copies-on-one-worker) | On Windows x86, Debug and Release copied all 30 maps on one worker per run and read every body back against the disc. A fresh launch accepted all six slots. In a separate generated menu case, the pinned TU executable with simulated file services closed the source and freed the buffer after cancellation. A second stop while pending allowed the retry to run as a precache and publish a header. |
| [Cache slots](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L426-L582) | `tag_files_open` reached `cached_map_files_open_all`. On a cold start TU resized all six simulated slots and requested one header write per slot. On a warm start TU read the disc header for **all six** slots. Changing only the cached checksum cleared the affected header in each case. Reopening with the correct header restored it. The [native worker](m2-file-reads.md#tu-persistent-slots) reproduced all six sets of dependent slot decisions after restart. The older [slot 1 rule](m2-file-reads.md#utility-drives-and-persistent-recovery) applies only to the September check. |
| [Header and version](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L213-L286) | The original executable and x86 probe accepted all 30 headers. Both matched 21 synthetic cases covering signatures, version, build, name termination, scenario type and length boundaries. TU's header check accepts size zero. Keep the [disc reader](../port/src/cache/retail.cpp) checks on actual extents before reading data. |
| [Tag loading](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L394-L586) | The harness invoked [scenario_load](../versions/02.09.27.09809_TU1.5/source/scenario/scenario.cpp#L226-L265) for the menu, 15 solo and 12 multiplayer maps. All 28 completed `scenario_tags_load`, [scenario_tags_fixup](../versions/02.09.27.09809_TU1.5/source/scenario/scenario.cpp#L1043-L1074) and unload. The two shared files served as dependencies. A short read of either debug name block made the load fail. TU closed the map and released the allocation before the next attempt. |
| [Level geometry](#tu-structure-bsp-switches) | The TU replay switched through all 78 BSPs in the 28 scenarios. It checked failed reads, repeated selection, tag bindings and unload. |
| [Read routing](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L318-L353) | With a solo slot open, the four high-bit selectors routed one sector fragment apiece to the active map, menu, multiplayer shared and campaign shared files. Each 512-byte result matched the disc at offset 2048. |
| [String IDs](../versions/02.09.27.09809_TU1.5/source/tag_files/tag_groups.cpp#L132-L192) | The Xbox replay returned false after a short index read and true after a short data read. The [native check](../port/tests/test_tu_cache.py) requires both reads to complete and the table to validate before publishing the count. |

The [native scenario checks](../port/tests/test_tu_cache.py) cover the
tag allocation, table layout and required scenario and globals entries.
On the desktop, optional tag lookups return no definition when the
reference cannot be resolved. A required lookup has no failure return,
so it raises an exception for the [shell](../port/src/xbox/shell.cpp).
The lookup tests isolate the table and group check. They do not exercise
the linked loader or shell cleanup.
The [scenario checks](../port/tests/test_tu_vehicles.py) exercise the TU
decision to proceed with fixup or unload the scenario. They use synthetic
vehicle definitions, animation graphs, first-person references, squads,
dialogue scenes and vocalizations. They stop before Havok construction, animation
playback and actor placement.
These checks run separately from the Xbox replay. The complete native
scenario loader still needs a linked game.

The replay checked the utility paths on `z:` for slots 0–1 and `n:` for
slots 2–5, and required DVD paths on `d:`. Each level had its own memory
stage. For each scenario the replay checked six reads against the header,
including the source range, 512-byte rounding and destination for the
table, tag data, string IDs and debug names.
The tables contained 158,749 entries in total. The test verified the
published `scnr` and `matg` indices, groups, pointers and sizes, then
checked cleanup. After a failed load or unload, the level pages were
read-only before the harness reset its mappings. Shutdown released the
physical reservation. The replay did not validate every individual tag or
resource.

### TU scenario verification

The [startup replay](../port/tests/check_tu_startup.py) reads the two
scenario tables from the pinned TU executable. Each retail map header
must supply a distinct tag path in the appropriate table. The shared
maps supply dependencies and have no entry in either table.

The [TU verifier](../versions/02.09.27.09809_TU1.5/source/cache/cache_file_verification.cpp)
normally ignores failures in this build. A successful load alone cannot
establish a match. The replay leaves that setting intact and compares
the computed bytes directly with the independent TU record. It checks
the addresses, order and lengths passed to the simulated SHA-1 service
and checks that failure or unload clears the verification state.

On Windows, all 15 campaign paths matched and TU requested no digest
for them. For the menu and 12 multiplayer maps TU passed the tag
header, tag data and single BSP in that order, excluding read padding.
All 13 digests matched. Both short debug name reads left no active
verification request. This run used simulated disc and utility services.

The [desktop provider](m2-file-reads.md#tu-scenario-digest) has separate
synthetic tests. M2.8 still needs to supply both tables from verified
player data and repeat the comparison through the linked game. Keep
expected values independent of the data being checked.

### TU structure BSP switches

A structure BSP holds level geometry. The [startup replay](../port/tests/check_tu_startup.py)
runs [the TU switch](../versions/02.09.27.09809_TU1.5/source/scenario/scenario.cpp#L650-L746)
for every section in file order after the scenario tags load. It also runs
with [native worker reads](m2-file-reads.md#tu-tag-reads-through-the-worker).
The guest addresses come from the pinned executable. The [x86 check](../port/tests/tu_reads.cpp)
verifies the scenario and reference offsets against TU declarations.

| Input | Observed in TU Debug on the reference disc |
| --- | --- |
| First index beyond the list | TU queried the active index, then rejected the request without reading data or preparing a switch. |
| First BSP read shortened by 512 bytes | The [loader](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L611-L681) failed without publishing the header or binding the BSP tag. A full read then succeeded. |
| Select a different section | TU requested preparation, disposal and geometry flushes for the previous section before starting the new one and resetting time. The BSP, lightmap where present and collision addresses pointed into the loaded range. |
| Select the same section again | No read, disposal, geometry flush or time reset. |
| Select `NONE` | TU [released the tag bindings](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L683-L708) and cleared the active BSP, lightmap and collision pointers without another read. |

For example, Cairo Station loaded six sections. The two Windows runs covered
78 loads, 78 repeated selections, 28 rejected indices, 28 short transfers and
28 final unloads each. The replay observes game lifecycle, geometry cache
flush and time reset requests. It supplies those services and the platform
digest calls. Rendering, collision queries and live game transitions remain
unverified.

### Remaining R3 checks

**R3 sign-off is blocked by the native game link.** The
[link reports](m2-integration.md#reading-the-native-report) for both desktops
now resolve `main_loop` and `main_halt_and_catch_fire`. The entry still
needs `rasterizer_preinitialize`. The [one-frame check](m2-integration.md#tu-main-loop)
compares the original order of calls with simulated services.
[Debug memory](m2-integration.md#tu-debug-memory) and
[system services](m2-integration.md#tu-system-services) reach a halt
observer in isolation. The [entry test](m2-physical-memory.md#fatal-startup)
intercepts Debug exit and observes Release termination after an allocation
failure. Both cases still require the linked game with real services.

The [Windows worker run](m2-file-reads.md#tu-tag-reads-through-the-worker) repeats the tag loads with native copies from the disc into temporary slots and reads the ranges back. The replay still supplies header callbacks and waits synchronously for each transfer.
No native game loop, original hardware, complete disc integrity decision,
rendering or gameplay was exercised.

| Owner | Next check |
| --- | --- |
| Shell and memory | The [isolated TU entry](m2-integration.md#tu-entry-and-shell) now drives [physical memory](m2-physical-memory.md). The [same-process test](m2-integration.md#tu-entry-faults-and-restart) covers faults and relaunch. Use the [M2.14 collision test](m2-physical-memory.md#fatal-startup) for the linked-game result. |
| Files and tags | Connect the [single-worker map copies](m2-file-reads.md#tu-map-copies-on-one-worker) to the TU tag loader and texture storage in the running game. Verify resource failures, live BSP transitions and cleanup with actual game callbacks. |
| M2.8 text and M3 UI | Resolve the [fallback font differences](m2-integration.md#tu-fallback-font) using player-supplied data. Verify the four normal tables and missing IDs through glyph reads and visible text on both desktops, including restart. |
| Storage | Repeat the [queued profile checks](m2-integration.md#tu-profile-io-on-disk) from the menu through selection and rollback. The [checkpoint test](m0-comparisons.md#tu-checkpoint-fallback) checks slot selection and header copies. Verify actual campaign writes and restore separately. |
| Simulation, rendering and audio | Compare gameplay ticks and seeds after restoring the selected checkpoint. Compare [draw order](m0-comparisons.md#tu-frame-and-layer-order) and [pitch, spatial routing and effects](m0-mcpx.md#tu-debug-audio-decisions) in actual output. |
| Networking | [Admission](m0-network-services.md#tu-debug-join-checks), [ranking and draws](m0-network-services.md#tu-debug-ranking-and-playlists) and [all 116 default entries](m0-network-services.md#tu-built-in-variants) have isolated checks. Repeat with installed content. Verify actual joins in both directions, service decisions and persistent awards. |

## Disc inventory

Read the USA/Europe release directly, with no external title update applied.
The whole image matches the size and SHA-1 of the USA/Europe MS-100 entry in
[Libretro's Redump Xbox catalogue](https://github.com/libretro/libretro-database/blob/master/metadat/redump/Microsoft%20-%20Xbox.dat#L5157-L5161).
Keep the SHA-256 for future comparisons. The disc and executable checks
are independent.

| Reference | Observed value |
| --- | --- |
| ISO | 7,825,162,240 bytes, XDVDFS partition at `0x18300000` |
| ISO SHA-1 | `8335b9010b651b07fb0ca4cb9d0b2f0adf2cbd21` |
| ISO SHA-256 | `126a09b037dfd64bcaf5a6f4d2ae4e184b1953b080518e773140870c0c941297` |
| `default.xbe` | 4,861,952 bytes, title ID `4D530064`, region mask `0x7`, disc field 0, certificate version 3 |
| Executable SHA-256 | `03215919bb7163259257d361f4c7bf802a7ab12aa85e2689436369b5c427935d` |
| Build and language | `02.09.27.09809` in the executable and all 30 caches. All cache language fields were [English (0)](../versions/02.09.27.09809/source/cseries/cseries.h#L178-L192). Other language paths remain untested. |
| 81 files | 4 root executables, 30 maps, 36 font files, 3 Bink files and 8 other media files |
| 30 version 8 caches | 15 solo including the introduction, 12 multiplayer, 1 main menu and 2 shared |
| 71 declared shared references | 29 main menu, 28 multiplayer shared and 14 single-player shared references. All creation dates matched. |

The [inventory reader](../port/tools/retail_inventory.py) follows the
[XDVDFS directory format](https://xboxdevwiki.net/XDVDFS) and
[XBE certificate layout](https://xboxdevwiki.net/Xbe#Certificate).
It reads [sep27 cache fields](../versions/02.09.27.09809/source/cache/cache_files.h#L53-L91),
checks header, footer, version, [size limits](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L43-L49),
tag extents and signatures, then compares each
[declared shared creation date](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L1017-L1041).
Nonempty file extents, directory tables and the XDVDFS volume descriptor
must occupy separate bytes. The reader checks for overlap before hashing files.
For example, the introduction declares two dependencies and the other 14
solo caches declare three. Follow the usage flags for every map.
These structural checks leave payload decoding and first menu load open.

## September build identification

The M2 inventory reproduced the M0 hashes for the image and all 81 files.
Both local archives passed integrity testing. All seven files in the
standalone Sep27 set matched their September 28, 2004 counterparts by
SHA-256. This confirms agreement between copies. Only the project hashes
and disc comparisons below independently identify the relevant targets.

| Local reference | Evidence and use |
| --- | --- |
| September 15, `09656` | Both Symbols and Profile executable/map pairs match the four configured hashes. Use for verification only. |
| September 17, 23 and 25 | Earlier references. The September 23 folder contains diagnostics only. |
| September 26, `09808` | Shipping shares 30 section payloads with retail. `.text`, `.rdata` and `.XTLID` differ. |
| September 27, `09809`, September 2004 copy | Both Profile files match the configured hashes. Shipping alone matches all retail sections. Profile and NearShip each share five section payloads with retail, including `DSPImage`. Both differ in `.text`. |
| July 2005 rebuild of `09809` | Shipping shares only five section payloads with retail. Keep it separate despite the build string. |

Of 26 recovered game XBEs, only the 2004 `halo2ship.xbe` matched retail
in all 33 sections. To repeat, use the [XBE reader](../tools/xbe.py) to
compare sections in order, including duplicate names. Compare names,
flags, virtual addresses and sizes, raw offsets and lengths, then the
bytes at each extent. All 4,767,000 section bytes agree. The first 8 KiB
contain 577 differing bytes. From file offset `0x2000` through the end of
the 4,859,744-byte Shipping file, every byte agrees. Retail has another
2,208 zero bytes at the end. Expect different whole-file hashes.

Check the PE timestamp in both XBEs against `halo2ship.map`
(`0x4158CC4A`). Apply the [splitter's](../tools/split.py) base adjustment
to each mapped address, subtracting `0x400000` and adding `0x118C0`.
Check the caller and callee before interpreting a name, particularly
where several symbols share one address.

## Fresh Xbox object matching

### R0 baseline and R2 verification

At `6d441e32`, all three 2004 configurations reproduced the function and
file totals below. The 17 sep27 C++ files with OpenH2 hooks also matched
individually. After the merge of `20548485`, all three 2004 source lists
still contain exactly the same paths. The Windows tools share the sep27
directory. Count only the Xbox objects in the corresponding manifests.

The fourth target pairs the March 20, 2007 Debug executable with the
[reconstructed map](setup.md#xbox-tu-15-debug) pinned by upstream. The
private executable and local map both matched the configured SHA-256
values. Bootstrap reads the tracked reconstruction. Its provisional names
and boundaries limit [what can be verified](../versions/02.09.27.09809_TU1.5/source/README.md#coverage-limits).
The split reported 33 unresolved calls. Keep that separate from the
native link and from retail evidence.

Require these counts in the full project report. A missing configuration
or a missing object blocks the check even if all other rows say 100%.

| Configuration | Functions | Files | Code bytes |
| --- | ---: | ---: | ---: |
| September 15 `symbols` | 26,951 | 800 | 7,095,207 |
| September 15 `profile` | 19,288 | 787 | 3,398,024 |
| September 27 `sep27` | 19,368 | 788 | 3,403,492 |
| March 2007 `tu15_debug` | 26,662 | 810 | 5,363,444 |
| **Total** | **92,269** | **3,185** | **19,260,167** |

At `12b70616` on Windows, strict TU verification checked all 26,662
identified functions and 319,964 compiler relocations against the XBE.
All 1,499 C++ handlers and 3,228 cleanup routines matched. The named
data check found zero differences across 32,466 definitions. It checked
12,536,174 of 12,537,168 bytes. The [994 trailing bytes](../versions/02.09.27.09809_TU1.5/source/README.md#checking-the-build)
remain outside that comparison. The broader object report still flags
data differences in 101 files. Keep both results visible.

The September 15 object reports flag 164 Symbols files and 166 Profile
files with data differences. Compared with R0, `main/console.cpp` drops
out of both sets and `rasterizer/rasterizer_text.cpp` enters the Profile
set. The original map names `font_cache_changed_rect_profile` where the
merged source names `profile_section_font_cache_changed_rect`. The legacy
data check compared 12 variables across these two units in each build,
with zero differences and 47 unmatched entries per build.

All 17 sep27 implementation units with native hooks matched individually
again. The [standalone checks](#standalone-checks) still report 31/33 for
async, 39/40 for matrix math, 78/79 for the Xbox rasterizer and 10/11 for
input abstraction. Preserve these diagnostics alongside the project totals.

### Original three configurations

At `1a09b55` on Windows, all three original executable and linker map pairs
passed [bootstrap](../bootstrap.py). XDK 5849 supplied VC++ 13.10.3077. The
compiler and its three compiler DLLs matched the pinned toolchain by SHA-256.
The local [SDK setup](setup.md) used Havok 2.3.0 build `20040519` and the
WinHTTP v5.1 Rockall headers. All 112 Rockall files matched the pinned Git
objects at `daad8a087a4e75422ec96b7911f1df4669989611`. The v5 tree lacks
the separate front-end and back-end headers required by the game.

The uncached build compiled 2,375 objects with 269 warnings. The source
lists agreed with the compile log and reports. Every object had a target
and a valid Ninja dependency record. All three configurations reached
100.000% code.

| Configuration | Matched functions | Complete files | Matched code bytes | Files with data differences |
| --- | ---: | ---: | ---: | ---: |
| September 15 `symbols` | 26,951 / 26,951 | 800 / 800 | 7,095,207 | 165 |
| September 15 `profile` | 19,288 / 19,288 | 787 / 787 | 3,398,024 | 166 |
| September 27 `sep27` | 19,368 / 19,368 | 788 / 788 | 3,403,492 | 179 |

Symbols used Havok headers in 52 objects and matched 1,966/1,966 physics
functions and 54/54 Rockall wrapper functions. Each Profile build used
Havok headers in 51 objects and matched 997/997 physics functions and
22/22 Rockall wrapper functions.

[Progress](../tools/progress.py) counts a file by its functions when it has
any, otherwise by its data. Five Symbols files and seven in each Profile
build had no measured functions. Global data can include padding and unnamed
statics. Review data differences separately. The [comparison limits](project.md#known-limits)
exclude unsplit libraries, including Havok and Rockall. These results cover
the game's callers and wrappers. They establish neither a linked XBE nor
runtime parity with Shipping.

### Phase 1 coverage

From `9a07a07` through `1a09b55`, only three sep27 files changed among the
tracked Xbox build inputs. The September 15 trees, matching tools and
configuration were unchanged. Recompiling the original and each edited
version against the sep27 Profile objects gave the same results at every step.

| Source | Edited revisions | Functions at each revision |
| --- | --- | ---: |
| [Physical memory](../versions/02.09.27.09809/source/cache/physical_memory_map.cpp) | `953b9e8` | 10 / 10 |
| [Entry and shell](../versions/02.09.27.09809/source/shell/shell_xbox.cpp) | `dfd4687`, `3dd7815` | 10 / 10 |
| [Cseries](../versions/02.09.27.09809/source/cseries/cseries.cpp) | `1a09b55` | 26 / 26 |

The standalone `window_globals` data comparison stayed at 50% from the
original revision onward. The full run covers the combined Phase 1 changes
through `1a09b55`. Earlier milestone reviews describe the inputs available
at the time.

### Standalone checks

The original sample at `9689689` used [the per-unit tool](../tools/match.py).
Keep it separate from the project totals.

| Unit | Matched / compared functions |
| --- | --- |
| `math/integer_math.cpp` | September 15 Symbols 31/31, September 15 Profile 11/11, sep27 11/11 |
| sep27 `cache/physical_memory_map.cpp` | 10/10 including the unit with the native allocation hook |
| sep27 `cache/cache_files.cpp`, `cache/cache_files_windows.cpp` | 35/35 and 46/46 |
| sep27 `tag_files/files.cpp`, `tag_files/files_windows.cpp` | 14/14 and 43/43 |
| sep27 `cseries/threads_windows.cpp`, `cseries/async.cpp` | 26/26 and 31/33 |
| sep27 `tag_files/windows_file_wrappers.cpp` | 0/0, no functions compared |

At `1a09b55`, the project report counted 33/33 functions for sep27
`cseries/async.cpp`. Both the standalone check and a direct comparison of
the Ninja object still flag two relocation expressions. The Profile map,
section base and [static symbols](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/symbols.txt)
put both forms at `0x00C59A94` in `async_initialize` (99.93%) and
`0x00C5E468` in `async_statistics_display` (99.98%). Keep both unmatched
in standalone results. The sample also reported data differences in both
cache units, `files.cpp` and `async.cpp`.

For M2.7 the [shell and math changes](m2-integration.md#real-math-and-async-startup)
rebuilt 14 sep27 units including every consumer of `periodic_functions.h`.
All 573 functions matched before and after. The isolated entry also links
the unchanged `math/matrix_math.cpp`. Its project report counts 40/40.
The standalone comparison counts 39/40 because three loads in
`matrix4x3_from_orientation` reference the local `one` instead of
`__real@3f800000`. Both constants in the compiled object contain the same
`1.0f` bits. Keep that symbol difference visible.

The sep27 project report counts 79/79 for the unchanged
`rasterizer/xbox/rasterizer_xbox_main.cpp`. The standalone check counts
78/79 before and after the [native device work](m2-integration.md#rasterizer-device-lifetime).
In `rasterizer_primary_targets_dispose`, the comparison against
`_global_d3d_surface_render_primary` uses `_global_d3d_texture_render_primary + 8`
in the rebuilt object. The [two adjacent arrays](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/symbols.txt#L4201-L4202)
place both expressions at `0x006E0B58`. Preserve the relocation difference.

For [input startup](m2-integration.md#input-startup-and-disposal), the
unchanged sep27 `input/input_xbox.cpp` and `input/input.cpp` match 23/23
and 1/1 standalone. The downstream `input/input_abstraction.cpp` counts
11/11 in the project report and 10/11 standalone. A load in
`input_abstraction_update` references the local [one_over_short_max](../versions/02.09.27.09809/source/input/input_abstraction.cpp#L89)
instead of `__real@38000100`. The local constant has bits `0x38000100`.

At `620d4bc3`, the [TU sound manager](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp)
matched 211/211 in the project report and 204/211 standalone. All seven
standalone differences refer to [k_valid_real_epsilon](../versions/02.09.27.09809_TU1.5/source/math/real_math.h#L43)
instead of `__real@3a83126f`. The compiled constant has bits `0x3a83126f`.
Keep the standalone result separate from the strict TU executable check.

### Reproduce the complete check

Follow the [Phase 1 requirements](phase-1.md#matching-dependencies-and-native-builds).
Start in a clean local build with Python 3.12 or newer, Ninja on PATH,
the private inputs and all three SDKs. In PowerShell, run from the root.

```powershell
python -m pip install -r requirements.txt
python bootstrap.py --orig orig/references/tu-1.5-debug
$env:HALO2_CACHE = "0"
ninja -j 12 -k 0 progress
```

Use a dedicated shell so the cache setting ends with the session.
`HALO2_CACHE=0` disables the compiler wrapper cache. Ninja can still reuse
up-to-date objects. Check the compile log and `ninja -t deps` against each
generated `build/<build>/objdiff.json` and `report.json`. A second run that
only prints totals confirms the report without recompiling objects.
These [per-unit checks](matching.md) illustrate how to test affected files.

```sh
python tools/match.py -v symbols math/integer_math.cpp
python tools/match.py -v profile math/integer_math.cpp
python tools/match.py -v sep27 cache/physical_memory_map.cpp
python tools/match.py -v tu15_debug math/integer_math.cpp
python tools/progress.py --built tu15_debug --verify
python tools/check_data.py -v tu15_debug --all-symbols
python tools/check_unwind.py -v tu15_debug
```

## Repeat the checks

Run from the repository root with Python 3.9 or newer and the [x86 toolchain](phase-1.md#run-the-x86-check-locally).
Use `python3` on Linux. Both CI jobs include these asset-free checks.

```sh
python -m unittest discover -s port/tests
python port/tools/check_retail_build.py --profile-only
```

For local retail checks, use the original image path. The inventory also
defaults to `orig/retail/Halo 2.iso`. Keep JSON reports under the ignored
`orig/retail/` directory. These disc checks need no extraction or SDK. Install Unicorn
in a local Python environment for the two replay checks.

```sh
python port/tools/retail_inventory.py "path/to/Halo 2.iso"
python -m pip install unicorn==2.1.4
python port/tools/check_retail_build.py --image "path/to/Halo 2.iso"
python port/tests/check_retail_matchmaking.py --image "path/to/Halo 2.iso"
```

Check `matches_usa_europe_disc` for a full DVD image. A game partition alone
has a different hash. An unfamiliar executable is inventoried with `matches_reference` false.
The [build check](../port/tools/check_retail_build.py) stops before emulation
in that case. Verify its provenance and locate its routines independently
before comparing it. Hashes never select native behaviour.

## Build and admission results

These are 2004 code verification results. Use the [TU join checks](m0-network-services.md#tu-debug-join-checks)
for the native port.

Windows x86, Clang 23.1.4, sep27 source at `dc5d4de`. The harness compiles
the named shell and networking definitions in isolation with `DEBUG` undefined
and `ignore_version_checking` false. It checks the host image format and runs
the resulting program. In M2, a separate local replay of the original
Profile status writer (`0x72255` to before `0x72270` with EBP pointing to
the buffer), string check (`0x130B0`) and compatibility check (`0x681F0`)
reproduced every Profile result below. The isolated native release replay
reproduced the Shipping column.

The Shipping side uses Unicorn 2.1.4 in 32-bit x86 mode, with synthetic
arguments in memory and an instruction limit. Addresses below are virtual
addresses in the verified executable. No full Xbox boot or network traffic
is involved. Each JSON decision is 1 for accept or 0 for reject.

| Input or observation | Profile | Shipping |
| --- | --- | --- |
| Advertised protocol, executable type, build, minimum | `2, 3, 9809, 9809` | `2, 4, 9809, 9809` |
| Exact build string `02.09.27.09809` | Accept | Accept |
| `02.09.15.09656`, `02.09.27.09808`, `02.09.27.09809a` | Reject all | Reject all |
| Type 3, build/minimum 9809/9809 | Accept | Reject |
| Type 4, build/minimum 9809/9809 | Reject | Accept |
| Either type, 9808/9808 or 9810/9810 | Reject | Reject |
| Type 3, 9810/9809 | Accept | Reject |
| Type 4, 9810/9809 | Reject | Accept |

The [build string check](../versions/02.09.27.09809/source/shell/shell.cpp#L181-L195)
corresponds to Shipping at `0x12130`. The
[session status writer](../versions/02.09.27.09809/source/networking/logic/network_session_interface.cpp#L1401-L1404)
gets the protocol from [network messages](../versions/02.09.27.09809/source/networking/messages/network_messages.h#L30-L35)
and calls [network_get_build_identifiers](../versions/02.09.27.09809/source/networking/network_utilities.cpp#L350-L389).
The [join path](../versions/02.09.27.09809/source/networking/logic/life_cycle/life_cycle_handler_joining.cpp#L158-L168)
checks compatibility before session class, privacy and capacity.

Kirk's [advertisement](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/network_session_browser_summary.cpp#L131-L136)
and [join check](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/network_session_client.cpp#L425-L433)
agree with the disc. Run the stores from `0x64E38` to just before `0x64E56`
with EBP pointing to the status buffer. Read the type at offset 4. For each
remote tuple, start at `0x6F2B0` with ESI pointing to the status buffer.
Stop at `0x6F2D8` (continue) or `0x6F350` (reject). The first difference is
the type comparison. The version range still has to include 9809.
This does not establish peer interoperability or justify a protocol change.

## Initial parity matrix

The [M1 review](m1-review.md#parity-audit) adds the native release replay,
the retail offline identifier comparison and the desktop device results.

Hosted CI uses synthetic inputs. The original binary comparisons below
ran locally on Windows using bounded x86 execution or static inspection.
The checked-in commands reproduce the source and retail checks. Repeating
the additional Profile comparisons requires the private inputs and local
probes. No whole-system trace or physical Xbox measurement is available.

| Area and owner | M2 evidence | Next check |
| --- | --- | --- |
| Build and data · cache and saved games | Both binaries agree on the [header and save checks](#map-and-save-evidence) but differ on warm slot discovery. The [native file tests](m2-file-reads.md#utility-drives-and-persistent-recovery) follow Shipping. | Load the menu, save and restore a checkpoint. Check interruption and recovery. |
| Shell · startup | [Cseries and runtime state](m2-integration.md#cseries-and-runtime-state) follow Shipping at `0x12000`. Shipping skips Profile counter calibration, mounts the secondary utility drive and allocates `0x23000` bytes before platform startup. | Verify the full start and shutdown sequence with the retail DVD mounted. |
| Shell · diagnostics and worker | [Shipping at `0x1202e`](m2-integration.md#real-math-and-async-startup) skips Profile error reporting, sets x87 precision and starts the async worker before preferences. Shutdown at `0x12080` has no Profile error flush. | Compare worker scheduling, I/O and shutdown under game load. |
| Memory · platform | [Physical allocation](m2-physical-memory.md) at Profile `0x1856A0` and retail `0x12B400` requests the same size, base and alignment. Profile requests read-only protection (2), Shipping read/write (4). The native hook follows Shipping. | Verify the complete shell and map lifecycle under real allocation pressure. |
| Game state · saved games | [Shipping startup](m2-integration.md#game-state-startup-and-shutdown) at `0x123B30` reserves the header and allocator without Profile's allocation log. Both temporary file slots use the secondary utility drive. | Verify temporary writes under real texture pressure and restore an actual checkpoint. |
| Campaign and simulation · physics | Eleven `game_seconds_to_ticks_round` cases agreed at an injected 30 Hz. Both [game ticks](../versions/02.09.27.09809/source/game/game.cpp#L589-L606) call `havok_update` between object update and movement. Mapped `hkWorld::simulate` calls collision then integration with the same step argument (Profile `0x392F70`, retail `0x311100`). | Compare contact order, FPU state and body state after one tick and after checkpoint restore. |
| Presentation · audio | Both binaries agree on [DirectSound initialisation](#directsound-initialisation). | Trace listener commits and compare PCM, pitch, levels and arrival times for a moving source. |
| Presentation and input · input and renderer | Four synthetic controller slots agreed on null disconnected state and a 72-byte connected stride. Profile has an extra direct keyboard update call. Both [frame paths](../versions/02.09.27.09809/source/main/main_render.cpp#L393-L401) order frame begin, texture camera, player and nonplayer windows, postprocessing and frame end alike. | Measure the first menu response tick, NV2A output and independent player views. |
| Networking and social · session management | The [admission difference](#build-and-admission-results) persists. [Local ranking and candidate results](#matchmaking-client-checks) agree. | Exercise search, joins and play separately on System Link and Blam-Network in both peer directions. |

### Map and save evidence

Both original [cache header checks](../versions/02.09.27.09809/source/cache/cache_files.cpp#L193-L269)
accepted the 30 retail headers and nine additional multiplayer headers
from three local TDATA packs. All 39 passed the separate build-string check.
All 18 active shared-cache dates for those nine maps agree with retail.
Both binaries rejected seven synthetic faults in copies of the main menu
header covering the head and foot signatures, version, negative and
excessive sizes, scenario type and name length. The probes entered after
the clock read and omitted Profile error logging. Actual DLC loading and
title update requirements remain open.

Both binaries report utility slot capacities of 180, 520, 80, 80, 280
and 280 MiB in slot order and 256 KiB limits for asynchronous reads and
writes. On a warm start, [sep27 Profile](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L492-L531)
compares every valid slot header with the DVD and checks shared dates for
non-shared slots. Shipping checks the slot index at `0x213C1A`. Only slot 1
(campaign shared) reaches the DVD read at `0x213C5B`. The other five jump
to the next slot. Slot 1 skips the shared-date loop.

A local x86 replay of the retail branch from `0x213C12` to `0x213CF5`
supplied the header result and DVD read result for each of the six indices.
An invalid header cleared the current slot in every case. With a valid
header, a failed DVD read or mismatched checksum cleared only slot 1.
Matching checksums kept all six. This isolates discovery from actual
I/O and from dependency checks when copying a new map.

Of three local UDATA auxiliary saves, only `02.09.27.09809` passed both
binaries' [build-string check](../versions/02.09.27.09809/source/saved_games/game_state.cpp#L1027-L1036)
at header offset `0x108`. September 23 and 26 failed. Six distinct player
profiles were 500 bytes each. Both readers request 480 bytes of profile
data. Save validation, scenario and options checks and actual restore
remain unverified. Use disposable copies and keep all player data local.

### Matchmaking client checks

Both original binaries passed the [client cases](m0-network-services.md#client-cases)
for 7,500 pairwise XP deltas, 50 level entries, 49 demotion midpoints
and 36 candidate comparisons. Bandwidth, matchmaking, seeker, leaderboard
and seven built-in hopper records agreed with the isolated sep27 source.
Both hopper probes returned null for the UI tag lookup. These cases do
not recover historical service playlists or establish live matchmaking.

Use each binary's own in-memory fields in
[compare_available_matchmaking_sessions](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L965-L1002).
Profile reads `desirability` and `skill_level_difference` at `+0x200`
and `+0x204`. Shipping reads them at `+0x1F8` and `+0x1FC`.
An in-memory offset difference alone cannot establish a wire format change.

### DirectSound initialisation

The two linker maps resolve the setter names in
[platform_sound_initialize](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L425-L494)
at Profile `0x294590` and retail `0x21E4B0`. Both support sep27's call
order. Kirk's [driver reconstruction](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/sound_driver_initialization.cpp#L114-L137)
labels rolloff and Doppler in reverse.

| Operation | Profile call | Retail call | Value and application | Retail destination and dirty bit |
| --- | --- | --- | --- | --- |
| Distance factor | `0x294667` | `0x21E556` | 3.048 immediate | `+0x68`, `0x08` |
| Rolloff factor | `0x29469E` | `0x21E572` | 0 immediate | `+0x6C`, `0x10` |
| Doppler factor | `0x29475B` | `0x21E5FA` | 0 deferred | `+0x70`, `0x20` |
| HRTF selection | `0x294760` | `0x21E5FF` | Light four-channel | Separate mode call |

These are static observations. Trace the fields through the mixer and keep
the [engine's per-source Doppler calculation](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L2294-L2304).
Verify that the device does not apply a second shift. The
[MCPX requirements](phase-1.md#mcpx-audio-through-sdl3) remain in force.
