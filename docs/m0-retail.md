# M0 retail reference and Profile vs Shipping audit

**The supplied disc's executable matches [Kirk's pinned retail target](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/README.md#L240-L250).**
Use sep27 for the source and Shipping for native behaviour. The first confirmed
difference is the executable type in session advertisements and join checks.
Do not change the matching source or disable version checking.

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
checks header, footer, version, [size limits](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L36-L42),
tag extents and signatures, then compares each
[declared shared creation date](../versions/02.09.27.09809/source/cache/cache_files_windows.cpp#L493-L506).
Nonempty file extents, directory tables and the XDVDFS volume descriptor
must occupy separate bytes. The reader checks for overlap before hashing files.
For example, the introduction declares two dependencies and the other 14
solo caches declare three. Follow the usage flags for every map.
These structural checks leave payload decoding and first menu load open.

## Repeat the checks

Run from the repository root with Python 3.9 or newer and the [x86 toolchain](phase-1.md#run-the-x86-check-locally).
Use `python3` on Linux. Both CI jobs run only the asset-free checks below.

```sh
python -m unittest discover -s port/tests
python port/tools/check_retail_build.py --profile-only
```

For local retail checks, use the original image path. The inventory also
defaults to `orig/retail/Halo 2.iso`. Keep JSON reports under the ignored
`orig/retail/` directory. No extraction or SDK is required. Install Unicorn
in a local Python environment for the last check only.

```sh
python port/tools/retail_inventory.py "path/to/Halo 2.iso"
python -m pip install unicorn==2.1.4
python port/tools/check_retail_build.py --image "path/to/Halo 2.iso"
```

Check `matches_usa_europe_disc` for a full DVD image. A game partition alone
has a different hash. An unfamiliar executable is inventoried with `matches_reference` false.
The [build check](../port/tools/check_retail_build.py) stops before emulation
in that case. Verify its provenance and locate its routines independently
before comparing it. Hashes never select native behaviour.

## Build and admission results

Windows x86, Clang 23.1.4, sep27 source at `dc5d4de`. The harness compiles
the named shell and networking definitions in isolation with `DEBUG` undefined
and `ignore_version_checking` false. It checks the host image format and runs
the resulting program. The original Profile executable and linker map remain
unavailable for object or binary comparison.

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

The [build string check](../versions/02.09.27.09809/source/shell/shell.cpp#L175-L189)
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

Both CI jobs check isolated Profile routines and synthetic disc data. The
retail comparison above ran locally on Windows. Native game behaviour remains
untested on both platforms. No hardware or whole-system emulator trace is available.

| Area and owner | Input and sep27 caller | Retail evidence and first difference | Next check |
| --- | --- | --- | --- |
| Build and data · cache and saved games | Send the four build strings through the checks used by [cache headers](../versions/02.09.27.09809/source/cache/cache_files.cpp#L235-L252) and [game state](../versions/02.09.27.09809/source/saved_games/game_state.cpp#L1009-L1018). | Both predicates accept only the exact string in this set. Full readers and diagnostics remain unverified. | M1 open the disc read-only. M2 exercise actual headers and failed reads. M3 load the menu, save and reload. |
| Campaign and simulation · physics | One fixed tick with an active body. [Game update](../versions/02.09.27.09809/source/game/game.cpp#L589-L606) calls [havok_update](../versions/02.09.27.09809/source/physics/havok.cpp#L1385-L1421) between object update and movement. | At `0x311100` the disc passes the same timing pointer to `0x30FCB0` then `0x30FEF0`. Kirk identifies [collision then integration](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_step_sequence.cpp#L19-L26). No tick result yet. | M2 after Havok review, trace step duration, reciprocal, FPU state, contact order and resulting body state. Repeat after checkpoint restore. |
| Presentation · audio | Initialise [platform_sound_initialize](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L425-L494), then move a source past a stationary listener. | Both sources select light four-channel HRTF. Setter names disagree as detailed below. PCM and spatial effects are unverified. | M1 capture PCM. M2 trace listener commits and compare pitch, channel levels and arrival times. |
| Presentation and input · input and renderer | One controller action at the menu. Trace [input_update to user_interface_update](../versions/02.09.27.09809/source/main/main.cpp#L259-L290) and [render_frame](../versions/02.09.27.09809/source/main/main_render.cpp#L393-L401). | The menu cache is present. First response tick, viewport and NV2A output are unknown until boot. | M1 verify device events and presentation. M3 compare one menu transition, then repeat with independent player views. |
| Networking and social · session management | Replay the eight remote tuples above and check [matchmaking eligibility](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L598-L611). | Shipping requires type 4 at the tested join gate. [Scoring, built-in hoppers and candidate comparisons](m0-network-services.md#client-cases) agree in isolated tests. Live joins and service results remain open. | M1 reproduce the Shipping fields in native tests. M2 exercise search and actual joins separately. Verify System Link and Blam-Network play independently. |

### Audio evidence to resolve

Profile sets rolloff immediately and Doppler later. Kirk's
[driver reconstruction](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/sound_driver_initialization.cpp#L114-L137)
labels the two calls in reverse. In the disc's initialisation path starting
at `0x21E4B0`, trace the following calls through their wrappers.

| Call site | Value and apply flag | Destination offset and dirty bit |
| --- | --- | --- |
| `0x21E556` | 3.048, 0 | `+0x68`, `0x08` |
| `0x21E572` | 0, 0 | `+0x6C`, `0x10` |
| `0x21E5FA` | 0, 1 | `+0x70`, `0x20` |

These are static observations. Confirm which fields the mixer consumes
before assigning the discrepancy to a build or a decompiler label. Keep
the [engine's per-source Doppler calculation](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L2294-L2304)
and verify that the device does not apply a second shift. The
[MCPX requirements](phase-1.md#mcpx-audio-through-sdl3) remain in force.
