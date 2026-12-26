# M2 native file reads

Build the [desktop host](m1-desktop-host.md#build-and-run) first for its
pinned SDL3 library. Run from the checkout root, using `python3` on Linux.

```sh
python port/build.py host
python port/tests/check_file_reads.py
python port/tests/check_file_reads.py --image "path/to/Halo 2.iso"
```

Both CI jobs use a generated DVD with four maps. The optional local run
repeats the test with a retail image. The [driver](../port/tests/check_file_reads.py)
builds a temporary x86 executable from the native service, sep27 headers
and selected whole functions from the original sources. It checks the
executable format, compares the fixture before and after, then removes
the test build and fixture. No matching files or SDKs are required.

## Reading order

1. [File references](../versions/02.09.27.09809/source/tag_files/files.cpp)
   supply the original path. [file_open](../versions/02.09.27.09809/source/tag_files/files_windows.cpp)
   resolves relative paths under `d:\` and maps errors back to game codes.
   The [native service](../port/src/xbox/files.cpp) accepts existing DVD
   files for reading only. Each four-byte token has a separate cursor.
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

## Evidence and limits

Windows x86 read all 30 [retail](m0-retail.md) cache headers through
`cache_file_read_header_from_dvd`. Each matched the bytes at the indexed
DVD extent. Both the fixture and retail runs exercised the three shared
routes, a two-step scenario read, an interrupted retry and remount.
This compares the callers with disc data. Shipping execution, loading
tags and reaching gameplay remain unverified.

The test steps one request at a time. Closing its handle between steps
leaves the replacement file untouched. Storage still needs the real
[worker queue](../versions/02.09.27.09809/source/cseries/async.cpp),
synchronisation around handle lifetime and the shared stream before
concurrent use, and writable cache storage. Exercise priority, failures
and cancellation of an actual map copy across a load transition then.
Keep writable drives, saves and profiles separate from DVD data.
