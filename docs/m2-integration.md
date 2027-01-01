# M2 engine integration

**Build the desktop game from [TU 1.5 Debug](phase-1.md#establish-the-reference).**
The [R3 audit](m0-retail.md#r3--tu-behaviour-with-retail-data) exercises the
TU executable with retail data. Both desktops in native Debug compile the
[entry unit](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp#L51-L126)
and run LLD. Missing definitions prevent a game executable. Track the remaining [work packages](phase-1.md#m2-work-packages).

## Native game target

Use the [desktop prerequisites](m1-desktop-host.md#build-and-run) and LLVM
tools on PATH, including `llvm-nm`. Use `python3` and OpenSSL 3 development
files for i386 (`libssl-dev:i386`) on Linux. The [driver](../port/build.py)
builds pinned SDL3 and checks the x86 ABI. Run from the repository root.

| Command | Result |
| --- | --- |
| `python port/build.py game --report-only` | Compile all 810 TU units for x86 and record diagnostics. Attempt the link only when the original entry compiles. Never install an executable. |
| `python port/build.py game --report-only --check-release` | Run the Debug inventory, then compile TU and attempt the Release link in a fresh directory. Run the isolated caller tests in both modes. |
| `python port/build.py game --report-only --previous previous.json` | Compare the same configuration, source list, platform, tools and flags. Save the earlier report separately. |
| `python port/build.py game` | Require complete compilation, linking and x86 inspection before installing the game beside SDL3. Currently fails with missing definitions. |

CI also checks the same TU sources with `-O2` and `NDEBUG`, without `DEBUG`,
`ASSERTS_ENABLED` or `HK_DEBUG`. Compare the Release totals and additional
blockers in the log. The Release link reports unresolved symbols separately
and fails the check on unexpected linker errors. Only Debug contributes to
`native-game.json`.
Release exercises timing, checkpoints, audio, render decisions, profiles,
playlists and queued I/O with synthetic data. A failed seek must leave the
buffer unchanged in both modes. Only Debug emits the TU diagnostic and
tests its read-only page assertion. Both builds exercise the [entry and
restart](#tu-entry-faults-and-restart) in isolation. Neither links the full game.

Run `python port/tests/check_tu_sanitizers.py` for the separate optimized
x86 input checks. Linux uses AddressSanitizer and UndefinedBehaviorSanitizer
with the Clang runtime for i386. The Windows CI toolchain uses UBSan traps
because its LLVM archive lacks the i686 runtimes. Keep test assertions
active in these probes. The [shared TU assertion stand-in](../port/tests/tu_probe_assert.h)
checks its arguments during the ordinary run. The instrumented run omits
that check outside Debug so the fixture can verify the same result without
it. Fixtures with explicit assertion modes retain those modes.
Both runs include the [ranking replay](m0-network-services.md#tu-debug-ranking-and-playlists).
Repeat failures locally for diagnostics.
These tests exercise isolated operations. Repeat the checks on the linked
game and verify hardening on the final packages.

### Reading the native report

1. Open `build/port/windows/native-game.json` or `build/port/linux/native-game.json`.
   CI publishes `native-game-Windows-x86` and `native-game-Linux-x86`.
   Check `revision`, `configuration` (`tu15_debug`) and `flags`. The
   [driver](../port/tools/native_game.py) uses the [March 2007 manifest](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json)
   and [TU tree](../versions/02.09.27.09809_TU1.5/source). Its C++ units
   retain `_XBOX`, `DEBUG`, `ASSERTS_ENABLED`, `HK_DEBUG` and
   `COMPILING_ROCKALL_LIBRARY`. Only the manifest’s zlib group gets
   `Z_PREFIX`, `DEF_MEM_LEVEL=8` and the TU aliases for `zlibVersion` and
   `zError`. The driver checks the resulting `z_deflate`, `z_inflate`,
   `blam_zlibVersion` and `blam_zError` definitions in the x86 objects.
   The [TU read test](../port/tests/tu_reads.cpp) uses the original fixed pool,
   compressor and decoder to check a round trip and a successful retry
   after a failed read. Native callers receive a byte count only on success.
   Linux moves enum definitions from this same tree into a temporary
   prefix to preserve the original declarations.
2. Count complete i386 objects in `objects` that correspond to `units`.
   Exclude the host services, including the [physical page services](m2-physical-memory.md).
   No September code, replacements or partial definitions contribute to
   the [progress table](../README.md#native-compilation).
   Inspect `blocked` for each first error and `causes` for common dependencies.
3. Inspect `link.unresolved` by exact linker name. Each entry lists the
   compiled callers, a readable label and candidate definitions from the
   TU source. A candidate can be blocked or have a different signature.
   For example, the entry still needs `rasterizer_preinitialize`. It
   resolves [`main_loop`](#tu-main-loop) and [`system_debug_memory_internal`](#tu-debug-memory).
   CI rejects newly missing [entry symbols](../port/tests/tu_entry_gaps.txt)
   by exact spelling, a blocked entry, a duplicate symbol or an unexpected
   linker error. Remove recovered names after checking both reports.
   Only a successful game link satisfies M2.
4. Review `changes` per path. If either link was blocked or had unexpected
   errors, `changes.unresolved` is `null`. Even between link attempts,
   a missing caller can hide a dependency. The `runtime` field
   remains untested until the linked game runs.

The [first TU links](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52145663410)
reported 1,730 unresolved symbols on Windows and 760 on Linux. The entry
object referenced 18 and 9 of those names respectively. The nine additional
Windows names belong to the allocation switches. Linux discards unused
sections, so a missing name can disappear without a provider.

### TU entry and shell

`python port/build.py game --report-only` runs a [separate test](../port/tests/tu_entry.cpp)
with the complete TU entry, [shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L47-L107),
[physical memory](m2-physical-memory.md) and native launch and code page objects.
The game link runs first. Test observers never resolve game dependencies.

- The desktop loader protects code. [Windows](../port/src/windows/code_pages.cpp)
  and [Linux](../port/src/linux/code_pages.cpp) verify the live mapping and
  report the executable bounds to the original nonheap tracking call.
  Failure exits before device initialization. TU’s halt path needs those
  devices. This covers the game image only. Xbox module enumeration and the TU
  tracking database remain separate checks.
- The [launch service](../port/src/xbox/title_launch.cpp) reads
  `OPENH2_LAUNCH_TITLE`. Only the exact `XDEMOS` title selects `xdemo `.
  A title of 3,071 bytes fits with a terminator. A 3,072-byte title fails.
  The next platform initialization clears the previous command line.
  The entry links the complete [TU cseries object](../versions/02.09.27.09809_TU1.5/source/cseries/cseries.cpp).
  This includes the original string helpers, assertion display in Debug,
  page protection, startup and disposal. The test observes the two empty
  thread lifecycle hooks, profiling and memory tracking. The file worker
  uses the TU thread and wait calls. The [desktop mount](#tu-storage-remount)
  makes the configured directory available before cseries opens the
  secondary drive. The entry test supplies console language and region
  inputs and observes the stack dump request.
  The native game still needs those platform settings and diagnostics.
- The test records startup and disposal order. Failed rasterizer readiness
  skips the loop. A C++ exception in the test loop enters a returning halt
  callback when `g_catch_exceptions` is true. Hardware faults stay with
  the OS. TU crash reporting, minidumps, the real halt and loop, and a
  full restart with live services remain unverified. The test checks
  disposal in a `system_exit` observer and requires its completion message.
  The [TU implementation](../versions/02.09.27.09809_TU1.5/source/cseries/cseries_windows.cpp#L71-L74)
  calls `main_halt_and_catch_fire` even on a successful exit.
- The original `XMemAlloc`, `XMemSize` and `XMemFree` switches route all
  256 allocator IDs. The entry test links the [TU shell sound allocator](../versions/02.09.27.09809_TU1.5/source/sound/sound_xbox_shell.cpp)
  and observes the voice and default recipients. It checks the entire
  attribute word, pointer and byte count. The restart test links the
  [native default allocator](../port/src/xbox/xmem.cpp) and checks the
  [TU voice pools](#tu-voice-memory) while the map stage is live.

The [native declarations](../port/include/xbox/tu_shell.h) follow the
TU callers. Run `python tools/match.py -v tu15_debug -u shell/shell_xbox.cpp --asm shell_platform_initialize`
to check the 0xC00-byte launch buffer and zero success and title values.
Repeat with `--asm XMemAlloc` for bits 16–23 and `-u cseries/debug_memory.cpp --asm xbox_allocator_type`
for the ID table. DirectSound uses `0x82`, XVoice `0x89` and XHV `0x8A`.
The shell forwards the whole word. The TU sound allocator reads object
type in bits 0–12, alignment in bits 24–27 and the zero-fill flag in bit 30.
The local executable replay verified that DirectSound object 1 uses 204 bytes
of [runtime state](#tu-runtime-state) at 16-byte alignment. The test runs
this allocation and disposal inside the sound observer. Reusing the block
for a 17-byte request clears all 204 bytes only when requested. Other
objects go to the default allocator.

In Release, [debug_memory.h](../versions/02.09.27.09809_TU1.5/source/cseries/debug_memory.h#L40-L42)
routes the default calls directly to `XMemAllocDefault`, `XMemFreeDefault`
and `XMemSizeDefault`. Their TU map symbols end in `@8` for two four-byte
arguments. The Debug test still observes the tracking calls. DirectSound
objects other than object 1 reach the same default service in either build.

The TU executable replay checked each upper byte with simulated heap and
physical page services. Bit 31 selects physical memory. Ordinary requests
pass the byte count to the heap with zero-fill selected by bit 30. The
desktop heap records the requested count for size queries. The replay
verified forwarding of the supplied heap size. Actual Xbox heap rounding
remains unverified.

For [physical requests](m2-physical-memory.md#independent-physical-allocations),
bits 28–29 select read-only, uncached writable, writable or write-combined
access respectively. Alignment code zero asks for a page. Codes 2–15
request a power of two in bytes. Code 1 asks for a range below 16 MiB
through `XPhysicalAllocEx`. The port requests exact cached guest addresses
in that range, skipping existing mappings. The restart check exercises
all four protection choices and all 16 alignment codes with the stage
map live. It verifies release and rejection when the full 16 MiB cannot
fit. With bit 30 set, the TU executable cleared the requested bytes
on a simulated physical allocation. Fresh host mappings already supply
zeroed pages, including for read-only access. Physical device access and Xbox kernel placement remain unverified.

### TU debug memory

The [Debug test](../port/tests/tu_debug_memory.cpp) in
`python port/build.py game --report-only --check-release` links the full
[TU tracker](../versions/02.09.27.09809_TU1.5/source/cseries/debug_memory.cpp#L1159),
constant pool, hash table, runtime state and native allocation services.
It supplies the clock and OS byte counts and observes thread startup and
profiling. Release callers keep the original macros and skip tracking.

In the TU executable replay, available memory fell from 4,096 to 3,072
bytes. The engine had already counted 128 on the heap and 256 outside it.
Only the remaining 640 became an exit record. The desktop test produces
those totals with `debug_malloc` and `XMemAlloc_Internal`. A worker allocates
and frees another block without entering the main thread’s totals. A TU
replay of all 256 IDs identified the named allocators at 0x80 through 0x8D.

The test checks two reports in a temporary private utility directory.
The [file service](../port/src/files/utility_drive.cpp) opens only
`heap_dump.txt` for this request. Without a mount it returns no file.
Native builds keep reports local and exclude them from upload.

After client allocations are freed, `cseries_dispose` drops the exit
record on a normal shutdown. A rejected or interrupted shell can skip
that call. On desktop, when `system_exit` returns, the Debug entry calls
`debug_memory_manager_dispose` to release any remaining exit records,
the tracking table, strings and reserve. It refuses to release the table
while a client still owns a block. A new launch samples the clock and
memory again.

The same test links the callable TU entry and shell for nine launches.
It checks the executable, runtime buffer, caches and game state backup
through normal exit, readiness rejection and five caught faults.
The [shell test](../port/tests/tu_shell_calls.h) holds a game state file
open and selects faults during error and sound startup, the loop and
sound disposal. A propagated loop exception leaves cleanup to the caller before a final
normal launch. The test observes halt calls and supplies device and
loop callbacks. Repeat the worker checks with real halt handling
in the linked game.

### TU system services

The [system test](../port/tests/tu_system.cpp) uses the same TU system and
[memory](m2-physical-memory.md#system-pages) objects as the game link.
Run `python port/build.py game --report-only --check-release`. It exercises
tracked and aligned allocations, both date formats, the original user name,
memory counters and exit. For example, a 4,097-byte allocation with four
alignment bits uses 12 KiB of writable pages including alignment space.
The local TU executable replay confirmed this size with simulated OS calls.

[Windows](../port/src/windows/system.cpp) and [Linux](../port/src/linux/system.cpp)
supply a wrapping millisecond clock, local time and local debug output.
The desktop memory counters saturate at the signed 32-bit limit. Changes
above that limit are invisible to the TU memory tracker. The test supplies
the tracked byte counts in Debug. Actual tracking still needs the memory
manager. Release leaves these counters zero.

The TU executable reached `main_halt_and_catch_fire` for success and error.
The native test counts both calls with a returning observer. The entry test
keeps its own exit observer to inspect disposal. The real halt, crash capture
and restart still require [linked startup](m2-physical-memory.md#fatal-startup).

### TU thread services

The [TU thread unit](../versions/02.09.27.09809_TU1.5/source/cseries/threads_windows.cpp)
uses [desktop services](../port/include/xbox/tu_threads.h) for the same
calls it makes on Xbox. Windows uses the system APIs directly.
[Linux](../port/src/linux/threads.cpp) uses recursive pthread mutexes,
manual-reset events and bounded semaphores. An event wakes all waiting
threads and stays set until reset. A zero timeout checks the count under
the lock. The worker can poll an unset event without entering a timed
wait while holding the disc lock. Releasing the semaphore returns the
previous count under the same lock that updates it. A failed wait or
abandoned mutex stops the native caller even with assertions disabled.
The test observes the abandoned result at the service boundary.

The original async caller requests a 16 KiB stack and above-normal priority.
Linux checks that its default thread stack covers the request and asks
for a lower nice value. The OS can decline the priority change. A successful
yield on Linux does not establish that another thread ran.

Run `python port/build.py game --report-only --check-release`. The
[thread test](../port/tests/tu_threads.cpp) checks main thread identity,
the 150-task limit, timeouts, recursive locking and two workers across
two initialisation cycles. It waits for both workers before closing their handles.
Closing a thread handle alone lets it continue running. The [TU file
worker](m2-file-reads.md#tu-worker-order-and-shutdown) drains and joins
before releasing its locks. The [entry checks](#tu-entry-faults-and-restart)
use this worker through shutdown and restart. Repeat under game load with
files, tags and storage active.

### TU runtime state

The entry test links the game’s [runtime state](../versions/02.09.27.09809_TU1.5/source/cseries/runtime_state.cpp),
[buffer provider](../versions/02.09.27.09809_TU1.5/source/cseries/runtime_state_windows.cpp)
and CRC objects. The TU shell owns one zeroed, page-aligned `0x23000`-byte
buffer. An initial three-byte allocation followed by 204 bytes at 16-byte
alignment consumes 220 bytes. The executable replay confirmed the offsets
and Debug tracking order with simulated OS calls. Native tests observe the
tracking calls.

The sound observer calls [runtime_state_data_new](../versions/02.09.27.09809_TU1.5/source/cseries/runtime_state.cpp)
with the [TU sound manager](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp)
name, count and record size. A local TU executable replay with simulated
cache and preference services reached playback controller startup with
384 records of 188 bytes. The first handle was `0xef730000`. Reusing
the slot after deletion gave `0xef740000`. The desktop test checks both
handles through the full [data array object](../versions/02.09.27.09809_TU1.5/source/memory/data.cpp).
Its buffer offsets reflect only the test allocations.

The sound record includes the [platform effect declarations](../versions/02.09.27.09809_TU1.5/source/sound/platform_sound_effect_definitions.h).
Linux needs the effect type's width before it can compile the record.
The native declaration reserves four bytes before the twelve parameters
in the [TU effect layout](../versions/02.09.27.09809_TU1.5/source/sound/platform_sound_effect_postprocess_xbox.cpp#L33-L44).
It assigns no effect values.

Debug checks readability when creating a datum. [Linux](../port/src/linux/code_pages.cpp)
reads the current process mappings. Windows supplies the existing API.
This is a diagnostic snapshot. The caller still owns the memory and its
lifetime. Memory pools and the complete sound manager need separate checks.

`shell_dispose` normally frees the buffer before `cseries_dispose`.
Rejection and a returning halt can skip that call. The native entry therefore
asks `runtime_state_shell_dispose` to release any remaining buffer before
popping the game stage. The original routine checks for an existing buffer.
With exception propagation enabled, the caller keeps cleanup responsibility.

### TU sound manager startup

The native [DirectSound header](../versions/02.09.27.09809_TU1.5/source/sound/sound_dsound_xbox.h)
uses the existing forward declaration for callers that only pass a pointer.
The [startup test](../port/tests/tu_sound_startup.cpp) isolates the TU
[manager's original startup and disposal functions](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp#L228-L344).
Run `python port/build.py game --report-only --check-release` for both builds.

In a TU executable replay with an empty runtime buffer, the manager and
its channels and sound sources used 77,448 bytes. The playback controller,
looping sound, effect and voice arrays and the default controller brought
the total to 112,572 bytes. The [default preferences](../versions/02.09.27.09809_TU1.5/source/sound/sound_preferences.cpp)
give 36 mono, 36 stereo and one codec channel with 51 voices. A failed
platform start leaves both counts at zero. Both outcomes take a reference.
After two starts, only the second release tears down the arrays.

The test runs both cases with the [TU sound cache](../versions/02.09.27.09809_TU1.5/source/cache/xbox_sound_cache.cpp).
`sound_cache_new` takes 192 pages of 16 KiB from the high end of the game
stage and makes them read-only. The first release keeps the allocation.
On the last release, the original `sound_cache_delete` clears the pointer
but leaves its journal entry live. The native path calls `physical_memory_free`
before clearing it so the [game stage](m2-physical-memory.md) can pop cleanly.
The stage pop restores the space.

The [TU console](../versions/02.09.27.09809_TU1.5/source/main/console.cpp)
keeps its status list across restarts. Registering the same four sound
lines again clears their links before appending them. The native cache
registers them once. The test adds another line after a failed device
start, restarts sound and checks both directions of the list.

The test supplies a seed and simulates platform sound calls. The entry test
still observes sound calls. Check streaming, a live clock and device, and
restart in the linked game before accepting [audio output](m0-mcpx.md#tu-debug-audio-decisions).

### TU cseries checks

Run `python port/build.py game --report-only --check-release`. The
[entry test](../port/tests/tu_entry.cpp) uses the original `cseries_initialize`
to request threads, initialize profiling, turn off profiling and request
the secondary drive. Without a utility directory the secondary mount fails.
Startup continues with temporary font files and map slots. On a normal shutdown `cseries_dispose` releases
exit-only tracking in Debug and calls the empty thread disposal hook after runtime disposal.

The [console constants](../port/include/xbox/tu_cseries.h) follow a local
TU replay. Language inputs 1 through 8 select English through Traditional
Chinese. Input 9 and the default select English. Region inputs 1, 2, 4
and `0x80000000` round-trip through the four TU regions. The test supplies
Japanese and Japan to check the original lookup and suffix.

In the same replay, formatting five digits into five bytes returned
`NONE` and kept four digits and a terminator. Six bytes held all five
digits and the terminator. Linux adapts the host formatter’s length
result to the TU convention. The test checks capacities 1 through 7.
Platform locale selection and other format conversions need separate checks.

### TU entry faults and restart

Run `python port/build.py game --report-only --check-release` to exercise both modes.
The driver builds one extra [entry test](../port/tests/tu_entry.cpp) per mode.
Only the extra copy of [the TU entry](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp#L51-L126)
has a callable name. Debug runs 18 launches in one process. Release runs
the occupied-page case in a separate process before the other 17 launches.
The game inventory and the standalone launches still use the original
entry object. Between launches the driver resets its observations and changes
the launch title. It leaves the game's command line and memory state intact
for the next launch to check.

| Input | Observed result |
| --- | --- |
| A page already occupies the reservation | Debug catches the exit request from assertion 173 and checks the original byte. Release terminates before shell startup. The parent checks the exit status, diagnostic and confirmation that the page is intact. |
| Readiness rejected | No input, sound, loop or normal shell teardown. The entry releases runtime state and the reservation. |
| Throw in `errors_initialize` | The returning halt releases runtime state without starting a worker. The next launch starts normally. |
| Busy second game state file or allocation failure | The shell releases partial allocations. Debug rejects a missing backup. Release runs one page short of the required buffer. Both retry after the stage is popped. |
| Throw in `sound_initialize`, `main_loop` or `sound_dispose` | The halt observer sees the exact last call. A returning halt skips any remaining shell disposal. The entry releases runtime state and the reservation. |
| Throw in the loop with `g_catch_exceptions` off | The exception propagates without a halt, stage pop, release or exit. The caller disposes game state, drains the worker, unmounts storage and releases runtime state, the outstanding stage and the reservation before launching again. |
| Repeat normally after each case | The title, call order, code mapping and memory protections are checked again. Sixteen launches reach the successful exit observer in each mode. |

The [shell test](../port/tests/tu_shell_calls.h) calls the original
`tag_files_open` after font startup, flushes preferences and queues a callback
followed by a text read. The callback returns `_async_completion_retry` until `errors_dispose`, a
readiness rejection or the selected fault. It then checks that the disc
and the same runtime buffer are still available. On normal exit font
disposal waits for the read before freeing the pixel storage. The worker
must finish and its handle must close before the next launch. Debug also
checks this at the runtime deallocation call.

The TU executable with simulated services created the thread before
preferences. On normal exit it closed the thread, semaphore and both
mutexes after font disposal and before releasing runtime state. On
rejection it skipped shell disposal. Desktop shutdown also drains the
worker on rejection or a returning halt so no callback outlives the buffer.
On a propagated exception the caller also owns the mount. The Debug
reservation test releases its mount after catching the early exit request.
Debug runs the original [assertion display](../versions/02.09.27.09809_TU1.5/source/cseries/cseries.cpp#L157-L216).
The test observes most shell services, the halt, the stack dump request and `system_exit`.
See [fatal startup](m2-physical-memory.md#fatal-startup) for the comparison and
the outstanding linked-game test.

### TU memory pools

Both desktop builds keep the TU [pool layout](../versions/02.09.27.09809_TU1.5/source/memory/memory_pool.cpp).
The 16-byte block header precedes the 16-byte block record.
`memory_pool_get_block_size` includes both in the reported size. A
17-byte request therefore costs 64 bytes after alignment. Dropping the
header in Release changed the charge to 48 bytes and moved the next block.

This affects the space available to objects, constant pools, UI,
voice and compression. Runtime state and game state can also supply pool
storage. The original allocation and free fills stay in both desktop
builds. Release keeps its own assertion policy.

Run `python port/build.py game --report-only --check-release`. The
[read test](../port/tests/tu_reads.cpp) supplies an aligned 208-byte
buffer. TU places the two payloads at offsets 96 and 160. The test
compares the offsets, sizes, initial contents, exhaustion and recovery
with tracking enabled and with the voice pool settings. It then runs
the compression checks. This does not exercise every pool owner. Repeat
with the live owners through map changes and shutdown.

### TU voice memory

The desktop game build compiles the complete [TU voice unit](../versions/02.09.27.09809_TU1.5/source/networking/online/voice_xbox.cpp).
Both voice allocator IDs now resolve. The [restart test](../port/tests/tu_voice.cpp)
isolates the original voice memory functions and map configuration tests.
It links the TU shell, physical memory, pool and texture allocator objects.
It supplies an initialised voice interface, observes engine requests and
backs texture cache requests with test pages. The chat pool uses its
original map allocation.

| Map configuration | Observed allocation |
| --- | --- |
| Offline campaign or co-op | No voice pool. |
| Multiplayer | 491,520 bytes for chat. |
| Online campaign or co-op | 399,360 bytes for voice mail when the Y menu opens. |

Run `python port/build.py game --report-only --check-release`. The test
fails a menu allocation, closes and reopens the menu, then returns to
multiplayer. A zero-byte voice request becomes 512 bytes. The pool reports
544 bytes including the TU header and block record. Freeing the blocks
restores capacity. Each map stage must release its pages before returning.

Voice processing masks floating-point exceptions. On return, TU clears
exception state and restores [game precision](#tu-math-precision).
The test checks the control words around these calls. Actual devices,
mixing, chat, texture cache eviction and transitions in the linked game
still need verification.

### TU math precision

The [shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L57-L62)
calls [real_math_initialize](../versions/02.09.27.09809_TU1.5/source/math/real_math.cpp#L141-L173)
between errors and async startup. The [entry and restart checks](../port/tests/tu_shell_calls.h)
run the TU math object. They inspect x87 at the call to
`periodic_functions_initialize` and observe disposal at
`periodic_functions_dispose`. The [clock test](../port/tests/tu_time.cpp)
links the periodic functions too. Both tests link the TU matrix routines.

In the pinned TU executable, five initial control states gave 53-bit
precision and round-to-nearest on x87. SSE kept its own rounding mode.
The [desktop reset](../port/include/xbox/tu_fpu.h) writes only x87
because a desktop runtime can also change SSE settings. Debug unmasks
invalid operations, division by zero and overflow on x87 and SSE.
Release masks x87 exceptions and leaves the incoming SSE state alone.

Run `python port/build.py game --report-only --check-release`. The
clock test starts x87 rounding down, SSE rounding up and a pending SSE
precision flag. Only Debug clears that flag. It restores the usual SSE
rounding before exercising the clocks. This checks startup and reset.
Check precision again around live simulation, voice and physics calls.

### TU main loop

The native target compiles the [TU main unit](../versions/02.09.27.09809_TU1.5/source/main/main.cpp)
including `main_loop` and `main_halt_and_catch_fire`. The exception and
stack walk headers now leave Xbox register state to the Xbox build.
The native halt path skips the developer crash upload. Compilation
exposes further dependencies. Real frame services, stack capture,
exception handling and termination still need verification.

Run `python port/tests/check_tu_loop.py` locally with the pinned TU
executable. The [desktop test](../port/tests/tu_loop.cpp) runs under
`python port/build.py game --report-only --check-release`. Both checks
observe the calls from startup through one frame and shutdown. The
desktop test isolates the original loop functions and supplies the
subsystems they call. Each case requests exit at the end of the frame.

| Case | Expected behaviour |
| --- | --- |
| Paused shell | Update input, saves and cache work. Skip the world update and presentation. |
| Pregame | Update the pregame simulation, send, clear rumble, render and submit sound. |
| Active simulation | Pass the supplied tick count and elapsed time through controls and game update before sending. |
| Console halts world time | Pass zero world time while the interface still gets the elapsed shell time. |

The test supplies a shell interval of 0.125 seconds and a distinct game
time response to check argument routing. Release omits the seven Debug
memory samples. No device, command service or network peer runs in the
test. Compare actual tick results, presentation and shutdown in the
linked game.

### TU profile records and completion

Run `python port/build.py game --report-only` for the [desktop x86 test](../port/tests/tu_profiles.cpp).
Run `python port/tests/check_tu_profiles.py` with the [pinned local TU executable](m0-retail.md#repeat-the-tu-checks)
for the [same 13 results](../port/tests/check_tu_profiles.py). Compare all
480 bytes of each profile, including the unused bytes, together with the
return values, last error and order of storage calls.

[Player profiles](../versions/02.09.27.09809_TU1.5/source/saved_games/player_profile.cpp#L50-L174)
use 16-bit names. Both tests start the local random seed at 42, create
`Test Ω` and find it as `test Ω`. This checks ASCII case folding alongside
a non-ASCII character. A new profile clears the guest flag and starts
with four empty difficulty slots. The [guest builder](../versions/02.09.27.09809_TU1.5/source/saved_games/player_profile.cpp#L338-L389)
names the record Guest. Initialising the default alone leaves the name empty.

| Operation | TU result |
| --- | --- |
| Blocking read or write | [Wait for completion](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L1014-L1051) only after the queue accepts the request. Ask to idle sound while waiting. A failed completion sets the last error. A successful retry leaves that error set. |
| Nonblocking save | Return with the caller's buffer and completion still pending. Both save paths reject `NONE` without queuing. |
| Initial write fails | Report the failure, request deletion of the new slot and return `NONE`. |
| Read fails after filling the temporary buffer | [Skip the copy but still run fixup](../versions/02.09.27.09809_TU1.5/source/saved_games/player_profile.cpp#L391-L425). Terminate the existing name, reset an invalid subtitle setting and [clear invalid appearance](../versions/02.09.27.09809_TU1.5/source/game/players.cpp#L5751-L5769). The old sensitivity of 9 survives. A successful retry loads 8. |

The test supplies enumeration, queue and completion in memory. The
desktop path uses the [native Unicode routines](../port/src/text/unicode.cpp)
with TU's [bounded copy](../versions/02.09.27.09809_TU1.5/source/text/unicode.cpp#L181-L191).
The generated definitions belong to the test only.

### TU local playlist lookup

[Saved game startup and shutdown](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L228-L277)
call the original playlist unit. Each [playlist entry](../versions/02.09.27.09809_TU1.5/source/saved_games/playlist.h#L30-L38)
stores the [map ID](../versions/02.09.27.09809_TU1.5/source/main/levels.h#L18-L24)
by value. The native compilation needs its complete definition on Linux.

The [worker check](../port/tests/tu_reads.cpp) adds a local playlist to
the menu cache under the name of an existing profile. With no destination
buffer, [playlist_get_by_name](../versions/02.09.27.09809_TU1.5/source/saved_games/playlist.cpp#L74-L116)
looks up the index without reading the record. The two lookups must return
different file types. Removing the playlist must leave the profile readable
on both visits to the menu.

The [offline list](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_playlist_listing.cpp#L225-L245)
enumerates local playlists and calls [playlist_get](../versions/02.09.27.09809_TU1.5/source/saved_games/playlist.cpp#L67-L72)
to cache their names. Online matchmaking uses its own hopper loader.
The desktop worker reads the 89,272-byte local record into temporary heap
storage and checks the signature, entry count, engine indices and string
bounds before copying it to the caller. It checks only active entries.

The [disk checks](../port/tests/check_tu_reads.py) pair a profile with
a same-named playlist using the German dashboard prefix. Read empty and
100-entry lists. Reject a short destination, damaged files and invalid
fields in the last entry and language. Leave the destination and files
unchanged on failure and reopen the restored list. Local writes, linked
menu selection, map availability and playback remain open.

### TU profile I/O on disk

The same desktop command runs [the TU queue and callbacks](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L118-L247)
on the [TU file worker](m2-file-reads.md#tu-worker-order-and-shutdown). The [driver](../port/tests/check_tu_reads.py)
uses a generated disc and private temporary folders. It runs a new process
for each operation. [The test](../port/tests/tu_reads.cpp) supplies a same-name
metadata request and a generated 480-byte profile. The [native record](../port/src/saved_games/saved_game_io.cpp)
adds a 20-byte signature for this installation. Xbox signatures and existing
console saves are outside this test.

| Case | Observed result |
| --- | --- |
| Create, replace, read | Open `Test Ω` again by dashboard name. Sensitivity changes from 7 to 8 and all 480 bytes survive a restart. |
| Request one byte less than a profile | Both transfers fail. The read leaves the destination untouched and the next full read returns the original record. |
| A second writer claims the dashboard name first | The write reports insufficient space. Rollback leaves the other name intact with no pending profile or temporary file. |
| Truncated, changed or extended record | The worker rejects reads and replacement writes as corrupt and preserves the disk bytes. |
| Missing record | Both operations return the unknown error. The name survives and restoring the original record allows a retry. |

The [local replay](../port/tests/check_tu_profiles.py) also calls the TU
read callback with a simulated open failure and a failed transfer that
copies four bytes first. TU reports unknown (4) and corrupt (3) respectively.
The [original reader](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L1094-L1145)
leaves those four bytes in the temporary buffer. The desktop reader verifies
the record before copying any data. In both cases `player_profile_read`
skips the failed copy and fixes up the existing profile as described above.

The direct worker test follows the [TU creation sequence](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L620-L624)
through the full path, file reference and [native file creation](../port/src/files/file_references.cpp).
It checks file visibility before each case and after the queued work and
any rollback. The next case starts with the TU player profile calls.
Test campaign checkpoints separately.

### TU profile creation and retry

The [desktop check](../port/tests/tu_reads.cpp) calls
`saved_game_files_initialize_from_main_menu` with a simulated list of
string IDs. TU supplies the dashboard text and default profile. The test
sets the local random seed to 42 to repeat the colour and emblem choices.

1. Call [player_profile_new](../versions/02.09.27.09809_TU1.5/source/saved_games/player_profile.cpp#L50-L85)
   before the test installation can sign a record. The worker fails the
   write. TU reports the failure, removes the unfinished slot and returns
   `NONE`. Initialise the test key and retry the same name without restarting.
2. Reopen the saved profile in a new process. Change look sensitivity from
   3 to 7 through `player_profile_save_blocking`.
3. Restart again and change sensitivity to 8 with `player_profile_save_nonblocking`.
   Hold the worker lock to observe the pending write, then release it and
   wait for completion before reading back the profile.

After each process the [disk check](../port/tests/check_tu_reads.py) expects
one name and one record in the same slot. It compares all 480 profile bytes
against the [TU profile results](../port/tests/check_tu_profiles.py).
A local TU executable replay with simulated directory and queue services
confirmed deletion after a failed first write and reuse of the slot on retry.

### Interrupted profile saves

The [worker test](../port/tests/tu_reads.cpp) ends its own process after
the [storage service](../port/src/files/utility_drive.cpp) has flushed and
closed the temporary file, just before the rename. Only the isolated test
build includes this callback. The [driver](../port/tests/check_tu_reads.py)
checks publication in fresh processes.

The clock used to name temporary files can repeat after a restart.
`private_file_stage` tries up to 16 consecutive names, starting with the
current tick count. Each creation is exclusive. The writer skips an occupied
name only when it can verify an ordinary private file there. If no name
is available the save fails and the published record stays intact.
Profiles, variants and campaign records share this rule.

| Interruption | Required result on restart |
| --- | --- |
| Before publishing a new dashboard name | TU finds no visible slot and can create the same name in a new directory. |
| Twice before replacing a profile | TU reads the previous sensitivity of 7 each time and can save 8 again. The published bytes match the interrupted replacement. |

The isolated worker starts at suffix zero to reproduce a repeated tick.
The driver checks that retries preserve both abandoned replacements and
that 16 occupied names prevent campaign reservation. It removes its
temporary directory after the checks. These tests cover process
exit. Power loss and recovery through the live menu remain unverified.

### Deleting a saved profile

The [TU deletion caller](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L689-L752)
waits for pending work and removes the cached entry. The native menu
waits for any pending rename before reading the slot. It checks the entire
index against the current hard drive entry before adjusting controllers.
The storage caller checks it too, including during rollback. The
[storage service](../port/src/files/player_storage.cpp) uses the enumerated
directory and exact dashboard name. The [record reader](../port/src/saved_games/saved_game_io.cpp)
verifies the signed profile and its name before removing anything.
The desktop keeps the campaign in the [same slot](#tu-campaign-save-reads).
Deletion accepts a missing campaign, an empty reservation or a complete
locally signed record. An inaccessible or damaged companion leaves the
profile on disk. A new profile cannot publish its name over a leftover
campaign. A failed first write discards only its own unpublished profile.

The [TU menu caller](../versions/02.09.27.09809_TU1.5/source/interface/user_interface.cpp#L1850-L1875)
deletes the first of two generated profiles before checking all four controllers.
The [test](../port/tests/tu_reads.cpp) supplies controller services. Two slots
are signed out, the second has a default profile and the third has the surviving
profile. Only the third receives a new index. Its 480 bytes must stay unchanged
and the same profile must remain readable after restart. The
[driver](../port/tests/check_tu_reads.py) repeats deletion without a
campaign, with a reservation and with a signed checkpoint. It compares the
surviving name, profile and campaign after each restart. A local TU executable
replay with simulated storage and controller calls confirmed the call order,
index and profile copy.

An index with a different salt must leave the cache alone. Within a single
menu, TU reuses indices after deletion and callers must still apply the fixup.

The [TU menu callback](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_single_player_profile_select.cpp#L792-L797)
also requests deletion of corrupt profiles. The desktop service currently
preserves short or mismatched records on disk. TU drops the cached entry
after a storage error, so the profile can reappear on restart. M2.8 still
needs to verify explicit removal through that callback without affecting
other saves.

Removal hides the dashboard name first, removes the campaign if present
and removes the profile last. An interruption or later file removal
failure can leave unlisted data. The [worker test](../port/tests/tu_reads.cpp)
exits before each removal in turn. Before the first removal the next process
can still resume the campaign. Once the name is gone, creating a player
with the same name uses a fresh slot and leaves unlisted files untouched.
Repeat from the live menu on both desktops. Process exit does not establish
durability after power loss.

### TU saved game files

The desktop build compiles the entire TU saved game file unit. The
[thread service](../port/include/xbox/tu_system.h) supplies the ID used by
the metadata lock. Directory searches report unrecognised entries by
their virtual save directory. The [checksum helpers](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L918)
use the existing installation key for desktop records. They expect the
20-byte signature before the data. The queued profile format above still
puts it after the data. Console signatures remain unsupported.

The [metadata writer](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L1764)
needs an executable resource. A replay of the pinned TU executable with
simulated file operations requested a 4,096-byte `SaveImage.xbx` for each
of the nine variant types. Profiles and playlists requested no image.
The [audited retail executable](m0-retail.md) contains one exact copy at
file offset `0x444B18`. The [reader](../port/src/files/player_storage.cpp)
reads it from the mounted disc on demand and verifies its SHA-256 against
the TU image before the caller can write it. The build includes no image.

Run the desktop checks below for signature round trips, changed data and
missing or changed resources. Set `OPENH2_TEST_ISO` locally to check the
image on the reference disc. The isolated metadata check observes the
path and bytes. The [creation test](#tu-variant-creation) writes the image
to a temporary player drive and compares it with the disc.

### TU asynchronous saved game files

The full [TU file queue](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp)
now uses desktop file and saved game declarations in native builds.
The TU [auxiliary read callback](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L719-L844)
can yield between reading the header and reading the body. The
[desktop signature service](../port/src/xbox/secure_signature.cpp)
keeps one HMAC-SHA256 operation per request. The game carries a 32-bit
token. Windows uses BCrypt and Linux uses OpenSSL. Both use the same
installation key and first 20 digest bytes as local desktop records.

The [interface](../port/include/xbox/saved_game_signature.h) follows the
two saved game flag choices and cancellation calls in the TU queue.
The non-roamable flag is local to the port. Both choices require a mounted
installation key. This service cannot authenticate console or online data.
The initial failure value for metadata creation uses the TU definition
in [online_lsp_xbox.cpp](../versions/02.09.27.09809_TU1.5/source/networking/online/online_lsp_xbox.cpp#L41).

Run the desktop checks below. During remount, `check_saved_game_signatures`
interleaves two requests and compares both results with complete records.
It checks cancellation, failed updates, invalid handles and shutdown with
an unfinished request.

The [disk test](#tu-profile-io-on-disk) links the complete TU queue object
and runs its metadata updater for saves and renames. Only a virtual
`U:\<id>\profile` with a twelve-digit hexadecimal directory goes through
the [desktop profile service](../port/src/saved_games/saved_game_io.cpp).
The [write callback's file transfer](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L1147-L1194)
publishes the profile and its signature together. The worker checks the
existing dashboard name using [TU's localised prefixes](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L2340-L2346)
without consulting a menu that may have unloaded. A failed transfer returns
to the queue without retrying through generic file I/O.

The test stops if a profile takes the generic file path. M2.8 still needs
title transfers and live campaign recovery through their own callers.
Repeat profile selection and renaming in the live menu.

### TU variant reads

The [player drive](../port/src/files/player_storage.cpp) resolves the nine variant
filenames from TU's `saved_game_file_get_file_name`. For example, the virtual
`U:\000000000001\slayer` uses `000000000001.slayer` beside its dashboard name.
The [menu enumeration](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L1160)
selects the type and parses the localised prefix. The [queue](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L1094)
checks the 304-byte record and trailing 20-byte desktop signature before copying
the variant to the caller.

Run the [desktop checks](#native-game-target). The [worker test](../port/tests/tu_reads.cpp)
uses [generated records](../port/tests/check_tu_reads.py) with the same display name as
a profile. It checks a German Slayer prefix, incomplete, oversized and changed records,
an untouched destination on failure and recovery. The [blocking menu lookup](../versions/02.09.27.09809_TU1.5/source/saved_games/game_variant.cpp#L163)
accepts the valid Slayer entry and rejects a signed record with an invalid round
setting. The other eight types exercise transfer only. Repeat selection and play
through the linked menu with supported game types.

### TU variant saves

For a same-name edit, [TU's save callers](../versions/02.09.27.09809_TU1.5/source/saved_games/game_variant.cpp#L247-L287)
validate the settings before submitting the write. The [queue submission](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L2061)
checks the current menu generation and file type. The worker checks the engine,
previous signature, saved name and dashboard prefix under the player drive lock.
It replaces the record and signature together, leaving the dashboard untouched.

Run the [desktop checks](#native-game-target). The worker test saves a Slayer
score of 25 with the blocking caller and 50 with the queued caller, then
reopens the record after restart. A separate run stops the worker after
flushing a temporary file. The next process must see the old score and
retry without touching that temporary file. The other six types mapped by
[`game_variant_get_file_type`](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L1436)
use direct queued writes. Race and Headhunter remain read-only. Compare the
whole save folder after rejected writes and successful replacement.
Renaming and playing an edited variant in the linked game remain open.

### TU variant creation

[`game_variant_new`](../versions/02.09.27.09809_TU1.5/source/saved_games/game_variant.cpp#L102)
asks TU to reserve a slot, write the dashboard image and save the default
settings. The [player drive](../port/src/files/player_storage.cpp) keeps
the record and image private until the worker publishes the dashboard name.
For example, a new Slayer variant has `.slayer`, `.SaveImage.xbx` and
`.name` files with the same twelve-digit ID. Failed creation removes only
the unpublished files that the request created.

The [worker checks](../port/tests/check_tu_reads.py) use generated image
bytes only in the isolated test. They cover a missing image, an orphaned name,
an occupied image path, a failed first write, retry and reopening by name in another
process. With the local disc, the same Slayer creation and restart use the
verified retail resource. Repeat creation for all seven supported game types
in the linked menu, including failure and retry on each desktop.

### TU variant renames

The [queued writer](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp#L2061)
requires the new name to match the record and fit the menu field of 17 wide
characters, including the terminator. The [TU metadata updater](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L551)
creates a new slot and writes its image. The [player drive](../port/src/files/player_storage.cpp)
verifies the original files as for [deletion](#tu-variant-deletion) and holds
them open across callbacks. Only profiles need a campaign copy.

The desktop worker publishes the new record and dashboard name before
removing the original and updating the cached directory at the same index.
On failure before publication it discards the pending slot and keeps the
original. An interruption after publication can leave both saves visible.

The [test](../port/tests/check_tu_reads.py) renames a Slayer variant and
sets its score to 25. Check the name, score, image and signature after
restart. Reject an oversized name, a missing replacement image, an unknown
original image and a mismatched engine at the final transfer. The generated
case starts the successful rename without an old image. The local disc case
verifies both images. Repeat in the linked menu with all writable types,
language changes and interruption between publication and removal.

### TU variant deletion

The [menu deletion path](#deleting-a-saved-profile) also handles variants.
For example, deleting a Slayer variant must leave a profile with the same
display name intact. The player drive holds the enumerated slot open and
checks the dashboard name, local signature, engine, filename and variant
name. A missing image is allowed. A present image must match the TU resource
before the drive removes the dashboard name, image and record in that order.
If verification fails, TU still removes the cached entry. The files remain
available for discovery on restart.

The [caller tests](../port/tests/tu_reads.cpp) reject stale, default,
out-of-range and wrong-type selections before controller updates. The
[driver](../port/tests/check_tu_reads.py) checks a damaged record, signed
records with mismatched identities, an unknown image and deletion without
an image. The local ISO case includes the verified image. Both paths check
the surviving profile after restart. Repeat deletion and recovery in the
linked menu on both desktops, including interrupted removal.

### TU profile renames

When the requested name differs, the [TU writer](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files.cpp)
locks the menu's shared buffer before submitting the save. The
[metadata updater](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp)
releases it after updating the directory or cleaning up a failed rename.
On desktop the worker can stop before it accepts the request. The submitting
thread then releases the lock and propagates the original error.

Run the [desktop checks](#native-game-target). The
[worker test](../port/tests/tu_reads.cpp) stops the queue, attempts a
rename and restarts the worker before retrying with an occupied name.
A local TU executable replay with simulated directory calls confirmed the
duplicate-name result. The operation fails, the lock becomes available
and the file error is clear. Check the completion's success flag.
The [driver](../port/tests/check_tu_reads.py) reopens both profiles
and compares their files.

For a new name the [player drive](../port/src/files/player_storage.cpp)
holds the original name, signed profile and any campaign open across
worker callbacks. The [file service](../port/src/xbox/files.cpp) lends
the updater handles to both campaign files. TU uses the menu's 128 KiB
buffer for 32 read and write pairs, including the final 122,900 bytes.
A local TU executable replay with simulated file and signature calls
confirmed the transfer order and unchanged menu index.

TU removes the old slot before its final profile write. On desktop the
[worker](../port/src/saved_games/saved_game_io.cpp) waits for the new
profile and campaign to reach disk and the new dashboard name to appear
before removing the verified originals. A write failure discards the
unpublished copy. Menu teardown waits for the updater before freeing
the buffer. An interruption before publication can leave unlisted files.
An interruption after publication can leave both names visible.

The tests reopen a renamed profile with no campaign, a reservation and
a signed checkpoint. They check a stale index, menu unloading, incomplete
and oversized campaigns, and a failed profile write after copying. A
separate process exits just before name publication. Its successor loads
the original checkpoint. Verify controller selection and resume after
renaming in the linked game.

### TU campaign save reads

The [TU game state reader](../versions/02.09.27.09809_TU1.5/source/saved_games/game_state_xbox.cpp#L300-L313)
asks for `auxilary.bin` in the selected profile directory. The
[player drive](../port/src/files/player_storage.cpp) looks for
`<id>.auxilary.bin` alongside the dashboard name and profile. The
[file service](../port/src/xbox/files.cpp) opens the existing file for
reading only. A missing campaign stays missing.

Even a menu request for just the header reads the whole record. A local
TU executable replay with simulated file and signature services made
130 reads. It read 4,744 header bytes, 128 chunks of up to 32 KiB and
a 20-byte signature. The [TU queue](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L719-L844)
reports completion and success separately. Its error field can still say
`_saved_game_file_error_unknown` on success.

Run the [desktop checks](#native-game-target) in Debug and Release.
The [worker test](../port/tests/tu_reads.cpp) uses two generated profiles
and one campaign file. It checks cancellation after the header, reopening,
the header and body transfer used for a native snapshot, a short signature
and a changed body. [The driver](../port/tests/check_tu_reads.py) checks
that the files stay unchanged and retries with a valid record. These are
transfer checks with generated bytes. Repeat with a real checkpoint and
verify gameplay after restore before signing off campaign saves.

### TU campaign save writes

Selecting a solo level [reserves space](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_single_player_level_select.cpp#L159-L172)
through `game_state_make_valid_persistent_storage`. The TU executable
with simulated storage made three writes for a new file and none for
a full-size file. Each new reservation contains 4,186,112 zero bytes and
a 20-byte zero signature. The desktop fills the space before publication
to detect short writes even on file systems that allow sparse files.

Keeping the previous checkpoint costs one extra 4,186,132-byte record,
rounded up to a whole file system cluster. Level selection checks the
space available to the player for both records on the first reservation
and one extra record thereafter. The test simulates a shortage of one byte
then retries at the exact limit with 4 KiB clusters. Space can change during
play. Repeat selection and the first save on a nearly full volume on both
desktops before signing off storage.

When saving, the [TU worker](../versions/02.09.27.09809_TU1.5/source/saved_games/saved_game_files_async_windows.cpp#L846)
clears the header, writes the body, restores the header and writes the
signature last. The [desktop drive](../port/src/files/player_storage.cpp)
stages those writes in a separate file. The [record checks](../port/src/saved_games/saved_game_io.cpp)
require a matching profile and a complete local checkpoint or an empty
reservation before replacement. The worker reports success only after
the [file service](../port/src/files/utility_drive.cpp) flushes and publishes
the record. Failed saves leave the old campaign available. A process
exit can leave an unpublished temporary file. The next load ignores it.

Run the [desktop checks](#native-game-target). The [test](../port/tests/check_tu_reads.py)
compares all bytes after restart, repeats the reservation and checks a
failed rename. It interrupts publication of new and replacement records
and checks that short or changed records survive a rejected save. It uses
generated profiles and snapshots. Power loss and restore during play with real
texture memory remain open.

### TU campaign resume after restart

The [campaign dialog](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_campaign_options_dialog.cpp#L218)
gets the map and difficulty from the saved header. After loading the map,
[main_game_campaign_loaded](../versions/02.09.27.09809_TU1.5/source/main/main_game.cpp#L1045-L1061)
records the level. A local TU executable replay with simulated menu and
restore services confirmed the following choices.

| Campaign start | What TU requested |
| --- | --- |
| Solo, new game | Read the resume setting and skip the checkpoint. |
| Co-op | Skip the resume setting and the checkpoint. |
| Solo, resume | Read the selected profile index and pass it to the restore caller. |

Run the [desktop checks](#native-game-target) in Debug and Release.
The [driver](../port/tests/check_tu_reads.py) saves a generated campaign
and starts a second process. The [worker test](../port/tests/tu_campaign_load.h)
uses TU physical memory, the signed record and the original
[restore caller](../versions/02.09.27.09809_TU1.5/source/saved_games/game_state.cpp#L475-L551).
A different difficulty leaves the active game alone. Retrying with matching
options restores the entire snapshot between the two load callbacks.
TU writes the restored state to its second temporary slot. The test clears
the live buffer and reads that slot back. The profile and persistent
checkpoint on disk stay unchanged.

The test supplies the menu selection and observes calls for ending the
network session, switching the BSP and notifying game systems. It uses a
fixed simulation tick and forces the blocking save path. Repeat in the
linked game with a real solo save on both desktops. Compare player state,
simulation ticks and random seeds after resume.

### TU saved game memory

The [game system](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L256)
starts player profiles, variants and playlists. If the utility drive has no
`n:\sgf` directory and creation fails, TU reports a silent error and continues.
The [map callbacks](../versions/02.09.27.09809_TU1.5/source/main/main_game.cpp#L126)
own the larger menu allocation. Only the multiplayer configuration, which
also serves the main menu, requests it.

A local replay of the pinned TU executable simulated file, language,
allocation and wait services. Both with and without the directory, TU
requested 442,112 bytes twice across the six configurations and a return
to the menu. The first menu used index salt 123 and the second used 124.
The salt distinguishes files enumerated on different visits.

The [desktop test](../port/tests/tu_reads.cpp) calls the same TU functions
with the temporary save slots open and checks that each map stage releases
its memory. A separate allocator returns null to check that native
construction stops before publishing a menu pointer or advancing the salt.
Run `python port/build.py game --report-only --check-release`.
This checks empty menu storage. The next case starts with a saved profile.

### TU tracked profiles

The [desktop test](../port/tests/tu_reads.cpp) sets the hard drive flag
from [input startup](../versions/02.09.27.09809_TU1.5/source/input/input_xbox.cpp#L539)
without polling a device. It follows the [controller refresh order](../versions/02.09.27.09809_TU1.5/source/interface/user_interface_controller.cpp#L206-L225)
with a generated profile after creation, replacement and reopening.

1. In menu memory, update the directory twice. The second update must
   leave one profile. Read its display name and track its index.
2. Switch to campaign memory. The menu has gone away. Look up the same
   profile through the tracked file cache and read it again.
3. Return to menu memory. Refresh the index by directory. Its salt advances
   from 123 to 124. Read the profile using the new index and stop tracking it.

A local TU executable replay with simulated drive, directory and queue
services requested the same 480-byte record on each visit. The desktop
test compares the name and all 480 bytes returned by the real file worker.
Run the same command as for saved game memory. Repeat the transition in the
linked game before counting it as live play.

### TU preferred profiles

The [storage test](../port/tests/check_tu_reads.py) creates a second profile
with different settings. It saves a name for each of two controllers and
reopens the folder in a new process. The [TU preference reader](../versions/02.09.27.09809_TU1.5/source/main/game_preferences.cpp#L184-L201)
looks up the name without reading the settings. The [profile reader](../versions/02.09.27.09809_TU1.5/source/saved_games/player_profile.cpp#L87-L153)
then waits for the desktop worker to load the selected record.

| First profile | Expected result |
| --- | --- |
| Present | A change in letter case still finds the saved index and sensitivity. |
| Short record | The name resolves to an index. Loading fails with a corrupt record error and returns no index. TU fixes up the existing settings. Loading the second profile succeeds and leaves the error until reset. |
| Missing record with a dashboard name | Enumeration skips the entry. The preference lookup reports a missing profile and returns no index. The second controller keeps its selection. |
| Restored | Both names resolve again on restart without rewriting either preference. |

A local TU executable replay confirmed the two lookups, failed transfers,
error reset and missing entry with simulated directory and queue services.
The desktop checks use generated saves. M2.8 still needs selection through
the menu and a repeat of creation, editing, deletion and rollback in the game.

### TU global preferences

Run `python port/build.py game --report-only --check-release`. The
[storage test](../port/tests/tu_reads.cpp) mounts a private utility directory
and loads the [local key](../port/src/xbox/secure_signature.cpp) before
calling [global_preferences_initialize](../versions/02.09.27.09809_TU1.5/source/main/game_preferences.cpp).
Keep the key available until the file worker stops. The native service accepts
only the save-game and non-roamable flags together. It does not verify Xbox
signatures, downloaded content or online records.

The TU executable requested 508 bytes at offset zero from `z:\preferences.dat`
with a simulated file open. With no handle it selected unset languages,
build zero and normal solo and co-op difficulties. A second initialization
kept the in-memory changes. The native reader checks the version 8 record
with a 20-byte signature over the 488-byte data field. Before reusing the
pending copy, the writer checks the worker's completion flag with acquire
ordering.

The [driver](../port/tests/check_tu_reads.py) holds completion of the solo
write while changing co-op. Only one request may remain queued. After
flushing, a new process must recover both settings. Short records, bad
signatures and signed version 7 records take the default path. The key
setup refuses oversized files and nonempty records without a key.
Separate [slot checks](m2-file-reads.md#tu-persistent-slots)
use the saved build and language. The test explicitly flushes to simulate a
later save.

### TU storage remount

The [desktop mount](../port/src/xbox/shell_storage.cpp) opens the disc
read-only and verifies its title and map headers before mounting storage.
The storage test calls the mount directly. It rejects a file in place of a player
directory, then retries with the same utility directory. Without a utility
directory, preferences last only for that session.

The worker must stop before `shell_platform_unmount` clears the TU
preferences, releases player storage and its local key, and closes the
files. Otherwise a second initialization can return the first drive's
settings and keep a stale handle. In one process the test writes different
solo difficulties to two utility directories. Between mounts a third
difficulty must stay available for the session without changing either
drive. Each drive must recover its own value after remount. The worker
drains queued updates on shutdown.

The native TU entry mounts storage before starting the engine. A missing
disc returns failure before startup. The shell test checks startup with
and without a utility directory. Restarts use a temporary directory and
a generated disc or the read-only retail image set by `OPENH2_TEST_ISO`.
After font cache creation the test checks loaded preferences and changes
the solo difficulty. It forces a save to check the next launch. Frame
updates and normal menu save timing remain unverified.
Normal shutdown, rejection and a returning halt must all close the disc
and secondary drive after the worker stops.

### TU font files

The [TU shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp)
calls the full [font group](../versions/02.09.27.09809_TU1.5/source/text/font_group.cpp)
after preferences. The [desktop service](../port/src/files/font_files.cpp)
prepares one utility file for the table and one per distinct font. TU
copies them through the worker. A missing or incomplete cache needs a
fresh copy even when the saved language and date match. The disc stays
read-only. Normal disposal closes the handles. Unmount clears the table
selection after the worker stops, including after a returning halt.

The [entry test](../port/tests/tu_shell_calls.h) checks the selected
language, date, open files, font IDs and line heights at the start of
`tag_files_open`. A generated Japanese table assigns eleven IDs to two files.
Without that table, the second fixture selects English. Its three entries
use two files and the other eight IDs keep the fallback index. The local
TU executable produced the same mappings with simulated reads and font
loads. The restart test switches discs in both directions in one process.
It compares each utility copy with its source, including the table
terminator. A warm launch must preserve file timestamps. Changing the copied table or header, or losing
one file, must restore the set on the next launch.

Run `python port/build.py game --report-only --check-release` for the
[four language cases](../port/tools/native_game.py). Each case selects
English, Japanese, Korean or Traditional Chinese through the
[test console language](../port/tests/tu_entry.cpp) with a fresh utility
directory. TU starts twice in the same process. After the second exit,
compare the selected table and every distinct cached file with the disc.
The [generated tables](../port/tests/font_files.py) differ in order, spacing
or case so selecting the wrong table fails even when the IDs agree.
Setting `OPENH2_TEST_ISO` locally repeats the checks with the retail image.

### TU fallback font

The [embedded font](../versions/02.09.27.09809_TU1.5/source/text/font_fallback.cpp)
and the retail file both use the name `fixedsys-9`. The local TU reference
has 256 glyphs and the retail file has 273. Comparing by index, the first
224 agree in metrics and packed pixels after excluding file offsets. For
the other 32, a local comparison found no equivalent metrics and decoded
pixels together in the retail font files. This leaves the fallback source
unresolved. Keep the matching build's generated data private.

Selecting a fallback index does not exercise glyph reads. Before accepting
a retail solution, compare the character remap, metrics and decoded pixels
against TU, including the strict end-of-file check in `fallback_read`.
Then exercise missing IDs, cache disposal and restart in the linked game.

### TU font cache

The [font cache](../versions/02.09.27.09809_TU1.5/source/text/font_cache.cpp)
creates character and prediction arrays, a lookup table, 30 KiB of pixel
storage, pixel records and a page cache. Desktop pixel records also track
the byte count for each read. The [page cache](../versions/02.09.27.09809_TU1.5/source/memory/lruv_cache.h)
and scenario writer use the host C library's file type for diagnostics.

On normal shutdown `font_dispose` waits for text requests before releasing
their buffers. If a halt returns or startup fails, unmount runs after the
worker joins. It releases any surviving allocations. The desktop also
frees the raw pixel pages and resets the cache age for the next launch.
Console status lines stay registered across launches.

The [entry test](../port/tests/tu_entry.cpp) fails each allocation in
turn. It queues a read into pixel storage on successful startup and
checks completion before freeing the pages. The [Debug test](../port/tests/tu_debug_memory.cpp)
checks tracked memory through restart and interrupted launches. Both
tests isolate the original TU cache functions from drawing. Fallback
glyphs, hardware text and a visible menu still need integration.

### TU tag file startup and shutdown

Run `python port/build.py game --report-only --check-release`. Between font
and animation startup the [shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L66-L71)
calls [`tag_files_open`](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L710-L720).
[`cache_files_initialize`](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L265-L286)
checks the language and build before opening two slots on `Z:` and four
on `N:`. The [shell test](../port/tests/tu_shell_calls.h) checks their sizes,
exclusive access and idle copy state. On a warm launch TU reports each
remaining empty header. With generated headers for both shared maps and
the main menu, only the last three slots should produce that message.

Without a utility directory the [utility drive](../port/src/files/utility_drive.cpp)
keeps temporary slots for one disc mount. Closing and reopening a slot
preserves its contents until deletion or unmount. This leaves the disc
read-only and does not enable persistent preferences or player storage.
A configured directory that fails to mount still stops startup.

`tag_files_close` checks that no map is active. The handles belong to the
mount. The test checks that they expire at unmount on normal exit and
after interrupted launches, including caller cleanup after a propagated
exception. The shell test uses the TU startup routines. Separate
[slot and copy tests](m2-file-reads.md#tu-persistent-slots) exercise
the full cache file module. Finding the menu header does not start the menu.

### TU geometry records

The [tag loader](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp)
uses the native physical memory service to protect loaded tag pages.
Geometry records carry the Xbox vertex resource inside the map data.
The [native declaration](../port/include/xbox/vertex_buffer.h) follows
[TU registration](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_vertex_buffers.cpp#L173-L190).
In the matching TU executable, `rasterizer_vertex_buffer_new` clears 32
bytes. [Geometry reconstruction](../versions/02.09.27.09809_TU1.5/source/geometry/geometry_block.cpp)
sets `hardware_format` at byte 16 to the embedded resource at byte 20.
Registration writes `Common`, `Data` and `Lock` at successive four-byte
offsets in that resource. Keep host graphics handles outside this record.

Run `python -m unittest discover -s port/tests -p test_tu_geometry_block.py`
to check the offsets and the resource address passed to registration.
This probe records the call. M2.8 still needs linked map loads, BSP changes
and unloads with real storage. M2.9 must verify resource registration,
vertex data and the resulting draws through the renderer.

### TU animation cache startup and shutdown

After tag files open, the [TU shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L68-L72)
calls [`animation_cache_new`](../versions/02.09.27.09809_TU1.5/source/cache/xbox_animation_cache.cpp).
It creates arrays for 512 animation blocks and 128 predictions, then
an empty page cache with 2 KiB pages. The map supplies storage later.
A local TU executable replay with simulated allocation and file services
requested 8,332, 1,628 and 12,540 bytes, registered 27 status lines and
released the three blocks in request order.

Run `python port/build.py game --report-only --check-release`. The
[entry test](../port/tests/tu_entry.cpp) checks the requests and fails each
allocation in turn. Both native configurations stop on a missing array.
The page cache already reports allocation failure. The console keeps
its status lines across launches, so the native cache registers them
once. The relative animation log resolves to the read-only disc.

Normal shutdown calls `animation_cache_delete` after rasterizer disposal.
If startup is rejected or a caught fault skips disposal, the
[desktop entry](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp)
joins the worker before releasing the cache. A propagated exception
leaves cleanup to the caller. The [Debug test](../port/tests/tu_debug_memory.cpp)
checks the combined font and animation allocations through restart.

The [restart test](../port/tests/tu_entry.cpp) also calls the TU animation
cache functions alongside [voice memory](#tu-voice-memory). It follows the
[map configuration order](../versions/02.09.27.09809_TU1.5/source/main/main_game.cpp#L122-L132)
for those two services. Campaign and co-op use 3 MiB for animation, online
or offline. Multiplayer uses 4 MiB. Each configuration opens and closes two
levels on the same pages. A second open of an active cache preserves a
prediction. The next level starts with empty arrays. The test checks the
map allocation journal after both services release their pages.

These checks use empty levels without loading a map. During map integration, the
[map loader](../versions/02.09.27.09809_TU1.5/source/main/main_game.cpp#L586-L639)
and animation cache must handle interruption after `animation_cache_open`.
Verify queued reads and eviction, release the map pages and reopen in
the same process with valid, empty arrays.

### TU geometry cache and device submission

The [geometry cache](../versions/02.09.27.09809_TU1.5/source/cache/xbox_geometry_cache.cpp)
allocates 4 KiB pages after the animation cache. Solo campaign uses
6.5 MiB online or offline. Co-op and multiplayer use 7 MiB. The native
path registers the two sets of console lines once across restarts.

Both `geometry_cache_flush_tag` and `geometry_cache_flush` call
`D3DDevice_KickPushBuffer` and then `D3DDevice_IsBusy` before removing
predictions. The TU executable calls both without arguments and discards
the query result. The [native interface](../port/include/xbox/push_buffer.h)
keeps these single-device calls. M2.9 must supply both operations and check
their order against live geometry before accepting GPU resource reuse.

Run `python port/build.py game --report-only --check-release`. The
[restart test](../port/tests/tu_geometry.cpp) observes the two device calls
with two predicted owners. A tag flush removes one prediction. Closing
the level clears the other. The test checks page counts and release with
the voice and animation allocations. It simulates the device and loads
no geometry blocks. Streaming, eviction and real rasterizer startup
and shutdown remain open.

### TU temporary game state files

[`game_state_create_or_open_file`](../versions/02.09.27.09809_TU1.5/source/saved_games/game_state_xbox.cpp)
queues two files on `N:` and sizes each to `0x40B000` bytes. The
`0x3FE000` game state buffer occupies a separate physical allocation.
The local TU executable requested the same sizes with simulated file
and memory services. The [utility drive](../port/src/files/utility_drive.cpp)
holds both files exclusively. Without a utility directory they survive
until disc unmount. Neither file belongs to a player profile.

Run `python port/build.py game --report-only --check-release`. The
[worker test](../port/tests/tu_reads.cpp) holds each file in turn, then
allows the open and rejects the resize. Only the test copy of the host
file service redirects `utility_file_resize`. The TU caller must release
all acquired handles and preserve the short file's length and contents. The test
releases the caller's buffer, pops the stage and retries. It repeats
across two private directories and a temporary mount.

For the first slot the [test allocator](../port/tests/tu_cache_copy.h)
declines the copy so the caller waits for the write. For the second it
supplies physical pages in place of texture storage. The test pauses
the worker, clears the live buffer and checks that both files read back
their original bytes. A final queued copy must finish before shutdown
releases the buffer and resets the slots. Sound idle calls are observed
during blocking I/O.

### TU game state startup and shutdown

The [shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp)
calls [`game_state_initialize`](../versions/02.09.27.09809_TU1.5/source/saved_games/game_state.cpp)
between animation and rasterizer startup. A local replay of the TU
executable with simulated services requested a 4,744-byte header,
two backup copies in one Debug allocation and a four-byte allocator.
The header and allocator share the game state buffer. A second
initialization from [`game_initialize`](../versions/02.09.27.09809_TU1.5/source/game/game.cpp)
keeps the allocation checksum at `0x6520A449`. The desktop leaves the
DVD allocation log unwritten so the Xbox drive name cannot select a host file.

Run `python port/build.py game --report-only --check-release`. The
[shell test](../port/tests/tu_shell_calls.h) lets blocking opens and
closes run ahead of the pending text read. Holding the second save
file forces partial startup to unwind. Debug also tests a failed backup
allocation. Release leaves one page too few for the buffer. The
[restart test](../port/tests/tu_entry.cpp) retries in the same process. The [Debug tracker](../port/tests/tu_debug_memory.cpp)
accounts for the backup until disposal.

Normal shutdown releases the buffer and closes both files before sound
disposal. A rejected launch or returning halt also needs the worker to
close the files before it stops. A propagated exception leaves that
sequence to the caller. Repeat the resize failure through the linked
shell and check campaign save and restore under live texture pressure
before signing off storage.

### Updating the progress tables

Download the two `native-game.json` artifacts from one successful workflow
run. Keep them under `build/`. Run the [table generator](../port/tools/native_progress.py)
with the Windows file first and the Linux file second.

```sh
python port/tools/native_progress.py build/windows/native-game.json build/linux/native-game.json
```

Replace both README tables and update the run link. The generator checks
the revision, targets, manifest and complete object list. CI checks the
[known TU failures](../port/tests/tu_game_blockers.txt) by source path.
Remove recovered paths after verifying both builds. Keep any new failures
visible until their cause is resolved.

## September code verification only

The remaining M2.6–M2.8 test results in this guide describe sep27.
They preserve earlier work while each service is checked against TU Debug.
Use `python port/build.py verify-sep27` to reproduce the Profile inventory,
ABI checks and isolated entry with SDL dummy video. Add `--test-vulkan`
for hidden presentation and restart. Linux CI runs
`SDL_VIDEO_DRIVER=x11 xvfb-run -a python3 port/build.py verify-sep27 --test-vulkan`
with Mesa. This command cannot install a game. Its report is
`sep27-verification.json` in the same platform directory. Keep it separate
from both the TU game report and the [original survey](m2-boot-symbols.md#reading-the-report).

The [layout checks](../port/tests/game_layout.cpp) cover both 31-bit BSP
child masks and the 32-byte vertex buffer. The last 12 bytes hold guest
data. Native builds use the existing three-word representation. The
quaternion path keeps the SSE sign bit in an unsigned constant. Only
libtiff preloads the descriptor headers before its compatibility macros.

The [R1 verification run](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52113038846)
used all 788 [Profile paths](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json).
It compiled 618 on Windows and 599 on Linux with three replacements on
each. In this report, `link.unresolved` maps linker names to callers
and candidate definitions. `indirect` records 68 systems, eight memory
pairs and missing generated inputs. Verify virtual calls at their consumers.

### First desktop results

[PR #19 run](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51942814690),
test merge `27fae4c`. Both builds used the same 788 paths plus 12 native
modules. LLD keeps different sections on the two platforms. Its unresolved
counts cannot measure gameplay completion or relative progress.

| Evidence | Windows x86 | Linux x86 |
| --- | ---: | ---: |
| Clang / LLD | 23.1.4 | 18.1.3 |
| Standard library | MSVC 202609L | libstdc++ 20240904 |
| Original survey compiled | 572 | 387 |
| Native complete sep27 units | 592 | 567 |
| Native partial replacements | 1 | 1 |
| Native blocked units | 195 | 220 |
| Unresolved linker names | 1660 | 717 |

CI rejects newly blocked [source paths](../port/tests/game_blockers.txt),
new unresolved entry symbols and unexpected linker errors. The driver checks
the raw names from these two native links. For example, a missing
`main_loop(long)` cannot inherit the known gap for `main_loop(void)`.
Keep every blocked path in the build. Remove recovered paths from the
baseline after verification. Compare the full symbol sets separately.

Both first links identified eight missing operations directly referenced
by the entry unit. M2.7 provides `write_protect_code`, `rasterizer_preinitialize`,
`shell_platform_run`, `shell_platform_launch_title` and `csstrnzcat`. Three
direct gaps remain. Trace `main_halt_and_catch_fire`, `main_loop` and `system_exit`.
The Xbox debug monitor and XDK allocation callbacks stay in the Xbox build.
Verify sound and voice allocation routing when their providers come online.
The entry matched 10/10 sep27 functions locally before and after these hooks.
The [complete Xbox comparison](m0-retail.md#phase-1-coverage) confirmed the
existing `window_globals` data difference predates the native hooks.

### Build boundaries

- While the [cseries](../versions/02.09.27.09809/source/cseries/cseries.cpp#L144-L161)
  and [thread](../versions/02.09.27.09809/source/cseries/threads_windows.cpp#L163-L169)
  units remain blocked, the driver compiles their initialisers and disposers
  with the original allocators, string helpers, formatting and language
  suffix functions listed in
  [CSERIES_FUNCTIONS](../port/tools/native_game.py) in a temporary `generated/cseries_partial.cpp`.
  The driver retains each failure diagnostic and stops generating that
  unit's definitions once it compiles. The thread pair is empty in sep27.
  The async worker has a separate lifecycle.
- [The manifest](../port/port.json) shares production sources with the host,
  memory and file checks. The [queue generator](../port/tools/native_sources.py)
  supplies original ordering and priority functions to [the SDL worker](../port/src/cseries/async_io.cpp).
  This is a partial replacement of `cseries/async.cpp`. The complete
  [async helpers](../versions/02.09.27.09809/source/cseries/async_helpers.cpp)
  now use [native file handles](../port/include/xbox/files.h).
  The comparator must see the same read callback address.
  Never link both queues or include the file harness,
  test callbacks or a test entry in the game.
- The Windows verification build uses LLVM 23.1.4 with the MSVC library. The original
  hosted survey encountered nine Clang 20 version errors. Use `<cmath>`
  for floating-point `abs` overloads. Verify the resulting arithmetic against
  TU Debug before accepting gameplay. Compile legacy C as GNU89 and reject
  undeclared calls.
- Linux includes the original string IDs and moves exact enum definitions
  into a temporary prefix. The corresponding temporary headers preserve line
  numbers. [Tests](../port/tests/test_native_game.py) compare the definitions
  with sep27. [Layout checks](../port/tests/game_layout.cpp) enforce the
  sizes and offsets of game options, screen setup and peer properties.
  A local compile with the sep27 entry flags and original Xbox compiler
  confirmed the 12 assertions using equivalent array bounds and `offsetof`.
  Keep two-byte guest text and eight-byte guest long doubles out of
  incompatible Linux CRT calls.
- [The ABI check](../port/tests/game_abi.cpp) links only its own game-side
  and host-side objects. Exercise the shell callback type, stack reuse,
  virtual dispatch, bitfields, wide text, C++ exception handling and x87/SSE
  control state. This fixture cannot verify platform fault handling.

## Ownership and reuse

Review [GuvenHuso's patch](m0-step8.md) by subsystem. Reuse each working,
cleared component with its attribution and dependencies. Preserve the
existing workflow and driver. Keep private inputs local. Files named only
in the archive, including `check_xbox_path.py` and `check_startup.py`, are
reference material until reviewed and integrated.

| Boundary | Current implementation | Integration requirement |
| --- | --- | --- |
| Desktop | [SDL3 window, Vulkan, input and PCM](m1-desktop-host.md#implementation-and-ownership) | Reuse one host. Keep `gpu_input_dispose` separate from the Xbox symbol. Verify both lifetimes. |
| Memory and storage | [Native pages](m2-physical-memory.md), [DVD and utility drives](m2-file-reads.md) | One address service and one Xbox file interface for all consumers. Keep platform handles, paths and page mapping details in their owners. |
| Rendering, input and media | Device output and event handling only | Review Step 8 draw, program, texture, control and decoder code. Use shared game-facing services and platform-specific device code. |
| Physics | [TU callers](../versions/02.09.27.09809_TU1.5/source/physics) and [selected reconstruction](m0-havok.md) | Proposed `port/src/havok_adapter/` for the cleared subset. Keep approved upstream files and notices unchanged under `third_party/havok/`. |
| Networking | [Local users](../port/src/online/local_users.cpp) and test fixtures | Extend `port/src/online/` for tasks. Review transport separately. Select one [network heap](m0-network-allocator.md#selection-checks) after real caller tests. |

Preserve the 32-bit guest representation for addresses, handles and stored
fields. Distinguish addresses from file offsets and host pointers. Keep
the current x86 fixed address, cached bit and 4 KiB page requirements in
the [memory service](m2-physical-memory.md#ownership-and-lifetime). Check
bounds, aliasing, protection, journal exhaustion, rollback and reuse at both
ends. Measure game, driver and port address space under load. Defer Android
translation and device work until M8.

## Startup and shutdown

For TU Debug startup see the [R3 replay](m0-retail.md#observed-on-windows).
The `verify-sep27` entry, storage and profile checks below record
September behaviour only.

### Before the shell

The [audited Shipping image](m0-retail.md) enters `main` at `0x12190`.
It calls `rasterizer_preinitialize` at `0x12420` and continues to
`physical_memory_initialize` regardless of the result. Profile also walks
the debug monitor's sections around `write_protect_code`. Shipping omits
that walk. The [native check](../port/src/xbox/shell.cpp) requires the loader
to have mapped that function read-only and executable. It checks the live
mapping with [VirtualQuery](../port/src/windows/code_pages.cpp) or
[/proc/self/maps](../port/src/linux/code_pages.cpp) and exits if verification
fails. It leaves execute access and the separate physical arena alone.

The [display adapter](../port/src/rasterizer/rasterizer_preinitialize.cpp)
uses the [sep27 decisions](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_main.cpp#L257-L370)
and the video flag tests in Shipping at `0x123b0`. Until launch settings
are wired up, use a non-PAL 4:3 cold boot with flags clear. Only PAL sets
the rate here. Non-PAL leaves it untouched for later initialisation.

[Vulkan](../port/src/gpu/gpu_vulkan.cpp) opens a temporary hidden SDL video
window, requests immediate presentation when available (FIFO otherwise),
attempts one black clear and present, then releases the device, window and
video reference before memory allocation. Device creation determines the
return value. Shipping returns directly on creation failure and discards
the presentation result. Keep diagnostics in SDL because Shipping omits the
Profile error service. The clear is a port
choice. Persistent Xbox buffers, device caps, depth targets and rendered
frame parity still need verification. The Xbox rasterizer unit remains
in the compile inventory.

The [entry test](../port/tests/entry.cpp) reuses the production shell,
adapters and rasterizer globals. The [driver](../port/tools/native_game.py)
compiles the entry as `host_main` so one test process can call it twice.
It recompiles the physical memory map, code page, Vulkan, runtime buffer,
cseries, periodic functions, file, preferences, font group, input, sound and async providers
with test-only names for observed calls. The sep27 verification link never sees
those names.

Both jobs check the live code and data mappings, force a rejection in a
separate process and require an early exit. With dummy video, the entry
must continue after creation fails, allocate at the game initialisation
stage and dispose memory even when `shell_initialize` returns false. Linux also
requires an actual present on startup and again after teardown. A separate
injected missed present checks the adapter's return value on both desktops.
Run the Vulkan command on Windows with a working x86 driver. The report's
`runtime` field describes the full game, which remains untested.

### Shell boundary and title launch

At `0x121c9` Shipping directly calls `shell_initialize` and checks its
return before entering the loop and disposing the shell. The [Profile
filter](../versions/02.09.27.09809/source/cseries/cseries_windows_debug.cpp#L88-L178)
includes debugger and crash reporting paths absent from this retail entry.
The [native boundary](../port/src/xbox/shell.cpp) routes a C++ exception
escaping any of the three calls to the original halt callback once. For
standard C++ exceptions it first writes the diagnostic to stderr. Windows
structured faults and Linux signals stay with the host. The checks use a
synthetic structured exception and a raised signal under temporary test
handlers. They establish routing only. Actual crash reporting remains open.

Ordinary desktop launches have no title data. A parent process can supply
the title string in `OPENH2_LAUNCH_TITLE` before startup. This is a native
input for title launches only. An unset or empty value means no title.
The [original caller](../versions/02.09.27.09809/source/shell/shell_xbox.cpp#L108-L160)
owns the eight-byte command line. Native startup clears it on entry and
disposal so a failed or previous launch cannot affect the next one.

Shipping at `0x12200` checks for a successful title launch and compares all
seven bytes of `XDEMOS` including the terminator. An exact match appends
`xdemo ` with a trailing space. The [startup decision](../versions/02.09.27.09809/source/main/main.cpp#L976-L1001)
at `0x12bf90` compares against `xdemo` without that space. Preserve the
resulting masking sequence when playback is initially inactive.

Run `python port/build.py verify-sep27`. The test links both original
shell functions and exercises the startup decision in isolation. The driver
checks the observed command line, final service and whether the shell
returned or halted. It covers normal, repeated and near-match launches, failed
rasterizer initialisation and exceptions during startup, loop and disposal.
Only the test supplies missing service callbacks, the loop, halt and exit.
The test halt returns so the entry can pop its stage and release memory.
Real media playback and a complete shell startup remain unverified.

### Cseries and runtime state

Shipping enters `shell_initialize` at `0x12000`, calls
`XMountSecondaryUtilityDrive` at `0x2d5d0a` and requests `0x23000` writable
bytes before `shell_platform_initialize`. The native guard in
`cseries_initialize` skips Profile counter calibration. The original code
still clears `profile_global_enable` and ignores the mount result.
[The secondary drive](m2-file-reads.md#utility-drives-and-persistent-recovery)
requires a validated DVD and a private directory. The entry test supplies
a synthetic image and tests startup with and without the directory.
The [native shell](#dvd-and-global-preferences) owns both mounts.

The [original runtime state](../versions/02.09.27.09809/source/cseries/runtime_state.cpp#L31-L90)
owns the buffer, used size, lock and checksum. The [native provider](../port/src/cseries/runtime_state.cpp)
replaces only `runtime_state_windows.cpp`. It supplies zeroed, page-aligned
storage outside the physical arena. A failed allocation raises
`std::bad_alloc` at the shell boundary before platform startup. Normal
`shell_dispose` clears the command line, releases the buffer and disposes
cseries. If startup returns false or the halt handler returns, the native
boundary repeats that order for cleanup before the entry pops its memory
stage. Allocation failure still requires cseries disposal even though
there is no buffer to release.

The entry test checks secondary access before allocation and forces a
separate allocation failure. On success the test supplies nonzero storage,
checks that the provider clears it and requests one byte then 16 bytes
aligned to 16. The original allocator charges 32 bytes including padding.
The test checks that usage until sound starts and the increased size
through `async_dispose`. It observes the actual free and verifies cseries
disposal exactly once, including on failure. Map locking and pools remain open.

### Real math and async startup

After platform setup, sep27 Profile calls
[`errors_initialize`](../versions/02.09.27.09809/source/cseries/cseries_errors.cpp#L342-L372).
The [retail executable](m0-retail.md#disc-inventory) goes directly to
`_control87(0x9001f, 0xfffff)` at `0x1202e`. Shutdown at `0x12080` also
omits `errors_dispose`. Two native guards in the
[shell](../versions/02.09.27.09809/source/shell/shell.cpp#L53-L120) keep
Profile's report cache, mutex, stack walker and exit handler out of this path.
Other calls to `error` still need individual review.

The [original math initialiser](../versions/02.09.27.09809/source/math/real_math.cpp#L118-L127)
resets precision before periodic functions start. Replaying the retail routine
at `0x3212d6` in Unicorn x86 with five initial control words selected 53-bit
precision, round-to-nearest and masked x87 exceptions every time. MXCSR stayed
at `0x5f80`. The [native reset](../port/src/math/real_math.cpp) uses `fldcw`
so the desktop CRT cannot change SSE rounding. The entry test starts with
downward x87 and upward SSE rounding and checks both at periodic startup.
The native periodic header uses the host's `FILE` type for the table writer.

Shipping calls `async_initialize` at `0x120a90` before preferences. The
[worker](m2-file-reads.md#threaded-map-copies) prepares all 150 entries and
the [sep27 task buffer](../versions/02.09.27.09809/source/cseries/async_task_buffer.cpp#L35-L49)
before launching the SDL thread. The default buffer is 32 KiB. The native
worker shares one recursive queue mutex and uses the host thread stack.
Shipping creates two mutexes and requests a 16 KiB stack.

At `0x120b42` Shipping passes priority 1 to `SetThreadPriority`. Windows
requests `THREAD_PRIORITY_ABOVE_NORMAL` directly because SDL's high setting
selects `THREAD_PRIORITY_HIGHEST`. The test reads the priority inside the
worker. Linux requests SDL high priority and logs a warning if the host
denies it. Queue ordering still applies at the available priority.

The entry test queues a synthetic DVD header read and waits for completion at
the preferences callback. A missing mount and a forced semaphore allocation
failure must each report their cause and stop before preferences. A fault in
the preferences callback skips the wait. Both the normal
shell and failure cleanup must drain work and join the thread before freeing
runtime storage. The file test verifies the default buffer immediately after
shutdown and again on restart. The remaining async helpers and scheduling
under gameplay load remain open.

The [blocking save callers](../versions/02.09.27.09809/source/saved_games/game_state.cpp#L1243-L1282)
pass stack storage to the worker. `async_yield_until_done` keeps that storage
alive until completion. When asked to idle sound it releases the queue lock
before yielding and calling [sound_idle](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L653-L679).
The file test uses this callback to resume a paused read. The game still needs
the sound manager and live mixer to verify actual audio during a wait.

### DVD and global preferences

After code protection, [sep27 main](../versions/02.09.27.09809/source/shell/shell_xbox.cpp)
calls [shell_platform_mount](../port/src/xbox/shell_storage.cpp) on desktop. It opens the
image read-only and checks the title, map headers and shared references with
[retail_verify](../port/src/cache/retail.cpp) before opening writable storage or
starting a worker. Use the [inventory](m0-retail.md#disc-inventory) for exact
disc identity. The original cseries caller enables the secondary drive.

For development, set `OPENH2_RETAIL_ISO` to a local image. The report-only
command then adds a private entry run to the synthetic tests. All tests supply
isolated storage independently of the user's `OPENH2_UTILITY_ROOT`. The native
shell accepts an existing private directory there. Without one it reports
session-only preferences. The player-facing [source picker](phase-1.md#day-one-player-experience)
remains future work.

Shipping `global_preferences_init` at `0x121350` opens `z:\preferences.dat`
for exclusive sequential reads and writes. At `0x121446` it requests 508 bytes.
The [original preferences code](../versions/02.09.27.09809/source/main/game_preferences.cpp)
checks version 8, the signature over 488 bytes and the read count. Short or invalid
records take the default path at `0x121528`. With a valid handle it flushes and resizes.
The native worker drains queued operations before unmount clears the process globals.

The native mount rejects inaccessible records, files larger than 508 bytes and
missing keys for nonempty records. If the host returns fewer bytes than measured,
the file service reports the failure and blocks writes and resizes on that handle.
The test uses the same 507 bytes twice. An interrupted read preserves the file.
A confirmed short file recovers the defaults on the next launch.

The [native signature service](../port/src/xbox/secure_signature.cpp) handles the
single update used by preferences. Windows CNG and Linux OpenSSL compute HMAC-SHA256
with a random local key and store the first 20 bytes in the original field.
Keep `z-preferences.dat` and `preferences.key` together in the private directory.
Anyone controlling that directory can replace both files. Xbox-signed records
and console save interchange are unsupported.

The entry tests check normal solo and co-op difficulty, unset languages and build
zero, then change language, solo difficulty and build through the original setters.
They flush, restart, verify the saved values and exercise a short read, bad signature,
old version and missing key. Invalid volumes, titles and map headers must stop before
the utility lock.

### Font startup

[shell_initialize](../versions/02.09.27.09809/source/shell/shell.cpp) calls
[font_initialize](../versions/02.09.27.09809/source/text/font_group.cpp)
after preferences. Shipping at `0x121FC0` calls `cache_files_copy_fonts` at
`0x121B00`, reads the cached table and loads distinct font headers before
character and pixel allocation. The entry check runs the original font group
and both cache initialisers, then calls `font_dispose` on normal shutdown.

1. The [primary SDL locale](../port/src/cseries/language.cpp) supplies the
   desktop language. sep27 selects the suffix and tests the DVD for a table.
   For example, German uses the English table on the reference disc.
   The game uses `cache_files_map_directory` from the full cache unit.
   While `files_windows.cpp` remains blocked, `generated/file_paths.cpp`
   supplies sep27's path helpers.
2. [File references](../port/src/files/file_references.cpp) use the XDVDFS
   volume creation date for DVD files. This is a native approximation of
   file time. The [font reader](../port/src/files/font_files.cpp) bounds
   the retail table to eleven IDs and at most ten distinct files, checks
   the public headers at `0x200` and rejects conflicting case aliases.
   [font_cache.cpp](../versions/02.09.27.09809/source/text/font_cache.cpp)
   places the 65,536 four-byte indices after a 1,024-byte header. All 32 font
   files on the reference disc fit that layout followed by 16 bytes per
   character and the declared packed bytes. Check these extents before copying.
3. The original worker callbacks write a terminated table and copy the
   files in 64 KiB steps. [Utility storage](../port/src/files/utility_drive.cpp)
   maps `z:\fonts\` to private slots `z-font00.dat` through `z-font10.dat`
   in first-use order, or temporary files without a utility root.
   A warm start checks language, date, lengths, table bytes and public headers.
   Missing or stale copies force the original copy path. A failed write or
   flush cannot publish a successful set. The mount holds the files until
   the worker stops. Unmount clears the font group, validated table and
   headers, then closes its files.

Shipping marks a failed copy at `0x12202C` and resumes startup at `0x122068`.
A failed table read at `0x1220F3` skips ID assignment. The damaged-media
handler returns. On desktop, compare the bytes delivered by the worker with
the validated table and headers. A short header read can leave a valid version.
In that case the port invalidates the saved cache, restores every fallback ID
and reports damaged media on the shell thread. This is a host failure policy.

The [fixture checks](../port/tests/font_files.py) exercise duplicate IDs,
language changes, warm reuse, damaged copies, malformed extents, short reads
and restart after failure. They flush
preferences explicitly to simulate a later save. With `OPENH2_RETAIL_ISO`,
the entry check also compares every copied file with the local reference
disc for English, Japanese, Korean and Traditional Chinese. CI uses generated
data only. Glyph reads, text rendering, the executable's fallback font and
the damaged-media display remain unverified.

### Font cache lifetime

Shipping calls `character_data_initialize` at `0x122294` and
`pixel_data_initialize` at `0x122299`. Native [font_cache_new](../versions/02.09.27.09809/source/text/font_cache.cpp)
skips the Profile status lines and follows that order, including when the
damaged-media handler returns. The six requests use the original sizes.

| Owner | Storage in allocation order |
| --- | --- |
| Character cache | 512 characters, 256 predictions and a 1,024-bucket hash table for 512 keys |
| Pixel cache | 1,920 pages of 16 bytes, 512 pixel records and an LRU cache with 512 embedded blocks and the blend hole algorithm |

The original `g_normal_allocation` routes the arrays, hash table and LRU
cache to [system_malloc](../port/src/cseries/system_memory.cpp). The pixel
buffer calls it directly. The port rounds requests to 4 KiB pages, asks SDL
for aligned storage outside the fixed arena and clears the full allocation.
Only `system_malloc` and `system_free` are connected here.
The embedded block array uses `g_no_allocation` and has no separate free.
The [LRU writer](../versions/02.09.27.09809/source/memory/lruv_cache.h)
uses the host `FILE` for its diagnostic callback on Linux and Windows.

The shell calls `font_dispose` before `async_dispose`. A text read can
still target the pixel buffer or a completion flag inside a cache record.
Native `font_cache_delete` waits for the [worker](../port/src/cseries/async_io.cpp)
to retire the text category before releasing either cache. Shipping's
pixel teardown at `0x141190` frees the LRU cache and pixel records but
leaves the backing buffer allocated. Desktop teardown also frees that
buffer and resets the cache age for the next startup.

If allocation fails, `lruv_new` returns null before writing the embedded
blocks. An incomplete cache raises `std::bad_alloc`. On a halt or a false startup result the
[shell boundary](../port/src/xbox/shell.cpp) stops the worker, deletes
any partial caches and then releases the mount.

The [entry check](../port/tests/entry.cpp) links complete data and hash
units with [selected sep27 definitions](../port/tools/native_game.py) for
cache lifetime. The game compiles the full font and LRU units. The
[cache checks](../port/tests/entry_cache.cpp) verify request sizes, alignment,
zeroing of prefilled pages, hash collisions, block ownership, callbacks
and reverse release at SDL. They fail each allocation separately and retry
both caches in the same process. On normal shutdown with a valid table,
the test holds a four-byte read from the terminal font until teardown waits.
The worker must complete that read before the first free. This checks buffer
lifetime only. Glyph decoding and eviction with active reads remain open.

### Tag file startup and shutdown

The [retail executable](m0-retail.md#disc-inventory) calls
`cache_files_initialize` at `0x1204F`, between fonts and animation.
Follow [tag_files_open and tag_files_close](../versions/02.09.27.09809/source/cache/cache_files.cpp#L538-L548)
and the [six utility slots](m2-file-reads.md#utility-drives-and-persistent-recovery).

1. Shipping clears the map and copy globals (0x385C and 0xB40 bytes),
   sets the idle state and checks the language and build 9809 before
   opening slots. For example, switching from English to German clears
   the slots even when both use English fonts. Without utility storage
   the shell continues with no loaded slots.
2. The [file service](../port/src/files/file_references.cpp) converts SDL
   time to the eight-byte file time used by sep27. Shipping's header
   check at `0x122870` returns false without the Profile error log.
   The September verification build omits that log. Only the
   [campaign shared slot](m0-retail.md#map-and-save-evidence) needs a
   DVD checksum comparison there. [TU Debug checks every warm slot](m0-retail.md#observed-on-windows).
3. The [dynamic cache](../versions/02.09.27.09809/source/cache/cache_file_dynamic.cpp)
   has empty initialisation and disposal routines. `cache_files_dispose`
   only asserts that no scenario is open. The mount owns slot handles
   through `tag_files_close` and worker shutdown. DVD teardown releases
   them, including on a returning halt.

The game compiles both full cache units. The isolated shell and file
checks share [selected definitions](../port/tools/native_sources.py) to
avoid pulling in BSP and renderer dependencies. The [restart check](../port/tests/tag_files.py)
explicitly saves preferences, seeds headers in private slots and checks
reuse and rejection through the original shell. Windows also accepted
the two shared headers and main menu header from the local retail ISO
with their slot paths set. This verifies discovery only. Loading scenario
tags and unloading a BSP still require further integration.

### Animation cache lifetime

The [shell](../versions/02.09.27.09809/source/shell/shell.cpp#L77-L110)
creates the animation cache after opening tag files and deletes it after
rasterizer disposal. Shipping calls `animation_cache_new` at `0x12054`
and `animation_cache_delete` at `0x120B3`.
The [sep27 cache](../versions/02.09.27.09809/source/cache/xbox_animation_cache.cpp)
uses the same three allocations and releases them in the order shown.

| Allocation | State before a map opens |
| --- | --- |
| Animation blocks | 512 records of 16 bytes each, initially invalid |
| Predictions | 128 records of 12 bytes each, initially invalid |
| LRU cache | 512 embedded blocks, age algorithm and zero pages of 2 KiB |

Shipping at `0x123180` skips the Profile status lines and log. Native
startup follows Shipping and raises `std::bad_alloc` if any request fails.
The [shell boundary](../port/src/xbox/shell.cpp) joins the worker and frees
partial allocations before releasing the font caches. Normal shutdown
waits for the animation reads first. A pending read can still write its
completion flag inside a block record.

The [worker](../port/src/cseries/async_io.cpp) publishes each completed
read with a release store. The [native check](../port/include/xbox/async.h)
reads the same one-byte flag with acquire ordering when polling for
prediction, locking or eviction. As in Shipping at `0x1237A0` and
`0x1238F0`, eviction promotes an unfinished read and waits before
clearing the block index. It skips Profile timing and age statistics.

The game compiles the complete unit. The [entry test](../port/tests/entry_cache.cpp)
uses selected sep27 definitions and retries all nine font and animation
allocation failures in the same process. A four-byte terminal font read
stands in for the transfer so the test can hold the worker until teardown
waits. The eviction tests check that only a pending read moves to
`_async_priority_blocking_animation` and that it moves exactly once.
On startup failure the worker must exit before either cache is freed.
These tests cover record lifetime. The map stage still
needs to exercise `animation_cache_memory_initialize` and
`animation_cache_memory_dispose` with campaign and multiplayer data.
Animation streaming, decoding and playback remain unverified.

### Game state startup and shutdown

The [shell](../versions/02.09.27.09809/source/shell/shell.cpp#L79-L110)
creates game state after the animation cache and disposes it first.
The verification driver compiles both sep27 game state files. The
[entry check](../port/tests/entry_game_state.cpp) exercises selected
definitions through those shell calls.

1. [game_state_initialize](../versions/02.09.27.09809/source/saved_games/game_state.cpp#L158-L220)
   clears `0x3FE000` bytes in the game initialisation stage. The
   [Shipping replay](m2-physical-memory.md#shipping-comparison) verifies
   a `0x1288`-byte header at the base and a four-byte allocator immediately
   after it. The initial allocation checksum is `0x6520A449`. Shipping
   skips the Profile allocation log on the title drive. On desktop an
   exhausted arena raises `std::bad_alloc` before the clear or file opens.
2. [game_state_create_or_open_file](../versions/02.09.27.09809/source/saved_games/game_state_xbox.cpp#L102-L153)
   opens two temporary files through the worker. Shipping at `0x214F80`
   requests `n:\savegame0.bin` and `n:\savegame1.bin` with read/write
   access, open-always and no flags. It sizes each valid handle to
   `0x40B000` bytes and continues to the next slot if an open fails.
   [Utility storage](../port/src/files/utility_drive.cpp) accepts only those
   names for this operation. It opens `n-savegame0.bin` and `n-savegame1.bin`
   under the private utility root. A missing drive leaves both unavailable.
   Linked or oversized files are rejected. Opening a slot never marks a
   checkpoint valid.
3. On failed startup or a returning halt the [desktop shell](../port/src/xbox/shell.cpp)
   must dispose game state before joining the worker. The worker finishes
   any temporary write from a borrowed texture buffer and closes the files.
   Desktop teardown also clears the allocator pointer and stale file handles
   so the process can restart.

Run `python port/build.py verify-sep27` for allocation failure, repeat
initialisation, CPU and GPU allocation, slot reuse, rejected storage and
cleanup. The test supplies a texture buffer and holds a temporary write
in the queue until disposal waits for it after a simulated rasterizer fault.
It checks the last byte on disk. A separate [resize failure](../port/tests/game_state.py)
must leave the first slot unchanged and invalid for reads, let the second
slot open and allow both files to reopen on the next start. M2.8 still
needs real texture cache callbacks and checkpoint save and restore.
See [TU campaign reads](#tu-campaign-save-reads) for the current discovery check. The full game link and
campaign behaviour remain unverified.

### Rasterizer device lifetime

After game state starts, [the original shell](../versions/02.09.27.09809/source/shell/shell.cpp#L81-L108)
calls `rasterizer_initialize`. Shipping calls it at `0x1205E`, then tests
the device at `0x12063` before starting input and sound. This device must
survive until `rasterizer_dispose` after input shutdown. The earlier
preinitialisation window is already gone.

1. The [desktop adapter](../port/src/rasterizer/rasterizer_preinitialize.cpp)
   uses [sep27 globals and bounds](../versions/02.09.27.09809/source/rasterizer/rasterizer_globals.cpp#L312-L332).
   The first frame index is one. A zero refresh rate becomes 60 Hz.
   The 640×480 screen has margins of 48 and 36 pixels, or 32 and 24 when
   both HDTV and progressive flags are set.
2. [Vulkan](../port/src/gpu/gpu_vulkan.cpp) opens SDL video, the window,
   device and swapchain. Stock interval one uses FIFO. Interval zero requests
   immediate presentation when available. The device keeps that request
   across swapchain recreation. A failed device open
   releases partial state. As in [sep27](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_main.cpp#L252-L255),
   `rasterizer_is_initialized` tests device availability. Keep the separate
   `rasterizer_globals.initialized` flag clear until the full renderer works.
3. Normal disposal and [fault cleanup](../port/src/xbox/shell.cpp) close
   game state before releasing the device, window and video reference.
   Repeated initialisation retains the active device. Disposal allows a
   fresh start in the same process.

Run `python port/build.py verify-sep27` for a failed Vulkan open
with dummy video. The shell must skip input, sound and the main loop.
Other headless cases use a hidden SDL window as a test stand-in. Add
`--test-vulkan` for a real hidden swapchain, clear and present, fault
cleanup and restart at both safe frame sizes. To check both presentation
modes, inspect `info.presentMode` at `vkCreateSwapchainKHR` before and
after the forced resize. On a surface supporting immediate presentation,
expect immediate twice for interval zero and FIFO twice for interval one.
Relative `OPENH2_RETAIL_ISO` paths start at the directory running the driver.
The [local Shipping check](../port/tests/check_retail_memory.py)
(`python port/tests/check_retail_memory.py --image <ISO>`) stops before
CreateDevice and checks both readiness branches with supplied device values.
It resumes after release to check the pointer clear.

M2.9 still owns the first push-buffer submission, depth and colour targets,
palettes, shader state, render caches, display filtering and frame comparisons.
The test clear does not exercise an Xbox draw or measure presentation timing.

### Input startup and disposal

The [sep27 shell](../versions/02.09.27.09809/source/shell/shell.cpp#L86-L108)
starts input after the device check and before sound. On shutdown it
disposes sound, input and the rasterizer in that order. The desktop
[fault path](../port/src/xbox/shell.cpp) also releases input before video.

1. [Shipping startup](../port/tests/check_retail_memory.py) at `0x1248B0`
   requests three device classes with four slots each. It omits the
   [Profile debug keyboard queue](../versions/02.09.27.09809/source/input/input_xbox.cpp#L511-L549),
   clears 432 bytes, marks the hard drive available and samples input.
   The [native service](../port/src/input/input.cpp) owns an SDL gamepad
   reference. An empty list is valid. The shell ignores the return value,
   so an SDL service or enumeration failure enters the shell fault path.
2. [SDL input](../port/src/gpu/gpu_input.cpp) owns the handles. Startup
   and hotplug share the four slots. Opening a pad resets its trigger
   zero points, so poll after opening the devices. Keep keyboard and mouse
   events queued. A connected slot uses a nonzero index in the game state
   and reports unknown hardware type. Digital face buttons supply zero or
   full pressure. Right and left shoulders supply Black and White. Triggers
   span 0–255 and stick Y is positive up.
3. The [source selector](../port/tools/native_sources.py) keeps the sep27
   globals through the last memory unit timestamp, the original accessors
   and threshold update. Clear the globals on entry so earlier suppression
   cannot hide a held button. On the first sample a held Start button has one
   frame. A held A button has pressure but zero frames because the game
   tests the previous pressure. The desktop releases all open pads, drops
   its SDL reference and clears state on disposal so a restart is safe.

Run `python port/build.py verify-sep27` for the [entry checks](../port/tests/entry_input.cpp).
They cover no pads, four virtual pads, suppression before and after startup,
failed enumeration, faults during sound startup and input disposal, and
restart with the same pads attached. Reopening resets SDL trigger values.
The virtual driver needs a fresh axis report to replay a held trigger.

Run `python port/tests/check_retail_memory.py --image <ISO>` locally to replay
the same four synthetic samples and a 101 ms clock in Shipping. Both
checks compare complete 72-byte records. The replay supplies device data
and checks the close arguments without running Xbox device calls.

The full `input/input_xbox.cpp` remains in the blocked inventory. M2.11 owns
continuous [input and player mapping](#native-input-from-startup-to-gameplay),
device change notifications, rumble and physical device checks. Check
whether each driver reports a trigger held across restart before it moves.
Voice devices and MCPX routing still need their own tests.

### Sound manager startup and disposal

The [sep27 shell](../versions/02.09.27.09809/source/shell/shell.cpp#L86-L108)
calls [sound_initialize](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L224-L339)
after input. The final `sound_dispose` follows game state disposal and
precedes input and video shutdown. The [native startup unit](../port/src/audio/sound_startup.cpp)
uses [complete sep27 functions](../port/tools/native_sources.py) from the
manager and playback controller. Both full units still require Xbox
DirectSound types. The sep27 verification link checks the owner of each shell call.

1. The manager takes 528 bytes of runtime state. The [sound cache](../versions/02.09.27.09809/source/cache/xbox_sound_cache.cpp)
   allocates 512 records, a least-recently-used cache and 192 physical
   pages of 16 KiB. Shipping requests writable pages and omits Profile's
   subsequent read-only protection and status lines. A failed block request
   returns at `0x218AB5` without Profile's file dump and upload. Native shutdown
   retires the physical memory journal entry before the stage pops.
2. The original routines allocate 384 sounds, 128 channels, 64 playback
   controllers and a default controller, 128 looping sounds, 16 effects
   and 51 voices. With the test's 32-byte prefix this uses `0x1B7DC`
   bytes before the platform call. [The clock services](../port/src/cseries/system_time.cpp)
   supply wrapping milliseconds and epoch seconds to `generate_random_seed`.
   The native [effect declaration](../versions/02.09.27.09809/source/sound/platform_sound_effect_definitions.h)
   fixes the field width for Linux without assigning DSP effect values.
3. On platform success the manager sets up 36 mono, 36 stereo and one
   codec channel. Failure leaves the manager incomplete with zero active
   channels. Both paths take a reference. A second reference preserves
   the arrays and device until the last release.

On a [shell fault](../port/src/xbox/shell.cpp) during cache allocation,
only the partial cache and manager need cleanup. Once the sound arrays
exist, a platform exception can leave a device open before the first
reference is counted. The shell takes the final reference on behalf of
all owners and calls `sound_dispose` before input shuts down.

Run `python port/build.py verify-sep27`. The [entry check](../port/tests/entry_sound.cpp)
supplies **test-only** platform callbacks, using SDL dummy output for
success and an unavailable driver for failure. It checks all channel
records, both cache metadata failures, a physical allocation one page
short, faults just after opening the device and with two references,
and shutdown faults. The local
[Shipping replay](../port/tests/check_retail_memory.py) starts at `0x12070`
and checks disposal at `0x120A4`. It supplies the heap, clock and random
inputs and both platform results. It does not execute DirectSound.

The game link still needs `platform_sound_initialize` and
`platform_sound_dispose`. M2.10 owns those calls, real packet and voice
lifetimes and the [MCPX comparisons](m0-mcpx.md). SDL output alone cannot
verify the mixer, light four-channel HRTF, Doppler or effects.

### M2.7 combined review

The self-review covers the original entry through the last shell release
from `fb996f0` (M2.6) through `58ded61` (sound) and the changes below.
The scope is an isolated shell on Windows and Linux x86. The three
[entry gaps](#first-desktop-results) remain visible in the sep27 verification link.

Run `python port/build.py verify-sep27` and repeat with
`--test-vulkan` where available. The [entry check](../port/tests/entry.cpp)
uses a private utility directory for each case and keeps it for the retry.

| Boundary | Evidence and limits |
| --- | --- |
| Before stage push | With one page occupied inside the fixed arena, the allocator reported failure and the entry attempted an invalid stage push. The native entry now checks remaining capacity, unmounts the drives and returns failure. The test checks the occupant, releases it and runs the same entry successfully. |
| Startup and loop | The test checks all 24 recorded service calls in order on a normal launch. It also forces failure at each service in separate cases. A false device readiness result skips the loop without invoking the halt callback. A C++ exception invokes the returning test halt once. |
| Shutdown | Game state finishes a queued write before closing temporary files. Sound releases before input and video. Normal cache teardown drains pending reads. On a returning halt the worker joins before partial animation and font caches are freed. Runtime storage outlives the worker. |
| Stage pop | The test allocates one page at startup. Freeing it retires its journal entry. Only the stage pop restores the full `0x30E4000` bytes. The test checks capacity after cseries shutdown and before disposal clears the bounds. The entry then unmounts the drives. |
| Restart | After normal exit, rejected startup, service faults and each of 11 individual cache allocation failures, the test clears its observations and injection settings and calls the entry again. The second launch must reach the loop with an empty command line and finish normal shutdown. Both invocations share the same engine globals. |

For the local retail check, run
`python port/tests/check_retail_memory.py --image <ISO>` with the
[audited disc and Unicorn](m0-retail.md). At `0x121CE` Shipping skips
both the loop and disposal on failure. Success calls the loop, then
`shell_dispose`. Both paths reach physical cleanup at `0x121DC`. The
replay checks call destinations and return addresses beginning at
`0x12040` and `0x120A4`, the font header clear, four worker handle
closes and runtime release. It supplies the shell results and stops
at external calls. Native exception recovery, joining the worker and
retrying in one process are desktop safeguards. This replay cannot
establish crash recovery on Xbox hardware.

### Remaining checks

Follow the [TU entry point](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp#L51-L126),
[shell](../versions/02.09.27.09809_TU1.5/source/shell/shell.cpp#L47-L107)
and [main loop](../versions/02.09.27.09809_TU1.5/source/main/main.cpp#L135).
Use the [TU startup replay](m0-retail.md#repeat-the-tu-checks)
and stop at the first missing behaviour. Report the caller and input.

1. In M2.14 trace the actual loop, halt and exit through the game link.
   Preserve temporary device release before physical memory allocation.
   Recheck faults with real callbacks as each provider replaces a test boundary.
2. Repeat sound shutdown with pending packets and a real platform
   provider before closing M2.10.
3. In M2.8 run cold and warm starts using actual preferences, isolated saves and
   utility slots. Repeat cancellation, damaged input, short reads, worker
   shutdown, failed loads and remount under texture pressure. Repeat the
   [TU pending precache check](m2-file-reads.md#tu-map-copies-on-one-worker) on the game worker. Preserve original validation
   after bounding untrusted inputs. Keep process-exit results separate
   from any claims about power loss. Exercise all eight real map memory
   callback pairs.
4. In M3 require a presented menu frame, audible output and visible response
   to input, followed by a complete clean exit.

### Player storage and built-in profiles

For TU integration, start with the [saved-game system](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L256)
and [memory callbacks](../versions/02.09.27.09809_TU1.5/source/main/main_game.cpp#L126).
The sep27 checks below document earlier code verification.

The [saved-game system](../versions/02.09.27.09809/source/game/game.cpp#L238)
and its [map memory callbacks](../versions/02.09.27.09809/source/main/main_game.cpp#L126)
run in the [entry test](../port/tests/entry_profiles.cpp) inside the test
`main_loop` with input and the worker running. Run
`python port/build.py verify-sep27` for the isolated cold and warm starts.

1. [saved_game_files_initialize](../versions/02.09.27.09809/source/saved_games/saved_game_files.cpp#L209)
   checks the index directory `N:\sgf`. The [utility drive](../port/src/files/utility_drive.cpp)
   exposes this virtual directory only while the secondary drive is mounted.
   The hard drive reported by input has a separate player root, `U:\`.
2. The multiplayer memory configuration used by the menu requests
   `0x6BF00` bytes for saved games. With no loaded string list, the test passes `NONE` to
   `saved_game_files_initialize_from_main_menu`. English gives one built-in
   Default profile. Excluding defaults gives an empty list. An empty name
   with an output profile builds Guest without assigning an index.
3. [Preferences](../versions/02.09.27.09809/source/main/game_preferences.cpp#L181-L210)
   store four names of up to 31 UTF-16 units plus a terminator. The test saves
   distinct names, checks termination and padding, then reopens the
   authenticated record. Controller 1's
   `dEfAuLt` resolves through [player_profile_get_by_name](../versions/02.09.27.09809/source/saved_games/player_profile.cpp)
   on both starts. Popping the map stage restores the page budget. A second
   allocation changes the index salt from 123 to 124. Resolve the name again
   each time. [Native text operations](../port/src/text/unicode.cpp) use
   16-bit units and C-locale case comparison on both desktops.

The [local Shipping replay](../port/tests/check_retail_memory.py) skips the
directory check, supplies English and provides the menu allocation. It runs
default enumeration at `0x216760`, the preference setter and getter at
`0x120DF0` and `0x120E20`, and profile reads at `0x1A0540`. Both checks
verify the allocation size, first index and every byte of the two 480-byte
profiles. At `0x320E4C`, Shipping folds ASCII case after a non-ASCII prefix
and distinguishes U+00C9 from U+00E9.

Two native guards cover failures in the isolated callers.

- The desktop allocator can return null when the map arena is full.
  `saved_game_files_memory_initialize_internal` throws `std::bad_alloc` before
  construction in that case. The test catches it, pops the map stage
  and retries without consuming a profile index salt.
  Repeat with all eight callbacks in `main_game_configure_map_memory` when
  the full map transition runs.
- `global_preferences_make_safe` writes to the old controller names before
  the loaded data replaces them. The native getter checks the selected
  slot before name comparison. A signed test record with no terminator in
  slot 0 must produce a diagnostic and `NONE`, preserve slot 1's selection
  and leave the file unchanged.

### Custom player profiles

The [entry test](../port/tests/entry_profiles.cpp) runs the original menu
callers against a private player directory. Run
`python port/build.py verify-sep27` from the repository root.
The [fixture](../port/tests/player_profiles.py) supplies its own directory
and key material from the temporary preference store. It checks two menu
allocations per boot and repeats them after a same-process restart.

1. The [shell](../port/src/xbox/shell_storage.cpp) mounts `OPENH2_PLAYER_ROOT` as
   `U:` when a utility directory and its preference key are available.
   Omitting the player root leaves built-in profiles available. The worker
   stops before the shell releases the root and key.
2. [saved_game_files_update](../versions/02.09.27.09809/source/saved_games/saved_game_files.cpp#L261)
   scans dirty memory units. The [native search](../port/src/files/player_storage.cpp)
   supplies dashboard names and virtual directories in ID order. sep27
   identifies the file type, parses the localized prefix and builds the
   controller list. An unknown prefix leaves the language invalid and
   prevents a read. The native search reports malformed UTF-16 names and
   skips them before indexing. Native guards reject an unsupported memory
   unit before indexing the single map and keep names out of error formats.
3. [player_profile_get_by_name](../versions/02.09.27.09809/source/saved_games/player_profile.cpp#L106)
   can resolve a remembered name without reading the profile. Requesting
   the data uses the original blocking wrapper around
   `saved_game_file_read_nonblocking`. The [selected sep27 code](../port/tools/native_sources.py)
   queues `saved_game_read_async_callback` at important non-blocking
   priority. The caller owns the completion and output until `done`.
4. The [native reader](../port/src/saved_games/saved_game_io.cpp) validates
   the entire record before copying it. A failed open returns the unknown
   error. A short, oversized or incorrectly authenticated record returns
   the corrupt error. Discovery checks file metadata so an exclusive read
   in progress cannot hide the profile. Both paths reject links. The
   read test holds two requests pending, waits in reverse order, verifies
   every byte, checks failure and retry, and confirms that no file changed.
   The waiting thread can idle sound. The test observes
   this call without running a game tick or mixer.

**Native storage format.** For example, `000000000002.name` contains
`Perfil: Sierra` in null-terminated UTF-16LE. The matching
`000000000002.profile` supplies `u:\000000000002\profile`. IDs use 12
uppercase hexadecimal digits. The search considers up to 4,096 candidate
names. Flat files keep guest paths out of host directory traversal. Each
profile contains the 480-byte sep27 record followed by the first 20 bytes
of HMAC-SHA256 over that record using the installation's preference key.
This format is local to OpenH2. Xbox-signed save imports remain unsupported.

**Retail comparison.** The [Shipping replay](../port/tests/check_retail_memory.py)
supplies synthetic dashboard names and a cached directory. It exercises
the prefix parser at `0x216E50` and the read path at `0x2162B0` through
queue preparation at `0x1A182C`. It checks the language, display name,
path, 480-byte request, callback and completion state. It stops before
worker allocation. Xbox device enumeration, file I/O and signatures are
outside that replay.

### Creating and saving profiles

Run `python port/build.py verify-sep27` after building the desktop
host. The [entry test](../port/tests/entry_profiles.cpp) supplies the
menu string IDs in a separate temporary player directory. The game picks
the language, prefix, colours and emblems. No retail assets enter CI.

1. [player_profile_new](../versions/02.09.27.09809/source/saved_games/player_profile.cpp#L50)
   calls [create_enumerated_saved_game_file](../versions/02.09.27.09809/source/saved_games/saved_game_files.cpp#L538).
   A profile needs a nonempty name that fits the menu's 16 UTF-16 units
   plus terminator. The [player drive](../port/src/files/player_storage.cpp)
   checks the dashboard names and reserves a new ID. The first writer
   holds `player.lock` until unmount. Discovery needs no write access.
2. The original blocking write waits for the file worker. Only a successful
   write and flush of the new profile can publish the dashboard name.
   If that fails, sep27 removes the cached entry and the drive discards
   its unpublished file. Profile creation uses no game variant image.
3. `player_profile_save_blocking` and `player_profile_save_nonblocking`
   share [saved_game_file_write_nonblocking](../versions/02.09.27.09809/source/saved_games/saved_game_files.cpp#L1990).
   Same-name saves place the metadata updater in the completion's
   `full_path` storage. Keep the profile and completion alive and unchanged
   until `done`. The [original queue and callback](../versions/02.09.27.09809/source/saved_games/saved_game_files_async_windows.cpp#L153)
   dispatch the [native writer](../port/src/saved_games/saved_game_io.cpp).
4. The worker rechecks the dashboard name at dispatch. It uses sep27's
   localized profile prefixes, so a Spanish `Perfil` entry can still be
   saved from an English menu. A missing entry or a different player name
   fails the write. The worker checks the old record's size, signature and
   name, then closes it while retaining the writer lock.
   The [file service](../port/src/files/utility_drive.cpp)
   writes and flushes a separate file in the same directory before replacing
   the old one. The test saves sensitivity 6, forces a failed replacement,
   confirms 6 survived, then queues 7 and 8. It checks 8 after menu reload
   and shell restart. The test also removes a name while a write is queued,
   substitutes another name, then restores the original and retries. Both
   failures must preserve the previous profile.

**Retail comparison.** Run `python port/tests/check_retail_memory.py --image <local-iso>`.
At `0x1A03A0` the [Shipping replay](../port/tests/check_retail_memory.py)
checks the create request, supplies a successful slot and seed 12345,
and compares all 480 bytes before the blocking write at `0x216240`.
At `0x1A0680` it checks the nonblocking path through queue preparation
at `0x1A182C`, including the callback, buffer, size and cached metadata.

**Open checks.** M2.8 still owns renaming, deletion of published saves,
auxiliary data and recovery after process or power loss. Interrupt a
write before and after replacement and check directory recovery on both
desktops. M3 must repeat creation and reload from the loaded menu with
real string resources. Xbox device I/O, Xbox signatures and online identity
remain outside these tests.

### Data dependencies

Read only from the player's retail ISO through M6. At each consumer record
the required asset, format, bounds, lifetime and failure path. Review
[all twelve Step 8 stand-ins](m0-step8.md#provenance-and-notices), including
the fallback font, screen shader and UI samples. Trace the text and flat
graphics program used by `d3d8_draw.cpp`, the DSP image and
[physics startup data](m0-havok.md#startup-data-and-remaining-gates).
Validate against real text, graphics, sound and physics output. Keep
executable reads in the owning reader so the engine does not require an
Xbox path at every call site. In M7 each additional source must satisfy
the same requirements alone. Never distribute extracted data or accept
stand-ins as parity evidence.

## NV2A graphics through Vulkan

Keep the game's pass selection and ordering. Trace both submission paths
through the reviewed Direct3D layer and Vulkan renderer.
[rasterizer_submit_indices](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_submit.cpp)
uses a Direct3D device draw. The [screen quad](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_dynavobgeom.cpp)
sets up its shaders and calls [rasterizer_dynamic_geometry_new](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_dynamic_geometry.cpp),
whose immediate path writes NV2A begin, inline vertex and end commands directly.
Both paths must see the same ordered device state.

1. Record state changes, resource references, push-buffer words and draws
   with a frame and draw index. Decode the methods the game uses, including
   [vertex attribute writes](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_pushbuffer.h).
   Validate lengths, indices, strides and primitive boundaries. Fail a test
   on an unknown method or truncated stream. Preserve state across calls.
2. Verify vertex declarations, constants, vertex programs, texture stages,
   [pixel combiners](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_shader_submit_new.cpp)
   and final outputs. Check the generated GLSL and the [SPIR-V](https://docs.vulkan.org/spec/latest/chapters/shaders.html)
   produced by glslang.
   Test signed inputs, precision, saturation, alpha kill and changes to
   constants between draws. Verify quad expansion, winding, clipping and
   viewport transforms. Reuse pipelines only for equivalent state.
3. Map texture layouts, compressed and swizzled data, mips, filtering, render
   targets, tiling, depth/stencil, blending and resolves. Preserve resource
   aliasing, CPU writes and GPU completion before reuse. Test a render target
   sampled in the next pass and a resource released during a map change.
4. **First proof.** Draw an asymmetric test texture through
   `rasterizer_psuedo_dynamic_screen_quad_draw` and an equivalent indexed
   draw. Compare coverage, orientation, texel centres, colour and alpha
   against the reference. Change one constant between draws to catch stale
   state. Then exercise the real UI, opaque and transparent world passes,
   lighting, shadows and post-processing.

Compare intermediate targets where available and the final presented
sequence at Xbox resolution, aspect, gamma and cadence. Keep desktop scaling
outside game rendering. Find the first divergent draw before adjusting a
later pass. Never select a fix by map, shader name or texture identity.

## Native input from startup to gameplay

[input_get_mouse_state](../versions/02.09.27.09809_TU1.5/source/input/input_xbox.cpp)
returns `NULL`. Both [UI event handling](../versions/02.09.27.09809_TU1.5/source/interface/user_interface_controller.cpp)
and [player_control_get_controller_input](../versions/02.09.27.09809_TU1.5/source/game/player_control.cpp)
check for a gamepad. Handle device ownership, profile selection and UI input
as well as gameplay. A player with only a keyboard and mouse must never
need a connected controller.

Extend the existing SDL3 input path with per-player action mapping and menu
pointer support. Defer user-facing rebinding and mouse settings to M7.
Test a physical controller on each desktop as well as replayed input traces.

- **Controllers.** Feed [SDL3 gamepads](https://wiki.libsdl.org/SDL3/CategoryGamepad)
  through the original [input abstraction](../versions/02.09.27.09809_TU1.5/source/input/input_abstraction.cpp).
  Preserve four player slots, saved layouts, Black and White actions, analog
  thresholds, trigger ranges, dead zones, sensitivity, inversion, acceleration,
  aim assist and rumble. Document differences on digital-only buttons.
- **Mouse and keyboard.** Use [relative motion](https://wiki.libsdl.org/SDL3/SDL_SetWindowRelativeMouseMode)
  in gameplay. Consume each delta once without stick emulation. Evaluate
  the existing `aim_is_instantaneous` branch, which the Xbox controller path
  leaves false. Verify zoom, stun, vehicles and targeting downstream.
  Preserve gameplay rules. Review any proposed change to aim assistance
  separately. Map keyboard, mouse buttons and wheel to actions with press,
  hold and release timing. Keep desktop bindings and sensitivity per player
  outside the original profile layout.
- **Menus.** Support keyboard navigation, [text entry](https://wiki.libsdl.org/SDL3/SDL_StartTextInput),
  pointer hover, click, scroll, accept and back. Use rendered widget bounds
  for hit testing, including letterboxing and split-screen. Check prompts,
  focus and modal dialogs with each device.
- **First proof.** Replay a fixed mouse displacement at different frame rates,
  including frames with zero or multiple ticks. Compare resulting yaw and
  pitch. Replay controller inputs with retail data on both desktops and
  against emulated TU Debug where supported. Test simultaneous dual
  wielding, tap versus hold, hotplug, alt-tab, capture release and mixed
  local play without stuck inputs, double actions or reassigned profiles.

## Time and media

For [M2 Xbox timing](phase-1.md#m2-xbox-timing), start with the
[TU clock and campaign seed replay](m0-comparisons.md#tu-clock-and-campaign-seed).
It supplies the blank rate and network availability. M2.14 must also exercise
the callers that produce those inputs on Windows and Linux x86. Verify that
new game options select 30 ticks/s from the 60 Hz guest clock even when the
desktop starts at 50 Hz. Check the rate again after a map change and restore.

### Desktop frame clock

The [clock test](../port/tests/tu_time.cpp) links the TU frame and game
clocks in the same executable. Run `python port/build.py game --report-only --check-release`
to check both modes. The test supplies vertical blanks and milliseconds,
initialises the game clock for a new map and passes it the first frame
interval. It does not load a map. Two blanks
produce one tick at the corresponding guest rate. The checkpoint test
also checks that saving resets the frame clock to the current blank.

With no blank callback, TU still waits at 1,000 ms and changes to system
time at 1,001 ms. This check starts just before the 32-bit counter wraps.
The next update sees 1,056 ms since the previous frame. An immediate
update then requests a 33 ms wait. The test advances a simulated timer
by the requested delay. The separate system test calls the desktop wait.
Neither measures presentation pacing.

With `debug_frame_rate` enabled, eight consecutive slow samples trigger a
local warning on desktop. The Xbox developer path writes a core and a
startup script. The native build skips those writes. This diagnostic
does not select the frame rate.

### Trace one Xbox frame

1. Record the guest blank index, swap count and milliseconds before and after
   [main_time_update](../versions/02.09.27.09809_TU1.5/source/main/main_time.cpp#L112-L315).
   Compare the target with the observed blank. Trace the [wait before present](../versions/02.09.27.09809_TU1.5/source/main/main_time.cpp#L395-L433)
   and the [vertical blank callback](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_main.cpp#L1569-L1582).
   The callback increments the blank index even when the swap count is unchanged.
   Include late and missing callbacks, the timeout fallback and temporary
   throttle changes. Repeat after focus changes, BSP switches and restore.
2. Follow the [main loop](../versions/02.09.27.09809_TU1.5/source/main/main.cpp#L259-L317)
   from input through UI and movie updates, network receive and update,
   simulation maintenance and network life cycle. During play, record
   [game_time_update](../versions/02.09.27.09809_TU1.5/source/game/game_time.cpp#L132-L284),
   player actions, game updates and network send in order. Compare shell,
   world and game time, requested ticks and fractional carry. Record how many
   ticks [game_update](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L570-L584)
   runs or discards and how often [game_time_advance](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L650-L654)
   runs. A tick can record an update without advancing game time.
   Check paused, pregame and blocking-load paths separately.
3. Record [game_frame](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L540-L568),
   director, observer, rumble, `main_render` and `sound_render`. A frame can
   have positive game time and zero ticks. Preserve the updates outside the
   positive-time condition too. Check that [blocked caches](../versions/02.09.27.09809_TU1.5/source/main/main_render.cpp#L126-L151)
   suppress the guest present while the frame still reaches the throttle and sound.

For network or playback frames, capture the return value of
[`simulation_time_get_maximum_available`](../versions/02.09.27.09809_TU1.5/source/game/game_time.cpp#L182-L200)
and its remote-time flag before TU applies further limits. In the TU source
`game_ticks_available` stays zero and the [statistics output](../versions/02.09.27.09809_TU1.5/source/game/game_time.cpp#L470-L481)
rounds fractional ticks to three decimals. The `avl` and `left` columns cannot
verify queue depth or exact carry. Compare the stored 32-bit fraction directly.

### Timing cases

The following observations come from isolated calls in the pinned TU 1.5 Debug
executable under Unicorn 2.1.4. The extra probes supplied inputs in memory.
They supplement the checked-in replay. Live swaps, full gameplay and peer
agreement remain open.

| Input | Observed result and regression check |
| --- | --- |
| Throttled gameplay, device interval one, reset at blank 100. Independently advance the observed index by 0, 1, 2, 3, 5 or 720. | At 60 and 50 Hz `main_time_get_absolute()` returned 102, 102, 102, 103, 105 and 820 respectively. The final elapsed time clamped to 10 seconds. Verify the wait and swap separately. |
| Fresh 30 Hz campaign clock, seed 42 and the [default frame input](../port/tests/check_tu_time.py). Feed 1/144 s directly to the game clock as a 32-bit float. | Tick 5 arrived on call 25. Call 144 had completed 29 ticks with 0.99999857 of a tick left. Tick 30 arrived on call 145. Seeds agreed at equal ticks with the 1/30 s control. Keep desktop intervals out of the game clock and retain TU rounding. |
| Fresh 30 Hz clock, two updates available and remote matching enabled. Compare one 1/60 s call with one 1/30 s call. | TU returned two ticks for the shorter interval and one for the longer. Repeat through the [synchronous client queue](../versions/02.09.27.09809_TU1.5/source/simulation/simulation_world.cpp#L495-L528) before claiming network parity. |

Also replay a 250 ms stall in normal play and during a cinematic, partial
and complete discard, pause and map restart. Compare the [known results](m0-comparisons.md#tu-clock-and-campaign-seed)
and [checkpoint decisions](m0-comparisons.md#tu-checkpoint-fallback) at
30 ticks/s. Retain the separate 25 ticks/s PAL50 reference cases in the
isolated replay only. With identical device events and packet arrivals, vary host delivery
and report the first differing frame, tick and field. Keep interpolation for
[M7](phase-1.md#m7-frame-presentation).

### Subsystem checks

- **Input and networking.** After a successful [zoom press](../versions/02.09.27.09809_TU1.5/source/game/player_control.cpp#L352-L377),
  release after 15 held updates and check that zoom stays selected. Repeat
  with 16 held updates and check that the saved level returns. Count the
  updates after the initial press. Verify mouse displacement is
  consumed once per input sample. Compare [packet slots](../versions/02.09.27.09809_TU1.5/source/networking/session/network_observer.cpp#L766-L789)
  using the [absolute clock and milliseconds](../versions/02.09.27.09809_TU1.5/source/networking/network_time.cpp#L33-L77).
- **Physics and rendering.** [havok_update](../versions/02.09.27.09809_TU1.5/source/physics/havok.cpp#L1397-L1427)
  calls an external world simulation using `game_tick_length` and explicit
  floating-point handling. Check how [render_frame](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L186-L248)
  releases and restores Havok update memory. Test the [native Havok adapter](phase-1.md#native-havok-adapter)
  against the M0 reference cases. Compare falling bodies, contacts,
  ray casts, constraints, vehicles and checkpoint restores tick by tick.
  The [surface test](../port/tests/test_tu_collision.py) checks point order
  and confirms that only complete surfaces reach the feature builder.
  It runs without a Havok world.
- **Media.** [Bink playback](../versions/02.09.27.09809_TU1.5/source/bink/bink_playback.cpp#L144-L213)
  can decode audio and video during rendering. Trace both throttle paths
  through video upload and sound routing. Verify decoding, pacing, channel
  mapping, synchronisation, skip, interruption and return to gameplay. Test
  engine-driven cinematics separately.

Use one reviewed decoding and streaming path. Check [decoder inputs and
distribution requirements](m0-step8.md#provenance-and-notices) before
adoption. Send audio through the [shared mixer](m0-mcpx.md#packet-ownership-and-output).
Check drift, starvation, device changes and unload without blocking the
audio callback. Compare timing against the original tick sequence.

## Engineering references

- **OpenCE.** Compare [shared desktop services](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/port/windows/README.md),
  [NV2A combiner decoding](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/port/linux/src/nv2a_psh.c)
  and [HRTF measurements](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/tools/harness/tests/test_hrtf.py).
  The measurement method is useful, but its Full HRTF reference differs
  from the light four-channel mode selected by [TU Debug](../versions/02.09.27.09809_TU1.5/source/sound/sound_dsound_xbox.cpp#L493).
- **[Kirklandsig's Halo 2 port](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/README.md#L370-L383).**
  Check how it identifies missing symbols, translates graphics to Vulkan
  and compares simulation ticks. Distinguish its native changes from its
  decompilation of the retail executable.

Record the upstream revision, TU callers and TU executable evidence for each decision.
Review provenance and licensing before incorporating any third-party code.
