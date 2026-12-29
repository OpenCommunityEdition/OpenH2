# M2 physical memory and stages

## TU Debug on desktop x86

Run `python port/build.py game --report-only --check-release` from the repository root
(`python3` on Linux). The [driver](../port/tools/native_game.py) links a
[temporary test](../port/tests/tu_physical_memory.cpp) with the same full
TU physical and system allocators and page service objects it compiled for the game.
In Debug the test isolates TU’s `csmemset` and `csmemcpy` from `cseries.cpp` and catches
fatal assertions at `system_exit`. These test functions stay outside the game.

1. [TU startup](../versions/02.09.27.09809_TU1.5/source/shell/shell_xbox.cpp#L47-L57)
   calls [physical_memory_initialize](../versions/02.09.27.09809_TU1.5/source/cache/physical_memory_map.cpp#L87-L108).
   The [replay](m0-retail.md#observed-on-windows) observed a read-only
   reservation. The old desktop service rejected that request.
   [XPhysicalAlloc](../port/src/xbox/physical_memory.cpp) now passes
   the requested access to [Windows](../port/src/windows/physical_pages.cpp)
   or [Linux](../port/src/linux/physical_pages.cpp) at allocation time.
2. TU owns the stage bounds and journal. A fixed 4,097-byte tag allocation
   enables writes on two low pages. Debug fills them with `0xbeefbabe`.
   A write-combined allocation takes a high page. The host records the
   write-combine flag for queries on ordinary RAM. Freeing protects the
   pages again. Popping the level stage restores the parent bounds.
3. The [OS checks](../port/tests/physical_memory_checks.h) use `VirtualQuery`
   on Windows and a one-byte pipe read on Linux. The test checks an occupied
   range, the Debug fill, adjacent pages, minidump selection, repeated levels,
   disposal and restart. A collision reaches TU assertion 173 and preserves
   the existing mapping.

### Independent physical allocations

The local TU executable replay of `XMemAllocDefault` reached `XPhysicalAlloc`
with address `0xffffffff`, 32-byte alignment and writable access for a
17-byte request with attributes `0xa5821234`. The replay supplied the
page service. [Native physical memory](../port/src/xbox/physical_memory.cpp)
keeps these mappings separate from the fixed game reservation. It rounds
each size to whole pages and retains the original mapping for release
when the requested alignment exceeds one page. Cache flags are recorded
on ordinary host RAM. This does not provide GPU cache behaviour or Xbox
physical addresses.

The [desktop test](../port/tests/tu_physical_memory.cpp) holds the fixed
range and two other allocations at once. It changes access on the second
page of one allocation and checks that releasing the other leaves both
surviving mappings intact. The [restart test](m2-integration.md#tu-entry-and-shell)
repeats page allocation through the TU sound path and native default allocator.

### System pages

The [TU system allocator](../versions/02.09.27.09809_TU1.5/source/cseries/cseries_system_memory.cpp)
serves [debug memory](../versions/02.09.27.09809_TU1.5/source/cseries/debug_memory.cpp#L206-L211)
independently of the fixed reservation. The [host](../port/include/xbox/system_pages.h)
returns zeroed pages. [System pages](../port/src/xbox/system_pages.cpp)
record the owning allocation of each page in a 4 MiB table on x86. A
permission change can split one region, and Linux can merge neighbours.
Neither changes the allocation size or ownership.

A TU executable replay called `memory_set_protection` with simulated OS
services. Both no-access and read-only requests selected read-only pages.
A zero size caused no call. The high address bit distinguished physical
memory on Xbox. On desktop a system allocation can also have that bit set.
The native service checks ownership, keeps changes inside the usable
pages and sends physical requests through `XPhysicalProtect`. The
[page test](../port/tests/tu_physical_memory.cpp) changes the middle of
a three-page allocation, checks host access and rejects ranges that
include a guard or leave the allocation.

For a 4,097-byte request the TU executable requested 16 KiB and protected
the first and last pages read-only. It reported 8 KiB usable. A repeated
request allocated a new block because TU compared the total with the first
4 KiB guard. This local replay supplied the OS calls. Native Release omits
guards and reuses the block only if the request equals its usable size
in bytes. Both builds check growth, shrinkage, failed resize and freeing
on a zero-size request with the physical reservation active. The debug
memory manager and its callers still need linked startup verification.

### Fatal startup

Run the [local TU replay](m0-retail.md#repeat-the-tu-checks) and the Debug
[desktop entry test](m2-integration.md#tu-entry-faults-and-restart).
The replay returns null for the initial allocation in a separate TU instance.
The desktop test occupies one page first. Both use the original
[display_assert](../versions/02.09.27.09809_TU1.5/source/cseries/cseries.cpp#L163-L222)
with no debugger and observe the calls below.

| Input | Result |
| --- | --- |
| Nonfatal warning without a message | Log the version and location. Return without a stack walk, dump or fatal callbacks. |
| Initial allocation fails | Request a stack walk, call the editor save hook, log assertion 173 and the allocation failure, request fatal callbacks and raise the `stk` stack dump request. |
| The simulated dump request returns | Pass `NONE` and the original message to `handle_fatal_error`. The desktop checks `system_exit(NONE)`. The local replay follows [system_exit](../versions/02.09.27.09809_TU1.5/source/cseries/cseries_windows.cpp#L71-L74) to the entry of `main_halt_and_catch_fire`. |

On Windows x86, Clang inserted a frame pointer push before the original
`popad`. That shifted the register block and crashed the test before the
dump request. Keep the manual register save and both restores Xbox-only.
The desktop compiler owns its stack frame. The native checks establish call
order and arguments. They cannot establish the contents of a crash dump.

Release omits the TU assertion. If the reservation fails, native startup
prints the failure and exits before the first stage push. The [entry test](../port/tests/tu_entry.cpp)
occupies a page and checks its contents at process exit. A fresh process
then exercises normal startup. This checks early termination in isolation.

**Linked-game check · M2.14.** Repeat the occupied-range case on both desktops
with actual debug tracking, stack capture and fatal handling. Verify the
original failure location, preserved occupied page, termination before the
loop and successful fresh launch after releasing the page. Use the
[Debug and Release requirements](phase-1.md#native-debug-and-release-builds).
This remains mandatory for [R3](m0-retail.md#remaining-r3-checks) and the
combined M2 review.

## September code verification

Run the [x86 toolchain](phase-1.md#run-the-x86-check-locally) from the
repository root with `python port/build.py memory` on Windows or
`python3 port/build.py memory` on Linux. The [driver](../port/build.py)
checks the executable format, runs two startup and shutdown cycles and
removes the temporary build. Both CI jobs run this without game data or SDKs.

## Ownership and lifetime

1. Follow the [shell order](../versions/02.09.27.09809/source/shell/shell_xbox.cpp#L46-L106).
   The [sep27 allocator](../versions/02.09.27.09809/source/cache/physical_memory_map.cpp)
   owns stage bounds, the 64-entry journal and minidump selection.
   Both the memory check and the [sep27 verification build](m2-integration.md#september-code-verification-only)
   define `OPENH2_NATIVE`. Their shared [page service](../port/src/xbox/physical_memory.cpp)
   owns the mapping and page flags outside game state.
2. The engine sets the cached bit before dereferencing a physical address.
   Reserve `[0x80061000, 0x83145000)` at those exact addresses.
   [Windows](../port/src/windows/physical_pages.cpp) needs a large-address-aware
   x86 executable and reserves an inaccessible prefix for allocation granularity.
   [Linux](../port/src/linux/physical_pages.cpp) rejects an alternate mapping.
   Both require 4 KiB pages and enough user address space above 2 GiB.
   On collision, leave the occupant intact and report failure. After failed
   cold startup, remaining capacity is zero. Check this before entering the shell.
3. The [game state buffer](../versions/02.09.27.09809/source/saved_games/game_state_xbox.cpp#L64-L100)
   grows down from the high end. The CPU portion is writable. The GPU
   portion also reports write combining after `game_state_reset_mapping` at
   map startup. The port stores this flag for queries
   and uses ordinary writable host RAM. Hardware cache behaviour is unverified.
4. [Map configuration](../versions/02.09.27.09809/source/main/main_game.cpp#L717-L778)
   disposes the previous configuration before popping its stage. Pushing
   copies both parent bounds. A fixed [tag allocation](../versions/02.09.27.09809/source/cache/cache_files.cpp#L305-L327)
   of 4,097 bytes consumes 8,192 bytes at the low end. Ordinary allocations
   consume the high end. Explicit free protects the released pages and
   clears the Profile journal entry. Only a stage pop restores capacity.
   The native guards reject invalid stage order, live entries at pop,
   invalid frees and overflow. Disposal releases the whole reservation.

The [integration check](../port/tests/physical_memory.cpp) compiles the full
allocator and isolates the original game-state buffer and map configuration
functions from their translation units. A reduced options fixture, one
allocation callback pair, offline state and an error counter replace the
unavailable surrounding systems. The test drives shell and level transitions
directly. It covers an occupied address, partial pages, stale frees, journal
and space exhaustion, minidump selection, repeated levels and a change from
multiplayer to campaign. The [boot inventory](m2-boot-symbols.md) still
measures the original Xbox dependencies separately.

## Shipping comparison

With the [pinned disc and Unicorn](m0-retail.md#repeat-the-checks), run
`python port/tests/check_retail_memory.py --image "path/to/Halo 2.iso"`
locally. The [comparison](../port/tests/check_retail_memory.py) runs
bounded x86 instruction sequences with synthetic state. It stops before
external calls and checks arguments and stage bounds in the retail image.

| Shipping virtual address | Observed result |
| --- | --- |
| `0x12B400` to `0x12B43E` | Size `0x30E4000`, physical base `0x61000`, alignment 0, protection 4. Profile and the [2007 Debug reference](phase-1.md#2007-debug-reference) request read-only access initially. The sep27 verification path uses Shipping's writable allocation. |
| `0x214F10`, `0x123B00` | The game-state buffer occupies `0x3FE000` bytes. The CPU and GPU regions have sizes `0x3BE000` and `0x40000` and protection values 4 and `0x404`. |
| `0x123B59`, `0x123B6F`, `0x12096` | After supplying the allocation address and skipping file I/O, the [game state check](m2-integration.md#game-state-startup-and-shutdown) verifies the clear, allocation checksum, allocator placement, repeated initialisation and disposal of the globals. |
| `0x122941`, `0x18ED92`, `0x18EF34` | Tags grow upward. Level unload and map reconfiguration restore parent bounds without Profile's sweep over all unused pages. |
| `0x121DC` to `0x121F0` | Shipping clears the stage bounds and passes `0x80061000` for release. |

The addresses and argument meanings follow the sep27 callers and the
retail instruction sequences. The journal and explicit free protection
are retained Profile diagnostics. The comparison does not establish Xbox
kernel behaviour. Full shell startup, all eight real map callback pairs,
system allocation, Rockall, GPU and APU mappings remain separate checks.
