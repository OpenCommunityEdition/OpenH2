# M0 review of GuvenHuso's Step 8

**Keep Step 8 as the foundation for native services.** Its sep27 changes
are historical evidence. Use [TU Debug callers](phase-1.md#tu-15-migration)
for the port. The archive’s driver links game objects into the tests.
Removing the replacement physics leaves 51 game files unable to compile.
An explicit target for the SDL3 host, Vulkan surface, controls and PCM
can exercise both desktops while the [Havok review](phase-1.md#m0-havok-review)
proceeds. Keep unsupported game calls visible. No Step 8 implementation,
SDK, game file or change to sep27 ships with this review.

Read the [patch inventory](#patch-inventory), the [sep27 decisions](#the-13-sep27-edits)
and the [MCPX results](m0-mcpx.md) before taking code. Paths beginning
with `port/` below refer to the [pinned local archive](phase-1.md#step-8-foundation)
unless linked to this checkout. GuvenHuso reports reaching the menu and
Lockout on both systems. His Linux binary was cross-compiled on Windows.
We have yet to reproduce either run with our dependencies.

## Patch inventory

The reviewed archive is `OpenH2-native-port-step8-2026-12-25.zip` (SHA-256
`5ded96963b605d0f274beda0bebf34c934b5017c2523e9a943069e9427fb5eb3`).

Compared `openh2-port.patch` (SHA-256
`911b10b47794c3f277b26839b4bdd4947411f6e198d6deb2f7256aed386c781e`)
with the supplied snapshot, its base `5064962` and Phase 1 `96b46ed`.
The two Git revisions have identical `versions/` and `config/` trees.
Run the following from a clean checkout at either revision with the
extracted patch outside the repository.

```sh
git apply --check --exclude=.github/workflows/port.yml --exclude='port/include/havok/*' --exclude='port/src/havok/*' --exclude=port/tests/test_havok.cpp --exclude=port/tests/test_physics.cpp ../openh2-port.patch
```

| Check | Result and decision |
| --- | --- |
| Original base | All 318 entries apply. All resulting files agree with the supplied snapshot after normalising line endings. |
| Physics exclusion | Remove 158 headers, 16 implementation files and both tests. The remaining 142 entries apply to the base. |
| M0 branch | Our [workflow](../.github/workflows/port.yml) already exists. Keep it and add checks incrementally. The remaining 128 port entries and 13 sep27 edits pass the patch check. |
| Game inventory | The [Profile object list](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json) and source tree have the same 788 distinct C/C++ paths. Counts are blamlib 501, executable 5, graphicslib 80, libtiff 19, networkinglib 133, objectslib 36 and zlib 14. The entry point is `shell/shell_xbox.cpp`. Keep `shell/xbox/shell_xbox.cpp` separately. |
| Native selection | `port/port.json` omits only `memory/rockall_heap.cpp`. The first-fit replacement in `port/src/rockall_heap.cpp` is a [comparison candidate](phase-1.md#m0-network-allocator-comparison). Kirk's allocator remains preferred pending review. The filtered port adds 36 common units, one Windows or four Linux units and 11 test units. |

### Remaining physics dependencies

1. In `port/build.py`, replace implicit discovery in `sources` and `test`
   with checked source lists, drop the `include/havok` search path from
   `command` and give the desktop test its own entry point. Avoid linking
   both entry points and suppressing duplicate definitions.
2. Remove `test_havok` and `test_physics` calls and declarations from
   `port/tests/test_port.cpp` and `test_port.h`. Revisit the layout
   exceptions in `port/tools/check_layouts.py` for `hkRigidBody`,
   `hkWorldRayCastOutput` and `c_penetration_collector`. Verify fields,
   alignment and virtual calls before admitting each type.
3. Keep [sep27 world ownership](../versions/02.09.27.09809/source/physics/havok.cpp)
   from startup through map creation, simulation, contacts and teardown.
   No separate replacement initialiser surfaced in the remaining port code.
   Trace callbacks and allocation across the [adapter](phase-1.md#native-havok-adapter).
   Require a body creation, world step, contact and disposal twice with no
   stale listeners. Keep game impact sounds in this test.

### Windows x86 compile survey

In a disposable tree with the 141 entries, use Step 8's
`build.command(path, "windows")` for each selected source and test.
Replace `-c` with `-fsyntax-only -ferror-limit=1` and append the source
path. Clang 23.1.4 accepted **736 of 787** game units. The first diagnostic
was missing `hkbase/types/hkBaseTypes.h` in 43 and
`hkbase/memoryclasses/hkMemoryClassDefinitions.h` in eight. These are
include dependencies. A file may need only declarations or may have
further errors. For example, `game/player_control.cpp` includes
`physics/havok_component.h` then `physics/havok_referenced_object.h`.
`sound/game_sound.cpp` reaches physics through `physics/impacts.h`.

| sep27 directory | Blocked | Source names without `.cpp` |
| --- | ---: | --- |
| `ai/` | 1 | `path_obstacles` |
| `creatures/` | 1 | `creatures` |
| `devices/` | 1 | `device_machines` |
| `game/` | 3 | `aim_assist`, `game`, `player_control` |
| `items/` | 1 | `items` |
| `objects/` | 5 | `crates`, `damage`, `object_early_movers`, `objects`, `scenery` |
| `physics/` | 30 | `breakable_surfaces`, `character_physics`, `character_physics_definitions`, `character_physics_mode_dead`, `character_physics_mode_ground`, `character_physics_mode_sentinel`, `collision_bsp_physics_definitions`, `collision_instanced_geometry`, `collision_model_definitions`, `havok`, `havok_2nd_overflow_pool`, `havok_collision_damage`, `havok_component`, `havok_debug`, `havok_entity_iterator`, `havok_halo_external`, `havok_listeners`, `havok_memory`, `havok_memory_cleanup`, `havok_overflow_pool`, `havok_profile`, `havok_runtime_pool`, `havok_shapes`, `havok_startup_pool`, `havok_utilities`, `havok_vehicle_physics`, `havok_vehicle_physics_definitions`, `impacts`, `physics_model_definitions`, `physics_models` |
| `render/` | 1 | `render_section_visibility` |
| `scenario/` | 1 | `scenario` |
| `simulation/game_interface/` | 1 | `simulation_game_internal` |
| `sound/` | 1 | `game_sound` |
| `structures/` | 1 | `structure_bsp_definitions` |
| `units/` | 4 | `bipeds`, `unit_action_system`, `units`, `vehicles` |

**38 of 48** Windows port and test units passed the same check. Four
stopped at SDL3 headers (audio output, window, input and its test), five
at Vulkan headers (GPU, shader compiler, textures, Vulkan and GPU test)
and the decoder at libavcodec. Install the reviewed dependencies, repeat
the compile and record missing definitions separately at link time.
No game link, generated Linux build or device run was attempted here.

## The 13 sep27 edits

In an isolated checkout with the original Step 8 includes, the archive's
`python port/tools/check_xbox_path.py --base 5064962` found equal output for
all 13 files without `HALO2_PORT`. Repeating each comparison after removing
the replacement headers gave 12 equal and `game/player_control.cpp` blocked.
The tool uses the same patched include tree for both sides, checks headers
standalone and discards line markers and whitespace differences. Matching
inputs were unavailable. Run [object matching](matching.md) on each
affected unit and header consumer when available. Leave both September 15
configurations alone.

| File under [sep27](../versions/02.09.27.09809/source) | Decision before integration |
| --- | --- |
| `animations/codecs/compression_tools.h` | Check orientation alignment at each SIMD access. Restrict unaligned loads to proven sites. Compare aligned and unaligned quaternion outputs. |
| `animations/codecs/quantized_data_types.h` | Repeat for quantised data and stores. Avoid redefining every `movaps` in scope. Check adjacent memory and include order. |
| `camera/director.cpp` | Separate debug flying-camera behaviour from ordinary controls. Check first active user, console focus and another player's camera. |
| `game/player_control.cpp` | The patch adds mouse deltas scaled by π/3000 and elapsed time to controller zero. Resolve local ownership and verify equal turn for equal deltas at different render rates, paused and with stick input. |
| `input/input_xbox.cpp` | Keep one polling boundary and state getter if needed. Test focus loss, reconnect and one delta per update. |
| `interface/screens/screen_main_menu.cpp` | Qualify the method pointer only if Clang requires it. Exercise selection and sign-out through the existing slot. |
| `main/main_game.cpp` | Isolate direct map launch in local tests. Keep normal startup and prove a visible menu response independently of the loaded-map log. |
| `math/color_math.cpp` | Confirm the assembler needs alternate member names. Check size, offsets and packed colour results before introducing shadow types. |
| `networking/messages/network_message_queue.cpp` | Both scratch buffers reserve two bytes before a four-byte checksum offset. [Bitstream reset](../versions/02.09.27.09809/source/memory/bitstream.cpp#L1285-L1293) clears the indicated range. Test both boundaries with guard bytes and compare encoded bytes before accepting the larger native storage. Keep wire limits unchanged. |
| `shell/shell_xbox.cpp` | The pointer cast alone leaves section enumeration stubbed. Test the section containing `write_protect_code` and the failure path. |
| `sound/platform_sound_effects_xbox.cpp` | Keep host code away from APU registers. Model the state and reset observed by the game inside the audio service. |
| `sound/sound_dsound_xbox.cpp` | Reproduce failed initialisation before guarding global mix changes. Replace stack arithmetic for a fixed-argument `va_list` with a defined diagnostic path. Test startup failure and retry. |
| `tag_files/files_windows.cpp` | Check the handle cast against null, invalid and open handles on both hosts. Preserve the existing sentinel semantics. |

## Runtime dependencies and first tests

Paths in this table are relative to `port/src/`. The four
`xbox/*_stubs.cpp` files contain 139 stub declarations including C calling
conventions (122 online, 13 XAPI, three TIFF and one D3D8). Logging once
in `h2_port.cpp` cannot prove a path ran correctly. Record the operation,
caller and first unsupported result at runtime, including indirect calls.

| Stage and owner | Evidence and smallest check |
| --- | --- |
| Boot and exit · host | `xbox/xbox_memory.cpp` reserves 128 MiB at `0x80000000`. Test address round trips, occupied range failure and release. Review Windows large-address and relocation flags and Linux non-PIE linking. Inspect both x86 images and their runtime libraries. |
| Boot · Linux compatibility | `write_linux_copy` changes include separators and enum declarations. Diff generated files. Check widths, double alignment, bitfields, short wide characters at C library calls, virtual dispatch and callback conventions on both targets. |
| Disc, map and save · storage | `xbox/xbox_disc.cpp` reads XDVDFS. Test bounded reads, missing media and a map reload. In `xbox/xbox_saves.cpp` isolate create, find, reload and delete. Treat signatures as local only. |
| Menu and map · graphics | Follow `xbox/d3d8_device.cpp` through `gpu_present` to `vkQueuePresentKHR` in `gpu/gpu_vulkan.cpp`. Clear, draw a quad, resize, minimise and recover. Verify the shader lookup in `xbox/d3d8_draw.cpp` against actual program inputs before trusting its executable scan. |
| Menu and map · input | Trace SDL3 in `gpu/gpu_input.cpp` through `game_input.cpp`. Test keyboard, relative mouse and physical pads through menu, gameplay and four local slots. Extend `port/tools/check_startup.py` beyond map and Vulkan logs to a presented frame, audible output and visible input response. |
| Film and map · media | `media/decoder.cpp`, `xbox/bink.cpp` and `xbox/wma.cpp` need the selected FFmpeg decoders. Check a film against its audio clock, then skip, starve and unload. See [audio checks](m0-mcpx.md). |
| LAN, online and shutdown · networking | Pair `xbox/xbox_net.cpp` startup and cleanup twice. `net/net.cpp` uses a private `OH2N` transport. Test discovery, joining, play and disconnect separately. XOnline startup success leaves online and XHV voice stubs unresolved. Verify Blam-Network sessions, service failures and voice independently. |

## Provenance and notices

The archive carries the project's [AGPLv3 licence](../LICENSE).
Preserve GuvenHuso's authorship, obtain the original commits where possible
and retain upstream notices. This is an inventory for review. Clearance
of individual headers, generated inputs and linked distributions remains open.

| Origin in the archive | Evidence and remaining review |
| --- | --- |
| `port/README.md` lines 205–254 | The author attributes `include/xdk`, XDVDFS reader references, D3D8 resources, NV2A programs, textures and Linux sysroot tooling to [OpenCE at d63f8732](https://github.com/OpenCommunityEdition/OpenCE/tree/d63f8732) ([AGPLv3](https://github.com/OpenCommunityEdition/OpenCE/blob/d63f8732/LICENSE)). Trace each imported file and credit to its source. Verify interface declarations against public documentation, permitted symbols and game callers. Reject SDK headers and derivatives. Render and texture state numbers remain unconfirmed. |
| Host, media and game interfaces | The author cites public platform documentation, XDVDFS, ASF, FFmpeg's Bink reader, game calls and symbol sizes. Check Bink declarations and layout provenance separately. Kirk's film notes are credited as background. Verify Linux package hashes and licences before distributing any runtime files. |
| Mixer | The author cites game routing, DirectSound documentation, I3DL2 and public register notes. The filter, resampling and effect choices are provisional. Keep their attribution and measure each independently. |
| `port/include/generated` | Twelve stand-ins cover eight damaged-media messages, the save image, fallback font, screen shader and UI progress samples. Keep locally extracted originals private. Record any substitutions and exclude affected results from parity evidence. Trace source and permissions before packaging any replacement. |
| [SDL 3.4.22](https://github.com/libsdl-org/SDL/blob/4efb4a0d95e8187a77f2574d197e6843e483c5bf/LICENSE.txt) | zlib licence. Preserve the notice and identify modifications. Check the Windows shared build and the Linux runtime separately. |
| [Vulkan-Headers 1.4.370](https://github.com/KhronosGroup/Vulkan-Headers/blob/ca4ece43971296ea761ab4d80425b2bdc142db71/LICENSE.md) and [glslang 16.7.0](https://github.com/KhronosGroup/glslang/blob/d1af4663be4afac702c852479b233a93272165b9/LICENSE.txt) | Retain applicable Apache-2.0 and MIT notices per header and glslang's individual component notices. Include the statically linked default resource limits. Check the installed x86 loader and driver separately. |
| Optional validation dependencies in `port/tools/libraries.py` | Keep [layer exceptions](https://github.com/KhronosGroup/Vulkan-ValidationLayers/blob/8f746234a8b4db6e0f1f2c24124b9135d7a4b81f/LICENSE.txt), [utility](https://github.com/KhronosGroup/Vulkan-Utility-Libraries/blob/v1.4.370/LICENSE.md) and [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools/blob/340b4c41f92610d914abbf3754ba2354856a580f/LICENSE) Apache-2.0 notices and [SPIRV-Headers](https://github.com/KhronosGroup/SPIRV-Headers/blob/fb1379425b16e58dcbdda7be0f8604a7f5cdce78/LICENSE) file exceptions. Resolve the utility tag to an immutable revision before use. |
| [FFmpeg 8.1.4](https://github.com/FFmpeg/FFmpeg/blob/b591b1fc0f69af869a2462963b96ef8aeeb456b6/LICENSE.md) | The archive's custom `port/libraries/ffmpeg` replaces configure output and statically links Bink video, Bink DCT/RDFT audio and WMAv1/v2. Verify every compiled source, generated define and final link map for both systems before relying on the claimed LGPL-2.1-or-later subset. Review attribution, licence text, corresponding source, modifications and ability to relink with a modified library against the [upstream guidance](https://ffmpeg.org/legal.html). |

Before taking any dependency, record its exact revision, content checksum,
source, usage and notices alongside the chosen build. Keep private review
inputs out of CI. Repeat this review for changes since the pinned archive.
