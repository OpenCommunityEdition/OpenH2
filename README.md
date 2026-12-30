<h1 align="center">OpenH2</h1>

<p align="center">
  A native port of the original Xbox version of <em>Halo 2</em> for Windows, Linux and Android.
</p>

<p align="center">
  <a href="https://github.com/OpenCommunityEdition/OpenH2/actions/workflows/port.yml"><img src="https://github.com/OpenCommunityEdition/OpenH2/actions/workflows/port.yml/badge.svg?branch=main" alt="Native port checks on main"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-blue" alt="License: AGPL-3.0"></a>
</p>

<p align="center">
  <a href="#progress">Progress</a> ·
  <a href="#try-the-desktop-host">Build the host</a> ·
  <a href="docs/phase-1.md">Roadmap</a> ·
  <a href="#contributing">Contribute</a>
</p>

<p align="center">
  <a href="https://discord.gg/opence"><img src="docs/discord.svg" alt="Join the OpenCE Discord" width="470"></a>
</p>

OpenH2 aims to preserve how Halo 2 plays, looks and sounds on the original Xbox,
from a solo campaign checkpoint to a four-player split-screen match. We're bringing
the original engine to Windows and Linux x86 first. Android ARM64 follows after
desktop parity and the desktop enhancements are complete.

**The game is still in development and isn't playable yet.** You can build the
standalone desktop host today. OpenH2 includes no game files. Playing will require
your own copy of Halo 2.

## Progress

