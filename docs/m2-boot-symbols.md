# M2 boot symbol inventory

**Historical sep27 inventory.** Both x86 checks use the same 788 paths for
code verification. Use the [TU Debug inventory](m2-integration.md#reading-the-native-report)
for native game progress.

[The sep27 entry point](../versions/02.09.27.09809/source/shell/shell_xbox.cpp#L46-L106)
depends on Xbox services before the first game frame. The [M1 executable](m1-desktop-host.md)
has its own test entry point. Keep running it separately. The
[sep27 verification driver](m2-integration.md#september-code-verification-only) uses the original entry with the desktop
services and records the actual executable link separately from this survey.

## Reproduce on each desktop

Use the [host prerequisites](m1-desktop-host.md#build-and-run) plus
`llvm-nm` and `llvm-ar` on PATH. Use `lld-link` on Windows and `ld.lld`
on Linux. On Ubuntu install the `llvm` package alongside the CI build tools.
Run from a clean checkout. Use `python3` on Linux.

```sh
python port/build.py host
python port/tools/boot_symbols.py
python -m unittest discover -s port/tests -p test_boot_symbols.py
```

Open `build/port/windows/boot-symbols.json` or
`build/port/linux/boot-symbols.json`. The [CI jobs](../.github/workflows/port.yml)
publish each report separately as `boot-symbols-Windows-x86` and
`boot-symbols-Linux-x86`. A successful job means the inventory ran.
Check `entry`, `summary` and the specific symbols for actual progress.
Keep generated objects, archives, probes and images out of distributions.
The survey removes its temporary directory and never runs a game binary.

## Reading the report

1. **Check inputs.** [The driver](../port/tools/boot_symbols.py) checks
   each [Profile object](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json)
   against its sep27 source path. The tree also contains Windows tool
   sources. Use the Xbox manifest and define `_XBOX` for the game units.
   Each `units` key is a relative path.
   Check the executable's `shell/shell_xbox.cpp` separately from blamlib's
   `shell/xbox/shell_xbox.cpp`. The [host modules](../port/port.json)
   compile separately. No matching SDK, September 15 source, Step 8 patch,
   alternative physics or game assets enter the survey.
2. **Check compilation.** A unit with `blocked` records its first Clang
   error, location and missing header if applicable. It contributes no
   definitions. More errors can appear as each dependency is resolved.
   The survey uses C11 or C++17, SSE2, Microsoft extensions, short wide
   characters and separate function and data sections. It disables C++
   operator names for sep27's `and` member and delays template parsing.
   Linux enables Microsoft enum forward declarations while preserving
   Clang's GNU version macros for system headers. The probes check eight-byte
   double alignment, eight-byte long doubles and two-byte wide characters.
   Keep those game types away from incompatible Linux library interfaces.
   Each emitted object must be i386 COFF or ELF32. Compilation alone cannot
   verify the Xbox ABI.
   If Linux stops at an incomplete `string_id` or `e_network_game_hopper`
   field, keep the first diagnostic in `before_enum_retry`. Retry once
   with [the existing string IDs](../versions/02.09.27.09809/source/tag_files/string_ids.h)
   and the exact [hopper definition](../versions/02.09.27.09809/source/game/multiplayer_game_hopper.h#L17-L21)
   included early. A temporary header omits the moved enum at its old
   location, preserving line numbers. The source tree stays untouched.
   The final counts include recovered objects. Subtract `summary.recovered`
   from `summary.compiled` for the first pass. This survey change applies
   only to affected objects and still needs ABI checks before game use.
3. **Start with direct references.** [The five probes](../port/tools/boot_roots.py)
   take function addresses using sep27 declarations. This exposes calls
   beyond a blocked parent. `roots.boot` covers selected entry, shell and
   loop setup calls, including [game system initialisers](../versions/02.09.27.09809/source/game/game.cpp#L227-L320).
   `systems` preserves all 68 rows in source order. Disposal runs in reverse.
   `map_memory` preserves the eight [memory callback pairs](../versions/02.09.27.09809/source/main/main_game.cpp#L96-L132).
   Inline decorator methods already have bodies. No stub supplies a missing
   game operation. Frame, map, network and shutdown sets overlap.
4. **Follow the raw symbol.** For example, look up the symbol from
   `roots.boot.physical_memory_initialize` in `symbols`. Check
   `referenced_by` for compiled callers and `source_candidates` for possible
   implementations. Inspect their `units` entries. Name matches in source
   are hints only. Only an exact linker name can satisfy a reference.
   The [regression test](../port/tests/test_boot_symbols.py) checks a wrong
   overload and the actual provider.
5. **Separate the counts.** `summary.unresolved` counts distinct unsatisfied
   strong object and probe references plus additional names diagnosed by
   LLD. `links` records which archive links complained. The links omit
   runtime libraries and the SDL host, so the lists include compiler helpers,
   library calls and data. Linkers can report references from unused parts of
   selected objects and differ in dead-section handling. Neither the union
   nor the sum of the phases measures how many functions must be written.
   A blocked source can hide additional calls or resolve many names at once.

## First integration checks

Use the original call order and the following checks alongside the reports.
These are also evidence for operations missing from link diagnostics, such
as indirect calls and register access.

| Stage and owner | Source evidence | Smallest check |
| --- | --- | --- |
| Entry and exit · shell | [Profile code protection and launch data](../versions/02.09.27.09809/source/shell/shell_xbox.cpp#L108-L199) use `XGetLaunchInfo`, module and section walks and `VirtualProtect`. Profile also has a structured exception filter. | Compare the [Shipping entry and title checks](m2-integration.md#shell-boundary-and-title-launch). Keep debugger services separate from retail boot requirements. |
| Preinitialisation · graphics | [Rasterizer startup](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_main.cpp#L257-L360) selects video flags, calls `CreateDevice`, presents once and releases the device before physical memory startup. | Trace creation, first present, release and failure. Verify a textured quad separately through NV2A translation. |
| Boot and shutdown · memory | [Physical memory](m2-physical-memory.md) requests the fixed range at `0x80061000` for `0x30E4000` bytes, using a masked physical address. [System memory](../versions/02.09.27.09809/source/cseries/cseries_system_memory.cpp#L45-L78) also needs virtual allocation. | Run `python port/build.py memory` for the native allocation and stage checks. Keep [Rockall virtual methods](../versions/02.09.27.09809/source/memory/rockall_heap.cpp#L59-L98) and [allocator selection](m0-network-allocator.md#selection-checks) separate. |
| Shell and maps · storage | [Shell setup](../versions/02.09.27.09809/source/shell/shell.cpp#L53-L111) opens tags. [File reads](../versions/02.09.27.09809/source/tag_files/files_windows.cpp#L321-L490) use handles and exact lengths. Generated damaged-media, fallback font and screen shader inputs are runtime data dependencies. | Run the [threaded reads and map-copy checks](m2-file-reads.md#threaded-map-copies) after building the host. Verify [utility drive recovery](m2-file-reads.md#utility-drives-and-persistent-recovery) across restarts. Repeat under texture cache pressure and in the main loop. Keep derived retail data local. |
| Frame and exit · input | [Xbox shutdown](../versions/02.09.27.09809/source/input/input_xbox.cpp#L551-L572) closes XInput handles. [The host](../port/src/gpu/gpu_input.cpp) owns SDL gamepads. Its `gpu_input_dispose()` cannot satisfy Xbox `input_dispose()`. | Test both lifetimes and reconnect when the game path runs. |
| Boot and map · physics | [Havok startup](../versions/02.09.27.09809/source/physics/havok.cpp#L359-L389) allocates game state, shapes, contacts and pools. | Resolve [Havok provenance and interfaces](m0-havok.md) before the first world step. Check startup, reset and disposal independently. |
| Boot and frame · sound | [DirectSound startup](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L425-L494) and [APU table reads](../versions/02.09.27.09809/source/sound/platform_sound_effects_xbox.cpp#L191-L206) need more than SDL playback. | Model the state in the [MCPX service](m0-mcpx.md), keep hardware addresses off the host, verify spatial PCM and release. |
| Boot, service and exit · networking | [Transport](../versions/02.09.27.09809/source/networking/transport/transport.cpp#L239-L285) reaches XNet, Winsock and XOnline. [Online tasks](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp#L116-L133) allocate state and dispose pending work. | Test offline startup, first local request, service loss and shutdown twice. Keep [live access and LAN](m0-network-services.md) as separate checks. |

## Limits

The [M0 survey](m0-step8.md#windows-x86-compile-survey) used a privately
patched include tree and syntax checks on 787 game units. This inventory
surveys all 788 units with `OPENH2_NATIVE` undefined, including the original
Rockall caller. The separate memory check enables the native page service.
Compare future reports with the same compiler, flags and
inputs. Keep rechecking the real entry point as dependencies become
available. Only a linked, running game can establish the executed path.
