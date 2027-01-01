# M2 native file reads and map copies

## TU file references

The game target and storage tests use the same [desktop file service](../port/src/files/file_references.cpp).
The game compiles the full [TU file reference object](../versions/02.09.27.09809_TU1.5/source/tag_files/files.cpp).
The [test driver](../port/tools/native_game.py) isolates the TU reference
and path functions because general file access still needs platform calls.
The [driver](../port/tests/check_tu_reads.py) reads the volume creation
time directly from the disc for comparison with each map lookup. The
tests also check the secondary drive across remounts and [player profile
creation](m2-integration.md#tu-profile-io-on-disk).

## TU scenario digest

The [TU cache loader](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp)
feeds the tag header, tag data and BSP to the [scenario verifier](../versions/02.09.27.09809_TU1.5/source/cache/cache_file_verification.cpp).
In the matching executable, `cache_file_verification_initialize` passes
4 to both `XCalculateSignatureBegin` and `XCalculateSignatureGetSize`.
The [desktop service](../port/src/xbox/secure_signature.cpp) uses BCrypt
or OpenSSL to produce the same 20-byte SHA-1 digest as the
[TU replay](../port/tests/check_tu_startup.py). This legacy comparison
does not authenticate a map or establish trust in its contents.
It works without a persistent drive. Saved games still need the local
key and use their own HMAC-SHA256 requests.

Run `python port/build.py game --report-only --check-release`.
The [worker test](../port/tests/tu_reads.cpp) supplies two synthetic
tables in place of executable data and turns on TU failure reporting.
It checks a split update across a save, a changed byte, cancellation
and outstanding requests at unmount. The full verifier still needs the
player-supplied tables and a linked map load on each desktop. Check
known and unknown scenarios, failure reporting and BSP transitions
there before signing off R3.

## TU queued map reads

Run `python port/build.py game --report-only` on Windows or Linux x86.
The [test](../port/tests/check_tu_reads.py) generates a small disc with
different headers at identical offsets. For a private Windows run set
`OPENH2_TEST_ISO` to the retail ISO path for that command. This also requires
the [local replay inputs](m0-retail.md#repeat-the-tu-checks). It checks the
disc hash before reading the 15 campaign and 12 multiplayer maps.

The [x86 test](../port/tests/tu_reads.cpp) supplies four open DVD handles to
[TU `cache_file_read_ex`](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L318-L353).
It compares the active, menu, multiplayer shared and campaign shared headers
with direct reads. The [TU worker](../versions/02.09.27.09809_TU1.5/source/cseries/async.cpp)
runs the complete [file callbacks](../versions/02.09.27.09809_TU1.5/source/cseries/async_helpers.cpp)
on a desktop thread.
The caller waits for completion before checking the bytes or closing a handle.

| Case | Expected result |
| --- | --- |
| Last page read-only | TU assertion at `async_helpers.cpp` line 123 before enqueue. The test intercepts exit and restores write access. |
| 256 KiB plus 512 bytes | One retry, one completion and the exact bytes at offset 512. |
| 1,024 bytes requested with 512 left | Report 512 and leave the rest of the buffer untouched. |
| Closed handle | Report one invalid handle error. The failed seek leaves the count and buffer untouched. |

The [original callback](../versions/02.09.27.09809_TU1.5/source/cseries/async_helpers.cpp#L549-L578)
also ran in the pinned TU executable with simulated kernel reads. It checked
every page before submitting the task. The x86 test repeats after joining
the worker, freeing the pages and remounting the disc in the same process.
The Windows run passed on the reference ISO.

## TU worker order and shutdown

The [queue test](../port/tests/tu_async.cpp) includes the full worker to
hold dispatch until all four tasks are ready. The pinned executable ran
the same sequence with simulated thread, semaphore and callback services.
Both assign IDs 0, 257, 514 and 771. Raising the third request to blocking
priority puts it ahead of the second. It retries once, then finishes.
The last three completions are 257, 0 and 771. A retired ID can no longer
change priority.

On desktop the worker leaves a request visible while running its callback.
The callback uses a private copy so another request can compare offsets
during a transfer. On retry the worker puts the updated offset back under
the queue lock. A completion flag publishes the result to polling callers.
The test observes transfers outside the disc and queue locks.

The shell owns the worker lifetime. Desktop disposal stops submissions,
wakes an idle worker or lets a busy one drain, then joins it before
releasing its locks and detaching the transfer buffer. A test callback
waits for shutdown before requesting a retry. It must finish before
disposal returns. The next run starts with an empty queue and fresh
counters. The test also checks the byte counters across the signed and
unsigned 32-bit limits.

The test supplies status lines and observes blocking I/O profile calls.
It leaves sound idle disabled. The separate [TU entry and restart
checks](m2-integration.md#tu-entry-faults-and-restart) run a queued
callback through normal and interrupted launches.

## TU persistent slots

The same command runs [`tag_files_open` and `tag_files_close`](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.cpp#L710-L720)
with a private utility directory and a fresh x86 process for each launch.
Allow 1.5 GiB for six fixed-size slots. The driver removes its temporary files
on exit. Each launch reads [TU preferences](m2-integration.md#tu-global-preferences)
before opening tags and flushes the current language and build after closing them.
The [TU shell test](m2-integration.md#tu-tag-file-startup-and-shutdown)
also checks temporary slots and handle lifetime across restarts.

The TU executable with simulated file services requested deletion of all
six slots on both utility drives for each changed field. Matching values
kept the slots. The native test changes language and build separately
through the TU setters. Each change must leave six empty headers on the
next launch. Restoring the headers must allow warm discovery again.

Counting only cache operations, the worker completes 24 tasks on a cold launch. Each slot needs a create,
size query, resize and header write. To isolate discovery from map copying,
the driver then supplies just the first 2,048 bytes of each slot. It fills
the path as [the TU copy caller does](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L1012).
Warm discovery uses 18 tasks. Each slot needs a create, size query and read.
The test checks every accepted header against disk and every rejected header
against zeroes. Each warm launch must leave all six disk headers unchanged.
The disc stays read-only.

[Slot validation](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L426-L557)
depends on the slot order. For each independent checksum change, both the
[executable replay](../port/tests/check_tu_startup.py) and the native worker
check all six results. These are the rejected slots in the Windows disc test.

| Changed checksum | Rejected cached headers |
| --- | --- |
| Multiplayer shared | Multiplayer shared, Ascension and the campaign introduction |
| Campaign shared | Campaign shared and the tutorial |
| Menu, Ascension, introduction or tutorial | Only the changed slot |

For each shared file the map uses, TU assigns the result of that check to
`valid`. The last one wins. The tutorial checks campaign shared last, so it
survives a stale multiplayer shared slot in this test. Restoring each checksum
returns all six slots to use. These results cover discovery. They do not
establish that dependent resources load successfully during play.

## TU map copies on one worker

The [copy test](../port/tests/tu_cache_copy.h) starts with an empty utility
directory. It verifies the disc, then requests the menu and both shared
files before the scenarios. The [TU copy loop](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L871-L1311)
chooses a slot, clears its old header, checks each copied block and publishes
the new header after the realtime checksum agrees. The desktop caller
acquires the completion flag before reading the worker's results.

On the final map the test pauses the worker between the first read and
write. It calls `cache_files_copy_stop` and checks that TU retains the
buffer until the pending task finishes. The cancelled map must stay
unavailable with a cleared header in memory and on disk.

The test requests that map again and [stops it while pending](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L683-L703).
TU keeps the name and clears the action. The request still runs as a
precache with a 256 KiB buffer instead of the requested level's 1 MiB.
The pinned executable with simulated services made the same decision
for a generated menu map. After every successful copy,
`cache_file_open`, `cache_file_read_ex` and `cache_file_close` read
the complete body back for comparison with the disc. A fresh process must
accept all six slots in 18 tasks.

The generated disc contains six maps. The private run uses all 30 files.
The test supplies physical pages for the texture buffer and runs outside
a game session. Repeat under texture eviction with the live tag loader. The following loader replay is a separate check.

## TU tag reads through the worker

With `OPENH2_TEST_ISO` set, the same command now repeats the
[local scenario replay](m0-retail.md#repeat-the-tu-checks) using the x86 worker
for reads past the header. The TU executable owns the loader, chooses the file
and offset and checks completion. The [test driver](../port/tests/check_tu_reads.py)
supplies cached headers and updates the paths when a slot changes maps.

A fresh [x86 process](../port/tests/tu_reads.cpp) reopens the slots. For
each requested range the worker opens the source on the read-only disc,
calls `async_copy_position`, flushes the temporary slot and closes the source.
The test clears the buffer before `async_read_position` reads the slot back.
The driver checks the disk header, stored bytes and returned bytes against
independent expectations before delivering the result to the TU caller.
The loader's short read tests truncate the result at this boundary.

The generated disc exercises all six slots. One transfer spans 256 KiB
and a final 2,048 bytes. The TU callback alternates reads and writes.
If the last read returns only 1,536 bytes, the copy stops after three
callbacks. Only the first 256 KiB count as copied. The final sector stays
unchanged. A complete retry takes four callbacks and replaces that sector.

On Windows the TU replay loaded and unloaded the menu, 15 campaign and
12 multiplayer scenarios with 158,749 tag entries. This checks the worker
and the original loader together. The replay still supplies header callbacks,
waits synchronously and uses isolated processes. It does not measure streaming
performance, exercise the map copy state machine or link the game.

## September code verification

The remaining checks use sep27 only. See the [TU Debug replay](m0-retail.md#observed-on-windows)
for startup and tag loads with simulated services.

Build the [desktop host](m1-desktop-host.md#build-and-run) first for its
pinned SDL3 library. Use the [game toolchain](m2-integration.md#build-boundaries)
for the worker's C++ exceptions. Windows CI selects LLVM 23.1.4 before
this check. Run from the checkout root, using `python3` on Linux.

```sh
python port/build.py host
python port/tests/check_file_reads.py
python port/tests/check_file_reads.py --image "path/to/Halo 2.iso"
```

Both CI jobs use a generated DVD with seven maps. The optional local run
repeats the test with a retail image. The [driver](../port/tests/check_file_reads.py)
builds a temporary x86 executable from the native service, sep27 headers
and selected whole functions from the original sources. It checks the
executable format, compares the fixture before and after, then removes
the test build, temporary cache slots and fixture. Use a local file system
with hard links and allow 1.5 GiB for the six fixed-size slots. Sparse
allocation reduces actual disk use where supported. The fixture and
retail runs use separate private directories. No matching files or SDKs
are required.

## Reading order

1. [File references](../versions/02.09.27.09809/source/tag_files/files.cpp)
   supply the original path. [file_open](../versions/02.09.27.09809/source/tag_files/files_windows.cpp)
   resolves relative paths under `d:\` and maps errors back to game codes.
   The [native service](../port/src/xbox/files.cpp) accepts existing DVD
   paths for reading only. Each four-byte token has a separate cursor.
   Closing the [image](../port/src/files/dvd.cpp) drops all tokens before
   freeing its directory. Reopening the same path cannot revive a token.
2. For an eight-byte request three bytes before EOF, `ReadFile` returns
   three bytes. The original `file_read` advances by three and reports
   failure. The native service rejects seeks outside the file. After a
   failed seek, the caller must set a valid position again.
3. The [DVD header caller](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L562-L585)
   canonicalises the scenario path, reads 2,048 bytes and runs the original
   [cache_file_header_verify](../versions/02.09.27.09809/source/cache/cache_files.cpp#L193-L244).
   Keep [M1 validation](m1-offline-startup.md) first to bound strings,
   check tag ranges and verify shared references before using game code.
4. The [test](../port/tests/file_reads.cpp) checks DVD and recovered slots.
   `cache_file_read_ex` selects the current, UI, multiplayer shared or
   campaign shared handle and strips the top two offset bits. The
   [positional callback](../versions/02.09.27.09809/source/cseries/async_helpers.cpp#L439-L507)
   reads up to 256 KiB per step. A short read can complete a task.
   Check the byte count too. `cache_file_close` drains outstanding work.

## Threaded map copies

The [worker](../port/src/cseries/async_io.cpp) runs on an SDL thread.
Start it with [async_initialize](m2-integration.md#real-math-and-async-startup)
after mounting the DVD. A single producer submits work through
[sep27's async_task_add](../versions/02.09.27.09809/source/cseries/async.cpp#L247-L290).
The original 150 entries, free list, priority ordering, task IDs and
[comparison rules](../versions/02.09.27.09809/source/cseries/async_helpers.cpp#L879-L945)
remain in use. A running entry stays visible to category drains. The worker
executes a private copy of its 40-byte task outside the queue lock so
insertion cannot race the callback's changes to its offset. On retry the
worker publishes the updated task under the lock and takes the highest
priority work next.

The [DVD lock](../port/src/files/dvd.cpp) covers seek and transfer together.
Only [mounted utility slots](#utility-drives-and-persistent-recovery),
[global preferences](m2-integration.md#dvd-and-global-preferences) and
[font copies](m2-integration.md#font-startup) accept writes.
No Xbox path selects an arbitrary writable host file.
Wait for completion with `async_yield_until_done` before consuming results or advancing
the copy state. A volatile flag alone cannot synchronise the two threads.
Finish the copy state machine and join the worker with `async_dispose` before
releasing outstanding buffers or unmounting the DVD. After the last callback,
the worker's owner restores the default task buffer. This lets the caller free
its temporary buffer even if another worker never starts.

Follow [main_load_map](../versions/02.09.27.09809/source/main/loading.cpp#L240-L299)
to the [request and stop logic](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L587-L706).
When closing a map, `cache_file_block_until_not_busy` waits on the worker
for the same five categories in sep27 order.
The tests enter at the cache calls. They use a semaphore to pause after a
real transfer, before the worker posts the retry. No timing delay selects
the cancellation point.

| Case | Expected sep27 result |
| --- | --- |
| A new request of equal or higher priority arrives | The current copy halts. A pending replacement waits for cleanup. An urgent read can overtake the background retry. |
| Stop during a data block | The outstanding task finishes. The source closes and the buffer is released. The cleared slot header stays invalid. The open map remains available. |
| Stop after the final header write, before completion is published | The synthetic slot stays unloaded in memory. A later header read finds the completed bytes on disk. |
| Stop a pending request | Only its action is cleared. Its name survives and it runs as a precache. See the separate [TU result](#tu-map-copies-on-one-worker). |
| Missing source or damaged body | The original open or realtime checksum check fails. Three failed attempts exhaust the retry limit. |
| Successful copy | The original state machine flushes data before writing the header. Open the new slot and compare every byte after its header against the DVD. |
| Shutdown with a full queue | Reprioritise a queued read, drain all 150 entries, join, restart and reject the retired task ID. |

## Utility drives and persistent recovery

1. Start with the [sep27 slot table](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L222-L229)
   and [paths](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L1756-L1808).
   The [native mount](../port/src/files/utility_drive.cpp) takes an existing
   private directory for one DVD and the six paths and capacities from
   [retail_mount_utility_drives](../port/src/cache/retail.cpp). The file test
   checks these against sep27's callers. Mount after DVD validation. This enables `Z:` and holds an
   exclusive lock until DVD shutdown. [cseries_initialize](m2-integration.md#cseries-and-runtime-state)
   calls `XMountSecondaryUtilityDrive` to enable `N:` before the worker
   starts. Closing the DVD resets both drives. Keep profiles and saves
   outside this directory.
2. [tag_files_open](../versions/02.09.27.09809/source/cache/cache_files.cpp#L538-L548)
   calls [cache_files_initialize](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L258-L275).
   A language or build change clears the active slots. The file check supplies
   the two values to the original getters and setters. The separate
   [shell check](m2-integration.md#tag-file-startup-and-shutdown) reads
   persisted preferences on restart.
3. [cached_map_files_open_all](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L424-L560)
   removes obsolete slots 006–019 on both drives, opens the six active
   files and checks their lengths through the worker. The first wrong
   length also invalidates every later slot. The original resize callback
   seeks to the requested length and calls `SetEndOfFile`. The probe
   zero-initialises automatic storage because sep27 writes a fresh local
   header after resizing.
4. For correctly sized slots, the native reader rejects unterminated paths
   and names and invalid usage flags before sep27 verifies the header.
   Only slot 1 requires a matching DVD checksum in the [2004 check](m0-retail.md#map-and-save-evidence).
   [TU Debug](m0-retail.md#observed-on-windows) checks all six warm slots. Discovery does not rescan
   the body. A new copy checks shared creation dates before transferring
   the body and the realtime checksum before publishing a header.
5. [main_loading_idle](../versions/02.09.27.09809/source/main/loading.cpp#L84-L185)
   selects the main menu, multiplayer shared and campaign shared in order
   with no active scenario or selected campaign level. On a warm restart
   the same calls leave valid copies alone. Close tags, join the worker
   and close the DVD to release the slot handles and directory lock.

| Xbox location | Host files in the private directory | Purpose |
| --- | --- | --- |
| `Z:\` | `z-cache000.map`, `z-cache001.map` | Multiplayer shared and campaign shared |
| `N:\` | `n-cache002.map`, `n-cache003.map` | Main menu and multiplayer |
| `N:\` | `n-cache004.map`, `n-cache005.map` | Two solo slots |

The generated-disc run exits mid-copy after flushing the cleared header.
A new process finds one missing solo map, copies it again and verifies
the data. Other cases change the checksum, shared dates, header fields,
slot length or preferences. The driver checks that a linked slot cannot
overwrite a separate file and removes its directories after each run.

## Evidence and limits

Windows x86 read all 30 [retail](m0-retail.md) cache headers through
`cache_file_read_header_from_dvd`. Each matched the bytes at the indexed
DVD extent. Both the fixture and retail runs exercised the three shared
routes, a two-step scenario read, an interrupted retry and remount.
This checks September callers with disc data. Native TU tag loading
and gameplay remain unverified.

After a process restart on Windows, the main menu, two shared maps,
tutorial and introduction matched all 854,248,448 bytes after their
headers. The test checks the headers separately because the copy path
writes the canonical path and modification date.

This test uses isolated directories, a controlled startup state and
aligned memory for texture allocation. Repeat full copies with persistent
preferences, player storage selection, renderer pressure and a real frame
loop as the shell comes online. The test covers process exit. Power loss, Shipping
timing and Linux retail runs remain unverified.