**[W0–W5 · Development workflow](docs/phase-1.md#development-workflow-optimisation)**

On hold · [M2 · Engine integration](docs/phase-1.md#m2-work-packages) · [R3 · TU 1.5 Debug parity audit](docs/m0-retail.md#r3--tu-behaviour-with-retail-data)

`████░░░░░░░░░░░░░░░░` **2 of 9 milestones reviewed** · M0 and M1 were reviewed before the TU migration.

[TU 1.5 Debug](versions/02.09.27.09809_TU1.5/source) is the sole game source
and defines how OpenH2 should behave. The Xbox retail ISO supplies game data.
A local replay of the TU executable accepted all 30 retail map headers
and loaded and unloaded tags for all 28 scenarios with simulated services.
The native game still cannot link. The first interactive menu is planned for M3.

<details>
<summary>Progress by milestone</summary>

| [Milestone](docs/phase-1.md#implementation-order) | Status | What it delivers |
| --- | --- | --- |
| [M0 · Reference tests](docs/m0-review.md) | ✅ Reviewed | Reference inventory and automated Windows and Linux checks |
| [M1 · Desktop host](docs/m1-review.md) | ✅ Reviewed | A standalone window with graphics, input, audio and disc access |
| **[M2 · Engine integration](docs/phase-1.md#m2-work-packages)** | **⏸ On hold** | **Connect the original engine to native graphics, audio, storage, physics and networking** |
| M3 · First boot | ⬜ Planned | An interactive main menu with sound, profiles and settings |
| M4 · First playable mission | ⬜ Planned | Play through one mission, including combat, driving and checkpoint recovery |
| M5 · Full campaign and multiplayer | ⬜ Planned | All missions, co-op, split-screen, System Link and online play |
| [M6 · Xbox parity](docs/phase-1.md#m6-release-rehearsal) | ⬜ Planned | Verify the full Xbox experience on Windows and Linux |
| [M7 · Desktop features](docs/phase-1.md#m7-essential-desktop-enhancements) | ⬜ Planned | MCC and Vista data support, display options and custom controls |
| [M8 · Android and release](docs/phase-1.md#m8-android-arm64) | ⬜ Planned | Test Android ARM64 and verify all three platforms before release |

</details>

### Native compilation

The [Windows and Linux builds](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52747296496)
attempt to compile all [810 TU 1.5 Debug source files](config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json).
Only complete x86 objects count. Host services, isolated tests and replacements
contribute nothing to these totals. The [link reports](docs/m2-integration.md#reading-the-native-report) list missing definitions.
The percentages measure compilation only.

| Target | Source files compiled | % | Files | Blocked |
| --- | --- | ---: | ---: | ---: |
| Windows x86 | `███████████████░░░░░` | 78.02% | 632 / 810 | 178 |
| Linux x86 | `███████████████░░░░░` | 75.19% | 609 / 810 | 201 |

<details>
<summary>Progress by source folder</summary>

| Folder | Windows x86 | Files | Linux x86 | Files |
| --- | --- | ---: | --- | ---: |
| `.` | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 |
| `ai` | `███████████████████░` | 58 / 59 | `██████████████████░░` | 55 / 59 |
| `animations` | `█████████████░░░░░░░` | 6 / 9 | `█████████████░░░░░░░` | 6 / 9 |
| `bink` | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 |
| `bitmaps` | `████████████████████` | 7 / 7 | `████████████████████` | 7 / 7 |
| `cache` | `█████████░░░░░░░░░░░` | 5 / 11 | `█████████░░░░░░░░░░░` | 5 / 11 |
| `camera` | `████████████████████` | 9 / 9 | `████████████████████` | 9 / 9 |
| `creatures` | `██████████░░░░░░░░░░` | 1 / 2 | `██████████░░░░░░░░░░` | 1 / 2 |
| `cseries` | `████████████████░░░░` | 17 / 21 | `████████████████░░░░` | 17 / 21 |
| `cutscene` | `████████████████░░░░` | 5 / 6 | `████████████████░░░░` | 5 / 6 |
| `data_mining` | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 | `░░░░░░░░░░░░░░░░░░░░` | 0 / 1 |
| `debug` | `████████████████████` | 8 / 8 | `████████████████████` | 8 / 8 |
| `decorators` | `░░░░░░░░░░░░░░░░░░░░` | 0 / 4 | `░░░░░░░░░░░░░░░░░░░░` | 0 / 4 |
| `devices` | `███████████████░░░░░` | 3 / 4 | `███████████████░░░░░` | 3 / 4 |
| `dialogs` | `████████████████████` | 1 / 1 | `████████████████████` | 1 / 1 |
| `editor` | `████████████████████` | 3 / 3 | `██████░░░░░░░░░░░░░░` | 1 / 3 |
| `effects` | `██████████████████░░` | 19 / 21 | `██████████████████░░` | 19 / 21 |
| `errors` | `████████████████████` | 1 / 1 | `████████████████████` | 1 / 1 |
| `game` | `████████████████░░░░` | 28 / 34 | `████████████████░░░░` | 28 / 34 |
| `geometry` | `██████████░░░░░░░░░░` | 1 / 2 | `██████████░░░░░░░░░░` | 1 / 2 |
| `hs` | `█████████████░░░░░░░` | 6 / 9 | `█████████████░░░░░░░` | 6 / 9 |
| `input` | `██████████░░░░░░░░░░` | 2 / 4 | `██████████░░░░░░░░░░` | 2 / 4 |
| `interface` | `██████████████████░░` | 119 / 128 | `██████████████████░░` | 116 / 128 |
| `items` | `████████████████████` | 6 / 6 | `████████████████████` | 6 / 6 |
| `libtiff` | `█████████████░░░░░░░` | 15 / 22 | `███████████░░░░░░░░░` | 13 / 22 |
| `main` | `██████████████████░░` | 10 / 11 | `████████████████░░░░` | 9 / 11 |
| `math` | `██████████████████░░` | 11 / 12 | `██████████████████░░` | 11 / 12 |
| `memory` | `█████████████████░░░` | 16 / 18 | `█████████████████░░░` | 16 / 18 |
| `models` | `████████████████████` | 5 / 5 | `████████████████████` | 5 / 5 |
| `networking` | `██████████████████░░` | 92 / 101 | `████████████████░░░░` | 82 / 101 |
| `objects` | `████████████░░░░░░░░` | 11 / 18 | `████████████░░░░░░░░` | 11 / 18 |
| `physics` | `██████░░░░░░░░░░░░░░` | 15 / 45 | `██████░░░░░░░░░░░░░░` | 15 / 45 |
| `rasterizer` | `████░░░░░░░░░░░░░░░░` | 11 / 54 | `████░░░░░░░░░░░░░░░░` | 11 / 54 |
| `render` | `████████████░░░░░░░░` | 16 / 25 | `████████████░░░░░░░░` | 15 / 25 |
| `saved_games` | `████████████████████` | 8 / 8 | `████████████████████` | 8 / 8 |
| `scenario` | `████████████████░░░░` | 4 / 5 | `████████████████░░░░` | 4 / 5 |
| `shaders` | `████████████████████` | 2 / 2 | `████████████████████` | 2 / 2 |
| `shell` | `█████████████░░░░░░░` | 2 / 3 | `█████████████░░░░░░░` | 2 / 3 |
| `simulation` | `███████████████████░` | 36 / 37 | `███████████████████░` | 36 / 37 |
| `sound` | `███████████████░░░░░` | 21 / 28 | `███████████████░░░░░` | 21 / 28 |
| `structures` | `███████████████░░░░░` | 6 / 8 | `███████████████░░░░░` | 6 / 8 |
| `tag_files` | `█████████████████░░░` | 6 / 7 | `██████████████░░░░░░` | 5 / 7 |
| `test` | `████████████░░░░░░░░` | 3 / 5 | `████████████░░░░░░░░` | 3 / 5 |
| `text` | `█████████████░░░░░░░` | 4 / 6 | `█████████████░░░░░░░` | 4 / 6 |
| `toolbox` | `███████████████░░░░░` | 3 / 4 | `███████████████░░░░░` | 3 / 4 |
| `units` | `█████████████░░░░░░░` | 8 / 12 | `█████████████░░░░░░░` | 8 / 12 |
| `visibility` | `████████████████████` | 7 / 7 | `████████████████████` | 7 / 7 |
| `zlib` | `████████████████████` | 15 / 15 | `████████████████████` | 15 / 15 |

</details>

<details>
<summary>What runs today in separate tests</summary>

| Area | What works today |
| --- | --- |
| [Desktop host](docs/m1-desktop-host.md) | Open a Vulkan window, process keyboard, mouse and controller input, and play test audio through SDL3. |
| [Game data](docs/m1-offline-startup.md) | Start offline and validate a player-supplied Xbox retail ISO without modifying it. |
| [TU Debug entry and shell](docs/m2-integration.md#tu-entry-and-shell) | Run launch, device rejection, a simulated fault and shutdown with test callbacks for missing services. |
| [TU Debug physical memory](docs/m2-physical-memory.md) | Reserve read-only pages, allocate and free level memory, and restart with the original TU allocator. |
| [TU Debug cache readers](docs/m0-retail.md#repeat-the-tu-checks) | Run 21 header cases and check short string reads on both desktops. Check [queued reads](docs/m2-file-reads.md#tu-queued-map-reads) and restart. The real-disc tests run locally on Windows. |
| [TU Debug join checks](docs/m0-network-services.md#tu-debug-join-checks) | Check 30 remote builds and 19 cases covering session class, invitations, slots and squad state before joining. |
| [TU Debug ranking and playlists](docs/m0-network-services.md#tu-debug-ranking-and-playlists) | Check XP changes, skill thresholds, seven built-in playlists and candidate ordering without a server. |
| [TU Debug profiles](docs/m2-integration.md#tu-profile-records-and-completion) | Check profile creation and failed reads in memory. [Track a profile on disk](docs/m2-integration.md#tu-tracked-profiles) across menu and campaign memory changes. |
| [TU Debug game state](docs/m2-integration.md#tu-game-state-startup-and-shutdown) | Open both temporary save files, read back direct and queued writes, and restart after a busy file. |
| [TU Debug rendering](docs/m0-comparisons.md#tu-frame-and-layer-order) | Check frame order, split-screen detail and layer selection with simulated graphics calls. |
| [TU Debug audio](docs/m0-mcpx.md#tu-debug-audio-decisions) | Compare Doppler pitch for moving sources and listeners. Replay the initial device calls locally. |
| [TU Debug simulation clock](docs/m0-comparisons.md#tu-clock-and-campaign-seed) | Compare time and campaign random state through pauses, slow frames and changes in available network ticks. |

The following tests preserve earlier September code for verification only.
They do not establish TU Debug parity.

| Area | September verification coverage |
| --- | --- |
| [File access](docs/m2-file-reads.md) | Read files, cancel threaded map copies and recover the local map cache. |
| [Engine startup](docs/m2-integration.md#m27-combined-review) | Run the original startup, shutdown and restart paths in isolation, including failure cases. |
| [Player profiles](docs/m2-integration.md#custom-player-profiles) | Find profiles, restore controller selections, [create and save](docs/m2-integration.md#creating-and-saving-profiles) on the file worker and reload after restart. |

</details>

## Try the desktop host

The host runs without game files or Xbox SDKs. Follow the [platform setup
guide](docs/m1-desktop-host.md#build-and-run) for the compiler, 32-bit libraries,
Vulkan driver and audio requirements. Run these commands from the repository root.
The first build downloads pinned versions of SDL3 and the Vulkan headers.

**Windows**

```powershell
python port/build.py host
.\build\port\windows\desktop_host.exe
```

**Linux**

```sh
python3 port/build.py host
./build/port/linux/desktop_host
```

A blue window means the host is running. Hold **W** to add red, a mouse button
to add green or **A** on an Xbox controller to add blue. Press **Esc** to exit.
To check a retail ISO separately, follow the [read-only disc checks](docs/m1-offline-startup.md#run-locally).

## What we're working towards

The [Phase 1 roadmap](docs/phase-1.md) covers the first public release.

- **Xbox parity.** Preserve campaign, local co-op, multiplayer and System Link.
  Translate NV2A graphics to Vulkan and reproduce MCPX spatial audio, including
  HRTF and Doppler. Bring matchmaking, ranks and social features to Blam-Network.
- **Bring your own game.** The Xbox retail ISO supplies the game data. Support
  for existing Halo 2 installations from The Master Chief Collection and Halo 2
  for Windows Vista is planned before release.
- **Desktop options.** Once Xbox parity is verified, add widescreen and ultrawide
  support, frame interpolation, frame rate controls and rebindable inputs.
- **Android.** Bring the same engine to ARM64 and verify all three game data
  sources on Windows, Linux and Android before publishing builds.

## Contributing

Start a feature branch from `main` and open a pull request against `main`.
Read [AGENTS.md](AGENTS.md) and the [coding standards](CODINGSTANDARDS.md).
Keep game files, SDKs, symbols and local test data out of commits.

| If you're working on… | Start here |
| --- | --- |
| Native services | [Port source](port/src), [tests](port/tests) and [Windows and Linux CI](.github/workflows/port.yml) |
| Engine integration | [TU 1.5 Debug game target](docs/m2-integration.md#native-game-target) and [current work packages](docs/phase-1.md#m2-work-packages) |
| Behaviour comparisons | [TU 1.5 Debug audit](docs/m0-retail.md#r3--tu-behaviour-with-retail-data) and [comparison tools](docs/m0-comparisons.md) |
| Xbox code matching | [Project layout](docs/project.md), [SDK setup](docs/setup.md) and [matching guide](docs/matching.md) |

## Xbox code matching

OpenH2 builds on the [Halo 2 Xbox decompilation](https://github.com/OpenCommunityEdition/halo2).
[TU 1.5 Debug](versions/02.09.27.09809_TU1.5/source) defines the game code
and how OpenH2 should behave. The [Xbox retail ISO](docs/m0-retail.md)
supplies game data. We keep [sep27](versions/02.09.27.09809/source) and
[both September 15 builds](versions/02.09.15.09656/source) for code verification
only. The [migration plan](docs/phase-1.md#tu-15-migration) tracks TU compatibility
with retail data.

The results below compare compiled functions against the Xbox originals.
We track native builds and in-game behaviour separately.

<details>
<summary>Xbox build setup and matching results by configuration</summary>

Use Python 3.12+, [Ninja](https://ninja-build.org/) and your own matching XBE
and map files. See [SDK setup](docs/setup.md) for the Xbox, Havok and Rockall
dependencies. For example, to check the September 15 symbols build on Windows
or Linux x86-64, supply `halo2symbols.xbe` and `halo2symbols.map` together.

| Configuration | Xbox executable | Main compiler flags |
| --- | --- | --- |
| `symbols` | September 15 `halo2symbols.xbe` | `/Od /GS /Gs100` |
| `profile` | September 15 `halo2profile.xbe` | `/O2 /Gz /Gs100` |
| `sep27` | September 27 `halo2profile.xbe` | `/O2 /Gz` |
| `tu15_debug` | March 20, 2007 `halo2debug.xbe` | `/O2 /Oy- /DDEBUG` |

```sh
python -m pip install -r requirements.txt
python bootstrap.py --orig "path/to/Halo 2 02.09.15.09656 - Sep 15 2004"
ninja symbols
```

Use `ninja profile` or `ninja sep27` with the corresponding files.
[TU 1.5 setup](docs/setup.md#xbox-tu-15-debug) uses upstream's reconstructed
map. With the four Xbox configurations set up, run `ninja progress` to verify matching and
`ninja readme` to refresh these results.

<!-- progress: written by `ninja readme`, do not edit -->
### Complete

| Build | | Versions | Functions |
|---|---|---|--:|
| **Sep 15 2004** [`02.09.15.09656`](versions/02.09.15.09656/source) | Xbox | `profile` `symbols` | 46,239 |
| **Sep 27 2004** [`02.09.27.09809`](versions/02.09.27.09809/source) | Xbox | `sep27` | 19,368 |
| **Mar 20 2007** [`02.09.27.09809_TU1.5`](versions/02.09.27.09809_TU1.5/source) | Xbox | `tu15_debug` | 26,662 identified |
<!-- /progress -->

The TU comparison covers identified functions in a reconstructed map.
See the [matching audit](docs/m0-retail.md#fresh-xbox-object-matching) for
the coverage limits and the [TU verification steps](versions/02.09.27.09809_TU1.5/source/README.md#checking-the-build).

The following folder breakdowns record the three September 2004 builds
at the [pre-migration baseline](https://github.com/OpenCommunityEdition/OpenH2/commit/6d441e32f18cdd477843a3d22edb99b33b5013ff).

### 02.09.15.09656, Sep 15 2004, "symbols" configuration (unoptimized, with asserts)

**100.000%** of the code matches: 26,951 of 26,951 functions, 800 of 800 files complete.

`████████████████████`

<details>
<summary>Progress by source folder</summary>

| Folder | Code matched | | Functions | Files complete |
|---|---|--:|--:|--:|
| `ai` | `████████████████████` | 100.00% | 2,314 / 2,314 | 59 / 59 |
| `animations` | `████████████████████` | 100.00% | 654 / 654 | 9 / 9 |
| `bink` | `████████████████████` | 100.00% | 26 / 26 | 1 / 1 |
| `bitmaps` | `████████████████████` | 100.00% | 127 / 127 | 7 / 7 |
| `cache` | `████████████████████` | 100.00% | 438 / 438 | 10 / 10 |
| `camera` | `████████████████████` | 100.00% | 214 / 214 | 9 / 9 |
| `creatures` | `████████████████████` | 100.00% | 34 / 34 | 2 / 2 |
| `cseries` | `████████████████████` | 100.00% | 545 / 545 | 21 / 21 |
| `cutscene` | `████████████████████` | 100.00% | 109 / 109 | 6 / 6 |
| `data_mining` | `████████████████████` | 100.00% | 143 / 143 | 1 / 1 |
| `debug` | `████████████████████` | 100.00% | 172 / 172 | 8 / 8 |
| `decorators` | `████████████████████` | 100.00% | 65 / 65 | 4 / 4 |
| `devices` | `████████████████████` | 100.00% | 75 / 75 | 4 / 4 |
| `dialogs` | `████████████████████` | 100.00% | 5 / 5 | 1 / 1 |
| `editor` | `████████████████████` | 100.00% | 58 / 58 | 3 / 3 |
| `effects` | `████████████████████` | 100.00% | 633 / 633 | 21 / 21 |
| `errors` | `████████████████████` | 100.00% | 16 / 16 | 1 / 1 |
| `game` | `████████████████████` | 100.00% | 1,452 / 1,452 | 32 / 32 |
| `geometry` | `████████████████████` | 100.00% | 39 / 39 | 2 / 2 |
| `hs` | `████████████████████` | 100.00% | 1,207 / 1,207 | 9 / 9 |
| `input` | `████████████████████` | 100.00% | 54 / 54 | 4 / 4 |
| `interface` | `████████████████████` | 100.00% | 4,002 / 4,002 | 125 / 125 |
| `items` | `████████████████████` | 100.00% | 236 / 236 | 6 / 6 |
| `libtiff` | `████████████████████` | 100.00% | 182 / 182 | 22 / 22 |
| `main` | `████████████████████` | 100.00% | 349 / 349 | 11 / 11 |
| `math` | `████████████████████` | 100.00% | 365 / 365 | 12 / 12 |
| `memory` | `████████████████████` | 100.00% | 375 / 375 | 18 / 18 |
| `models` | `████████████████████` | 100.00% | 47 / 47 | 5 / 5 |
| `networking` | `████████████████████` | 100.00% | 3,352 / 3,352 | 98 / 98 |
| `objects` | `████████████████████` | 100.00% | 819 / 819 | 18 / 18 |
| `physics` | `████████████████████` | 100.00% | 1,966 / 1,966 | 45 / 45 |
| `rasterizer` | `████████████████████` | 100.00% | 1,246 / 1,246 | 54 / 54 |
| `render` | `████████████████████` | 100.00% | 657 / 657 | 25 / 25 |
| `saved_games` | `████████████████████` | 100.00% | 332 / 332 | 8 / 8 |
| `scenario` | `████████████████████` | 100.00% | 175 / 175 | 5 / 5 |
| `shaders` | `████████████████████` | 100.00% | 23 / 23 | 2 / 2 |
| `shell` | `████████████████████` | 100.00% | 25 / 25 | 3 / 3 |
| `simulation` | `████████████████████` | 100.00% | 1,702 / 1,702 | 37 / 37 |
| `sound` | `████████████████████` | 100.00% | 1,082 / 1,082 | 28 / 28 |
| `structures` | `████████████████████` | 100.00% | 98 / 98 | 8 / 8 |
| `tag_files` | `████████████████████` | 100.00% | 116 / 116 | 7 / 7 |
| `test` | `████████████████████` | 100.00% | 22 / 22 | 4 / 4 |
| `text` | `████████████████████` | 100.00% | 247 / 247 | 6 / 6 |
| `toolbox` | `████████████████████` | 100.00% | 52 / 52 | 5 / 5 |
| `units` | `████████████████████` | 100.00% | 849 / 849 | 12 / 12 |
| `visibility` | `████████████████████` | 100.00% | 163 / 163 | 7 / 7 |
| `zlib` | `████████████████████` | 100.00% | 89 / 89 | 15 / 15 |

</details>

### 02.09.15.09656, Sep 15 2004, "profile" configuration (optimized)

**100.000%** of the code matches: 19,288 of 19,288 functions, 787 of 787 files complete.

`████████████████████`

<details>
<summary>Progress by source folder</summary>

| Folder | Code matched | | Functions | Files complete |
|---|---|--:|--:|--:|
| `ai` | `████████████████████` | 100.00% | 1,847 / 1,847 | 58 / 58 |
| `animations` | `████████████████████` | 100.00% | 347 / 347 | 9 / 9 |
| `bink` | `████████████████████` | 100.00% | 22 / 22 | 1 / 1 |
| `bitmaps` | `████████████████████` | 100.00% | 40 / 40 | 7 / 7 |
| `cache` | `████████████████████` | 100.00% | 264 / 264 | 10 / 10 |
| `camera` | `████████████████████` | 100.00% | 133 / 133 | 9 / 9 |
| `creatures` | `████████████████████` | 100.00% | 23 / 23 | 2 / 2 |
| `cseries` | `████████████████████` | 100.00% | 329 / 329 | 20 / 20 |
| `cutscene` | `████████████████████` | 100.00% | 74 / 74 | 6 / 6 |
| `data_mining` | `████████████████████` | 100.00% | 82 / 82 | 1 / 1 |
| `debug` | `████████████████████` | 100.00% | 132 / 132 | 8 / 8 |
| `decorators` | `████████████████████` | 100.00% | 25 / 25 | 4 / 4 |
| `devices` | `████████████████████` | 100.00% | 58 / 58 | 4 / 4 |
| `dialogs` | `████████████████████` | 100.00% | 5 / 5 | 1 / 1 |
| `editor` | `████████████████████` | 100.00% | 39 / 39 | 3 / 3 |
| `effects` | `████████████████████` | 100.00% | 371 / 371 | 21 / 21 |
| `errors` | `████████████████████` | 100.00% | 7 / 7 | 1 / 1 |
| `game` | `████████████████████` | 100.00% | 1,148 / 1,148 | 32 / 32 |
| `geometry` | `████████████████████` | 100.00% | 15 / 15 | 2 / 2 |
| `hs` | `████████████████████` | 100.00% | 1,143 / 1,143 | 9 / 9 |
| `input` | `████████████████████` | 100.00% | 35 / 35 | 3 / 3 |
| `interface` | `████████████████████` | 100.00% | 3,474 / 3,474 | 125 / 125 |
| `items` | `████████████████████` | 100.00% | 183 / 183 | 6 / 6 |
| `libtiff` | `████████████████████` | 100.00% | 105 / 105 | 19 / 19 |
| `main` | `████████████████████` | 100.00% | 249 / 249 | 11 / 11 |
| `math` | `████████████████████` | 100.00% | 184 / 184 | 12 / 12 |
| `memory` | `████████████████████` | 100.00% | 235 / 235 | 16 / 16 |
| `models` | `████████████████████` | 100.00% | 29 / 29 | 5 / 5 |
| `networking` | `████████████████████` | 100.00% | 2,644 / 2,644 | 98 / 98 |
| `objects` | `████████████████████` | 100.00% | 606 / 606 | 18 / 18 |
| `physics` | `████████████████████` | 100.00% | 997 / 997 | 44 / 44 |
| `rasterizer` | `████████████████████` | 100.00% | 634 / 634 | 52 / 52 |
| `render` | `████████████████████` | 100.00% | 381 / 381 | 25 / 25 |
| `saved_games` | `████████████████████` | 100.00% | 189 / 189 | 8 / 8 |
| `scenario` | `████████████████████` | 100.00% | 134 / 134 | 5 / 5 |
| `shaders` | `████████████████████` | 100.00% | 5 / 5 | 2 / 2 |
| `shell` | `████████████████████` | 100.00% | 19 / 19 | 3 / 3 |
| `simulation` | `████████████████████` | 100.00% | 1,436 / 1,436 | 37 / 37 |
| `sound` | `████████████████████` | 100.00% | 555 / 555 | 28 / 28 |
| `structures` | `████████████████████` | 100.00% | 75 / 75 | 8 / 8 |
| `tag_files` | `████████████████████` | 100.00% | 72 / 72 | 7 / 7 |
| `test` | `████████████████████` | 100.00% | 11 / 11 | 3 / 3 |
| `text` | `████████████████████` | 100.00% | 123 / 123 | 6 / 6 |
| `toolbox` | `████████████████████` | 100.00% | 6 / 6 | 4 / 4 |
| `units` | `████████████████████` | 100.00% | 644 / 644 | 12 / 12 |
| `visibility` | `████████████████████` | 100.00% | 93 / 93 | 7 / 7 |
| `zlib` | `████████████████████` | 100.00% | 66 / 66 | 15 / 15 |

</details>

### 02.09.27.09809, Sep 27 2004, "profile" configuration (optimized)

**100.000%** of the code matches: 19,368 of 19,368 functions, 788 of 788 files complete.

`████████████████████`

<details>
<summary>Progress by source folder</summary>

| Folder | Code matched | | Functions | Files complete |
|---|---|--:|--:|--:|
| `ai` | `████████████████████` | 100.00% | 1,849 / 1,849 | 58 / 58 |
| `animations` | `████████████████████` | 100.00% | 348 / 348 | 9 / 9 |
| `bink` | `████████████████████` | 100.00% | 25 / 25 | 1 / 1 |
| `bitmaps` | `████████████████████` | 100.00% | 40 / 40 | 7 / 7 |
| `cache` | `████████████████████` | 100.00% | 271 / 271 | 10 / 10 |
| `camera` | `████████████████████` | 100.00% | 134 / 134 | 9 / 9 |
| `creatures` | `████████████████████` | 100.00% | 23 / 23 | 2 / 2 |
| `cseries` | `████████████████████` | 100.00% | 334 / 334 | 20 / 20 |
| `cutscene` | `████████████████████` | 100.00% | 74 / 74 | 6 / 6 |
| `data_mining` | `████████████████████` | 100.00% | 82 / 82 | 1 / 1 |
| `debug` | `████████████████████` | 100.00% | 132 / 132 | 8 / 8 |
| `decorators` | `████████████████████` | 100.00% | 25 / 25 | 4 / 4 |
| `devices` | `████████████████████` | 100.00% | 58 / 58 | 4 / 4 |
| `dialogs` | `████████████████████` | 100.00% | 5 / 5 | 1 / 1 |
| `editor` | `████████████████████` | 100.00% | 39 / 39 | 3 / 3 |
| `effects` | `████████████████████` | 100.00% | 371 / 371 | 21 / 21 |
| `errors` | `████████████████████` | 100.00% | 7 / 7 | 1 / 1 |
| `game` | `████████████████████` | 100.00% | 1,155 / 1,155 | 32 / 32 |
| `geometry` | `████████████████████` | 100.00% | 16 / 16 | 2 / 2 |
| `hs` | `████████████████████` | 100.00% | 1,155 / 1,155 | 9 / 9 |
| `input` | `████████████████████` | 100.00% | 35 / 35 | 3 / 3 |
| `interface` | `████████████████████` | 100.00% | 3,485 / 3,485 | 125 / 125 |
| `items` | `████████████████████` | 100.00% | 184 / 184 | 6 / 6 |
| `libtiff` | `████████████████████` | 100.00% | 105 / 105 | 19 / 19 |
| `main` | `████████████████████` | 100.00% | 257 / 257 | 11 / 11 |
| `math` | `████████████████████` | 100.00% | 184 / 184 | 12 / 12 |
| `memory` | `████████████████████` | 100.00% | 234 / 234 | 16 / 16 |
| `models` | `████████████████████` | 100.00% | 29 / 29 | 5 / 5 |
| `networking` | `████████████████████` | 100.00% | 2,658 / 2,658 | 99 / 99 |
| `objects` | `████████████████████` | 100.00% | 607 / 607 | 18 / 18 |
| `physics` | `████████████████████` | 100.00% | 997 / 997 | 44 / 44 |
| `rasterizer` | `████████████████████` | 100.00% | 630 / 630 | 52 / 52 |
| `render` | `████████████████████` | 100.00% | 385 / 385 | 25 / 25 |
| `saved_games` | `████████████████████` | 100.00% | 189 / 189 | 8 / 8 |
| `scenario` | `████████████████████` | 100.00% | 135 / 135 | 5 / 5 |
| `shaders` | `████████████████████` | 100.00% | 5 / 5 | 2 / 2 |
| `shell` | `████████████████████` | 100.00% | 19 / 19 | 3 / 3 |
| `simulation` | `████████████████████` | 100.00% | 1,436 / 1,436 | 37 / 37 |
| `sound` | `████████████████████` | 100.00% | 558 / 558 | 28 / 28 |
| `structures` | `████████████████████` | 100.00% | 75 / 75 | 8 / 8 |
| `tag_files` | `████████████████████` | 100.00% | 72 / 72 | 7 / 7 |
| `test` | `████████████████████` | 100.00% | 11 / 11 | 3 / 3 |
| `text` | `████████████████████` | 100.00% | 124 / 124 | 6 / 6 |
| `toolbox` | `████████████████████` | 100.00% | 6 / 6 | 4 / 4 |
| `units` | `████████████████████` | 100.00% | 646 / 646 | 12 / 12 |
| `visibility` | `████████████████████` | 100.00% | 93 / 93 | 7 / 7 |
| `zlib` | `████████████████████` | 100.00% | 66 / 66 | 15 / 15 |

</details>
</details>

## Credits

- The [Halo 2 decompilation team](https://github.com/OpenCommunityEdition/halo2),
  including @killzone64, [@cybersecurity](https://github.com/cybersecurity),
  [@bnunu](https://github.com/bnunu), [@Zekken01](https://github.com/Zekken01)
  and [@camden-smallwood](https://github.com/camden-smallwood), for the matching Xbox source.
- GuvenHuso for the [Step 8 prototype](docs/m0-step8.md) that informed the native desktop host.
- Kirklandsig for the [Halo 2 port](https://github.com/kirklandsig/halo2-decompiled)
  and [Havok reconstruction](docs/m0-havok.md).

## License

[GNU Affero General Public License v3.0](LICENSE), for the code in this repository only. zlib and libtiff keep their own
licenses, which are at the top of their files.

This is an unofficial fan project, not made or endorsed by Microsoft, Bungie or Halo Studios. Halo is a trademark of Microsoft.
