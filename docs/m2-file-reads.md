# M2 native file reads and map copies

Build the [desktop host](m1-desktop-host.md#build-and-run) first for its
pinned SDL3 library. Run from the checkout root, using `python3` on Linux.

```sh
python port/build.py host
python port/tests/check_file_reads.py
python port/tests/check_file_reads.py --image "path/to/Halo 2.iso"
```

Both CI jobs use a generated DVD with six maps. The optional local run
repeats the test with a retail image. The [driver](../port/tests/check_file_reads.py)
builds a temporary x86 executable from the native service, sep27 headers
and selected whole functions from the original sources. It checks the
executable format, compares the fixture before and after, then removes
the test build, temporary cache slots and fixture. The local run also
copies the two smallest eligible solo maps. Allow about 200 MiB of scratch
space for the [M0 disc](m0-retail.md). No matching files or SDKs are required.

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
3. The [DVD header caller](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L545-L567)
   canonicalises the scenario path, reads 2,048 bytes and runs the original
   [cache_file_header_verify](../versions/02.09.27.09809/source/cache/cache_files.cpp#L185-L233).
   Keep [M1 validation](m1-offline-startup.md) first to bound strings,
   check tag ranges and verify shared references before using game code.
4. The [test](../port/tests/file_reads.cpp) supplies open map slots.
   `cache_file_read_ex` selects the current, UI, multiplayer shared or
   campaign shared handle and strips the top two offset bits. The
   [positional callback](../versions/02.09.27.09809/source/cseries/async_helpers.cpp#L433-L501)
   reads up to 256 KiB per step. A short read can complete a task.
   Check the byte count too. `cache_file_close` drains outstanding work.

## Threaded map copies

The [worker](../port/src/cseries/async_io.cpp) runs on an SDL thread.
Start it after mounting the DVD. A single producer submits work through
[sep27's async_task_add](../versions/02.09.27.09809/source/cseries/async.cpp#L247-L290).
The original 150 entries, free list, priority ordering, task IDs and
[comparison rules](../versions/02.09.27.09809/source/cseries/async_helpers.cpp#L873-L939)
remain in use. A running entry stays visible to category drains. The worker
executes a private copy of its 40-byte task outside the queue lock so
insertion cannot race the callback's changes to its offset. On retry the
worker publishes the updated task under the lock and takes the highest
priority work next.

The [DVD lock](../port/src/files/dvd.cpp) covers seek and transfer together.
Only explicitly supplied empty cache streams accept writes. The test owns
the private directory and transfers ownership of each open stream to a
bounded slot handle. No Xbox path can select an arbitrary writable host file.
Wait for completion with `async_io_wait` before consuming results or advancing
the copy state. A volatile flag alone cannot synchronise the two threads.
Finish the copy state machine and join the worker with `async_io_stop` before
releasing outstanding buffers or unmounting the DVD.

Follow [main_load_map](../versions/02.09.27.09809/source/main/loading.cpp#L240-L299)
to the [request and stop logic](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L582-L691).
The tests enter at the cache calls. They use a semaphore to pause after a
real transfer, before the worker posts the retry. No timing delay selects
the cancellation point.

| Case | Expected sep27 result |
| --- | --- |
| A new request of equal or higher priority arrives | The current copy halts. A pending replacement waits for cleanup. An urgent read can overtake the background retry. |
| Stop during a data block | The outstanding task finishes. The source closes and the buffer is released. The cleared slot header stays invalid. The open map remains available. |
| Stop after the final header write, before completion is published | The synthetic slot stays unloaded in memory. A later header read finds the completed bytes on disk. |
| Stop a pending request | Only its action is cleared. Its name survives and it runs as a precache. This is sep27 evidence. Shipping behaviour remains unverified. |
| Missing source or damaged body | The original open or realtime checksum check fails. Three failed attempts exhaust the retry limit. |
| Successful copy | The original state machine flushes data before writing the header. Open the new slot and compare every byte after its header against the DVD. |
| Shutdown with a full queue | Reprioritise a queued read, drain all 150 entries, join, restart and reject the retired task ID. |

## Evidence and limits

Windows x86 read all 30 [retail](m0-retail.md) cache headers through
`cache_file_read_header_from_dvd`. Each matched the bytes at the indexed
DVD extent. Both the fixture and retail runs exercised the three shared
routes, a two-step scenario read, an interrupted retry and remount.
This compares the callers with disc data. Shipping execution, loading
tags and reaching gameplay remain unverified.

The Windows retail run compared 69,167,616 bytes from the tutorial and
113,029,120 from the introduction after their headers. The slot header
contains the canonical path and a new modification date. The test checks
it separately through the original cache calls.

The harness supplies shared headers, two temporary solo slots and aligned
memory for the texture cache allocation. Storage still needs utility drive
discovery and persistent cache recovery. Repeat with renderer memory pressure and the actual frame
loop. Thread timing, power-loss durability and Shipping cancellation have
not been verified. Keep saves and profiles separate from cache storage.
