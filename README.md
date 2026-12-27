<h1 align="center">Halo 2 Decompilation</h1>

<p align="center">
  <a href="#progress"><img src="https://img.shields.io/badge/Matched-100.00%25-brightgreen?style=for-the-badge" alt="Code matched"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=for-the-badge" alt="License: AGPL-3.0"></a>
</p>

<p align="center">
  <a href="https://discord.gg/opence"><img src="docs/discord.svg" alt="Join our Discord" width="470"></a>
</p>

<p align="center">
  A matching decompilation of Halo 2 for the original Xbox: source that compiles to the same code.
  <br>
  <br>
  <strong>No game files, SDKs or compilers are included. You need your own copy of the build below.</strong>
</p>

<p align="center">
  <strong>Credits:</strong> @killzone64, <a href="https://github.com/cybersecurity">@cybersecurity</a> and <a href="https://github.com/bnunu">@bnunu</a>
</p>
<hr>

## OpenH2 native port

**The standalone host runs on Windows and Linux x86.** We're integrating the September 27
engine, with Android ARM64 planned later. The 100% figure measures Xbox function matching.
The full game doesn't link yet.

| What runs today | What we've tested |
| --- | --- |
| [Standalone desktop host](docs/m1-desktop-host.md#build-and-run) | SDL3 input and audio devices, Vulkan presentation and offline startup |
| [File access](docs/m2-file-reads.md) | Read-only Xbox disc access, threaded map copies, cancellation and cache recovery |
| [Engine startup](docs/m2-integration.md#startup-and-shutdown) | The original shell starts, shuts down and restarts in an isolated test |
| [Player profiles](docs/m2-integration.md#player-storage-and-built-in-profiles) | Built-in profiles and remembered controller selections |

Follow the [Phase 1 roadmap](docs/phase-1.md) or see [what still prevents the game from linking](docs/m2-integration.md#reading-the-native-report).

## Xbox builds

Two builds of the game, `02.09.15.09656` from Sep 15 2004 and `02.09.27.09809` from Sep 27 2004, each with its own folder in `versions/`:

| Version | Source | Executable | Main flags | |
|---|---|---|---|---|
| **symbols** | [`02.09.15.09656`](versions/02.09.15.09656/source) | `halo2symbols.xbe` | `/Od /GS /Gs100` | unoptimized and with asserts: the closest to the original source |
| **profile** | [`02.09.15.09656`](versions/02.09.15.09656/source) | `halo2profile.xbe` | `/O2 /Gz /Gs100` | optimized, without asserts and debug checks, from the same source |
| **sep27** | [`02.09.27.09809`](versions/02.09.27.09809/source) | `halo2profile.xbe` of Sep 27 | `/O2 /Gz`, no stack probes | twelve days later |

The compiler is `cl` 13.10.3077 (Visual C++ 7.1) from the December 2003 Xbox SDK (5849). Functions are compared one by one: the
project does not link a playable game yet.

## Progress

<!-- progress: written by `ninja readme`, do not edit -->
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
<!-- /progress -->

## Getting started

You need Python 3.12+, [ninja](https://ninja-build.org/), and `halo2symbols.xbe` and `halo2symbols.map` from the build above.
For the profile version, also `halo2profile.xbe` and `halo2profile.map`. It runs on Linux (x86-64) and Windows.

```shell
python -m pip install -r requirements.txt
python bootstrap.py --orig "path/to/Halo 2 02.09.15.09656 - Sep 15 2004"
ninja symbols    # or profile, sep27, or just ninja for all
```

`bootstrap.py` checks the game files, downloads the tools and compiler, and splits the game into 800 objects to compare with.
A complete build also needs the Havok, Xbox and Rockall SDKs: see [docs/setup.md](docs/setup.md).

## Contributing

1. Find the file you want to work on in `versions/<build>/source`. `config/<build>/objects.json` lists which original object it belongs to.
2. Open this folder as a project in [objdiff](https://github.com/encounter/objdiff) 3.x, which rebuilds on save, or run
   `python tools/match.py <file>` (with `-v profile` for the profile version).
3. Run `ninja progress` to make sure everything still matches, and `ninja readme` to update the numbers above.

Questions are welcome on [Discord](https://discord.gg/opence).

| Guide | |
|---|---|
| [Matching guide](docs/matching.md) | the tools, and how this compiler behaves |
| [Setup](docs/setup.md) | the SDKs, and naming an IDA database |
| [About the project](docs/project.md) | folder layout, third-party code and known limits |
| [OpenH2 Phase 1](docs/phase-1.md) | Native port roadmap for Windows, Linux and Android |

## License

[GNU Affero General Public License v3.0](LICENSE), for the code in this repository only. zlib and libtiff keep their own
licenses, which are at the top of their files.

This is an unofficial fan project, not made or endorsed by Microsoft, Bungie or Halo Studios. Halo is a trademark of Microsoft.
