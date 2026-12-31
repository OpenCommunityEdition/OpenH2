# OpenH2 Phase 1 — Public release on Windows, Linux and Android

**[W0–W5 workflow results](workflow.md#w5-results)**

[R3](#tu-15-migration) continues through M2.8 storage and tag integration.
The [variant checks](m2-integration.md#tu-variant-reads) cover discovery and queued reads.

[TU 1.5 Debug](#establish-the-reference) supplies all game code and defines
behaviour. The Xbox retail ISO supplies the data. Both desktop
[game builds](m2-integration.md#native-game-target) measure all 810 TU units.
The original entry reaches the linker. Missing definitions still block the game.

The [local TU replay](m0-retail.md#r3--tu-behaviour-with-retail-data)
checked startup through tag file opening, 30 retail headers and 28 scenario
tag loads and unloads, including a [native worker run](m2-file-reads.md#tu-tag-reads-through-the-worker).
The [simulation clock](m0-comparisons.md#tu-clock-and-campaign-seed),
[checkpoint fallback](m0-comparisons.md#tu-checkpoint-fallback),
[client ranking](m0-network-services.md#tu-debug-ranking-and-playlists) and
[playlist variants](m0-network-services.md#tu-built-in-variants) run in isolation.
[Native queued reads](m2-file-reads.md#tu-queued-map-reads) now cover
all four map routes and [persistent slot discovery](m2-file-reads.md#tu-persistent-slots).
The [TU replay](m0-retail.md#tu-structure-bsp-switches) switches through all 78 BSPs.
The [remaining R3 checks](m0-retail.md#remaining-r3-checks) need live services.
Use one [linked-game test](m2-physical-memory.md#fatal-startup) in M2.14 for
the remaining R3 fatal startup evidence and the combined M2 review.

The [standalone host](m1-review.md) runs separately. Earlier [memory](m2-physical-memory.md),
[file](m2-file-reads.md), [shell](m2-integration.md#m27-combined-review) and
[profile](m2-integration.md#creating-and-saving-profiles) checks preserve
September code verification. Repeat the profile and fault cases through
TU callers before counting them towards parity. [Profile removal](m2-integration.md#deleting-a-saved-profile)
and [renaming](m2-integration.md#tu-profile-renames) have isolated TU tests.
Live menu selection and campaign resume after renaming remain open.
The DirectSound and MCPX implementation remains in M2.10.
NV2A draws and render targets remain in M2.9.

| Target | Evidence |
| --- | --- |
| Day 25 · stretch | Interactive menu with sound and independent controls |
| Day 30 · stretch | First player control in a campaign mission |
| Day 60 · engineering target | [M6 stock Xbox parity sign-off](#m6-release-rehearsal) on Windows and Linux x86 |
| After M6 | [M7](#m7-essential-desktop-enhancements) completes MCC, Vista, simultaneous installations and desktop enhancements in order |
| After M7 | [M8](#m8-android-arm64) completes Android ARM64 and verifies all 21 [platform and installation combinations](#installation-matrix) before [publication](#publication) |

Day 1 is the start of M0. The targets assume continuous work. Reforecast after M2 and at each
review using measured progress on the game link, rendering, audio, physics and live services.
Record the first remaining blocker and next test for each. A missed date changes the
forecast. Apply the [security checks](#security-throughout-phase-1) throughout.
All builds stay internal until the [release gates](#public-release-decision) pass.

## Day-one player experience

**Bring your own game.** Support the original Xbox retail ISO, local Halo 2 data from
The Master Chief Collection (MCC) and Halo 2 for Windows Vista individually and together.
Explain this before download. Follow OpenCE's first-run flow in the executable.
Reuse verified local data or a remembered source. If neither is usable, prompt for the
Xbox ISO through M6. Extend the picker to all supported sources in M7. Validate selections
read-only and remember successful choices. Let players retry a bad
selection or cancel cleanly. Keep any extracted files in private local storage. Isolate [map
copies](m2-file-reads.md#threaded-map-copies) from the installation. Never bundle or download
the game files.

**Require 1:1 TU 1.5 Debug behaviour across the whole game.** Keep original gameplay, limits, menus
and confirmed gameplay bugs for valid inputs. Apply the [security requirements](#security-throughout-phase-1)
in every native build. Support native mouse and keyboard and controllers independently from
startup through exit. Use [Blam-Network](#multiplayer-and-blam-network) for every online
service. Offline and System Link play require no account, internet or API.

| Players can… | Required on day one |
| --- | --- |
| Play the whole campaign | Finish solo and [two-player split-screen co-op on one machine](../versions/02.09.27.09809_TU1.5/source/networking/logic/life_cycle/life_cycle_handler_in_game.cpp). Check every mission and difficulty, cinematics, progress, death, restart and the original save rules for each mode. |
| Play together on one device | Support two to [four local players](../versions/02.09.27.09809_TU1.5/source/game/players.h), independent profiles, controls, HUDs, views, audio and scoring. Exercise supported split-screen combinations on LAN and online too. |
| Run custom games | Play every stock map, preset and [game type](../versions/02.09.27.09809_TU1.5/source/game/game_engine_list.cpp) including Slayer, Capture the Flag, Assault, Oddball, King of the Hill, Juggernaut and Territories. Edit, save, reload and replay variants. |
| Play across machines | Play over System Link without internet access. Play online through Blam-Network, including mixed-platform groups and [16-player sessions](../versions/02.09.27.09809_TU1.5/source/game/game.h) where allowed. |
| Find friends and stay together | Use the original menus for sign-in, guests, friends, recent players, presence, invitations, parties, clans, messages, voice, privacy and feedback. Keep the party together between games where Xbox does. |
| Compete and track results | Use Quickmatch, Optimatch, custom lobbies, ranked, unranked and clan playlists. See correct results, ranks, leaderboards and service notices after restarting. |
| Choose content | Browse one [map catalogue](#m73-simultaneous-installations-and-custom-maps) across enabled installations, including compatible custom maps. Keep the same profiles, settings and Blam-Network identity. |
| Configure desktop play | Use [in-game settings](#m74-ui-extensions-and-desktop-options) or `config.toml`, or retain the verified Xbox presentation and default controls. |

Track later title updates and map packs separately from launch content. Verify the original
content and update flows without redistributing assets.

## Development workflow optimisation

The [W5 comparison](workflow.md#w5-results) covers faster feedback and its cost.
The workflow preserves M0–M8, the TU authority, [S0–S5](#security-throughout-phase-1)
and all release criteria. Use the [baseline and acceptance measurements](workflow.md)
and [team rules](../CODINGSTANDARDS.md#parallel-work-and-review).

| Stage | Deliverable | Required evidence |
| --- | --- | --- |
| W0 · Baseline | Measure the existing build and review cycle. | Link six final PR runs, record a local control and define coverage, elapsed time, runner use and storage checks before optimisation. |
| W1 · Hosted CI | Run independent workloads concurrently. Reuse verified pinned dependencies where useful. | Preserve both event triggers and required x86 gate names. Each platform must reject any missing or unsuccessful workload. Compare clean results, elapsed time and runner use. |
| W2 · Local builds | Add bounded, opt-in incremental native compilation. | Compare clean, cold, warm and changed inputs. Verify invalidation and full tests after reuse. Keep Xbox matching independent. |
| W3 · PR verification | Automate evidence collection, status reporting and guarded cleanup. | Tie results to the reviewed revision. Exercise stale, incomplete and failed evidence. Verify the merge and exact branch tips before cleanup. |
| W4 · Team workflow | Pilot a cohesive package with explicitly assigned implementation, testing and independent review. | Record ownership, work done during CI, combined review, cases covered, handoffs and rework. |
| W5 · Sign-off | Compare the full workflow with W0 and review the combined diff. | Require all coverage, at least 20% lower median hosted elapsed time and a faster median local warm run. Record costs, limitations and any outstanding checks. |

Apply the [review rules](#code-review-at-every-milestone) to each W stage.
The lead reviews every outgoing change and the final diff. Require a separate
independent review for every workflow PR, complete local Xbox matching and
both hosted x86 gates on the final revision. Retain all [CI rules](#branches-and-continuous-integration),
including post-merge checks. Only merge with permission.

## Implementation order

Each row requires the [review](#code-review-at-every-milestone), corresponding [network
checks](#networking-by-milestone) and [parity evidence](#parity-review). Run on Windows and
Linux x86 throughout and add Android ARM64 in M8. Continue independent work during a block.
Keep the affected gate open. The original planning windows were Days 1–2 for M0,
3–5 for M1, 6–20 for M2, 21–25 for M3, 26–32 for M4, 33–48 for M5 and 49–60 for M6.
Budget M7 and M8 separately after stock sign-off.

| Milestone | Required result | Review focus |
| --- | --- | --- |
| [M0 · References](m0-review.md) · reviewed | Both CI jobs, disc inventory, Profile/Shipping audit, five comparisons, Step 8 and MCPX review, Havok and heap assessments and local network cases. | Carry unresolved adoption and runtime decisions forward. |
| [M1 · Desktop host](m1-review.md) · reviewed | Standalone SDL3 host, Vulkan presentation and resize, PCM capture, input events, offline identity, read-only DVD access and restart. | Keep [physical device checks](m1-desktop-host.md#evidence-and-open-checks) open. |
| [M2 · Engine integration](#m2-work-packages) · in progress | Account for boot dependencies and prove each required service through real TU 1.5 callers. | Shared ownership, ABI, order and work per draw, voice and tick. |
| M3 · Integrated boot | Link and run the actual game with the [M2.12 Havok adapter](#native-havok-adapter) and the MCPX mixer. Play startup media, capture the visible and audible menu, create and reload a profile, change settings and exit. Repeat with each input method alone. | Remove obsolete workarounds and temporary tracing. Verify a visible response to input. |
| M4 · First playable mission | Compare one complete mission on both desktops and emulated TU Debug where supported. Include combat, driving, scripts, a BSP transition, death, checkpoint restore and return to menu. | Record repeatable inputs, timing and captures. Verify tick order after optimisation. |
| M5 · Full coverage | Complete the campaign and all multiplayer cases in the [matrix](#parity-review). Run solo and co-op, local multiplayer, System Link and online coverage concurrently where independent. | Resource lifetime, shared paths and distinct regression cases. |
| [M6 · Stock parity](#m6-release-rehearsal) | Close every M0–M6 case on clean desktop packages and rehearse release. Freeze the verified stock baseline. | Combined diff, fixes, distribution and service recovery. |
| [M7 · Desktop completion](#m7-essential-desktop-enhancements) | Pass all seven installation combinations on both desktops, then verify stock and enhanced modes. | Conversion boundaries and unchanged simulation. |
| [M8 · Android and final verification](#m8-android-arm64) | Complete the physical device checks and repeat release verification on all three platforms. | Guest layout, lifecycle, mixed peers and exact packages. |

### M2 work packages

Only TU Debug results count towards game parity. The isolated September
checks remain available for [code verification](m2-integration.md#september-code-verification-only).

Use [the integration guide](m2-integration.md) for the build, original startup sequence and
acceptance tests. These are work packages within M2. Group related changes for review when
they can be tested together. Follow the engine's call order at runtime. Start independent
work on Havok, audio, graphics, input and networking now, even while the game link is
blocked.

| Package | State | Evidence or next result |
| --- | --- | --- |
| M2.1 · [Boot inventory](m2-integration.md#reading-the-native-report) | TU link measured | Trace unresolved names to their callers. Keep the [September survey](m2-boot-symbols.md) separate. |
| M2.2 · [Physical memory](m2-physical-memory.md) | TU allocator isolated | Check the read-only reservation, Debug fill and stage rollback through TU shell startup. |
| M2.3 · [DVD reads](m2-file-reads.md#reading-order) | Isolated | Reproduce the TU header and short-read results through native file services. |
| M2.4 · [Threaded copies](m2-file-reads.md#tu-map-copies-on-one-worker) | TU worker isolated | [Priority, retry and shutdown](m2-file-reads.md#tu-worker-order-and-shutdown), cancellation and pending precache checked. Shell faults checked with a queued callback. Repeat under game load. |
| M2.5 · [Utility drives](m2-file-reads.md#utility-drives-and-persistent-recovery) | Isolated | Six slots and restart recovery. Repeat with persistent preferences, real storage and renderer pressure. |
| M2.6 · [Native game target](m2-integration.md#native-game-target) | TU link attempted | Resolve missing definitions and recheck the entry after each change. |
| M2.7 · [Entry and shell](m2-integration.md#tu-entry-and-shell) | TU shell isolated | Replace test observers with native services and verify restart. Repeat with the actual loop, halt and exit in M2.14. |
| **M2.8 · [Storage and tags](m2-integration.md#tu-profile-records-and-completion)** | **In progress** | Connect player storage, preferences, profiles, fonts, caches and tag loading. Account for resources in the executable. |
| M2.9 · [NV2A](#nv2a-graphics-through-vulkan) | Planned | Compare the same textured quad through indexed and push-buffer submissions. |
| M2.10 · [MCPX](#mcpx-audio-through-sdl3) | Reference gaps | Verify spatial PCM from DirectSound through the mixer and SDL3. |
| M2.11 · [Input](#native-input-from-startup-to-gameplay) | First sample isolated | Exercise independent controllers and native mouse and keyboard through the original UI and gameplay callers. |
| M2.12 · [Havok](#native-havok-adapter) | Selected — integration pending | Connect [Kirklandsig's reconstruction](m0-havok.md) to TU 1.5. Verify world creation, a real simulation step, callbacks and teardown on both desktops. |
| M2.13 · [Networking](#networking-by-milestone) | Partial | Decide the heap from real allocations. Exercise transport, separate-machine LAN and local online tasks. Evaluate [safe Rust](#incremental-use-of-safe-rust) for new message parsers. |
| M2.14 · [Media and timing](m2-integration.md#time-and-media) | Planned | Verify [Xbox timing](#m2-xbox-timing) across M2.9–M2.13 and exercise video and audio together. Repeat [fatal startup](m2-physical-memory.md#fatal-startup) with real services on both desktops. Trace startup as far as it runs. Identify the first unresolved operation and verify its caller. |
| M2.15 · Combined review | Pending | Verify [Debug and Release failure handling](#native-debug-and-release-builds). Review the full M2 diff, matching evidence, native link results, five comparisons and parity gaps. |

**M2 exit.** Demonstrate the required caller tests on both desktops and account for every
dependency needed at boot, including indirect calls and runtime data. Record the actual link
result and any remaining integration work for M3. A blocked subsystem proof keeps M2 open. M3
must deliver the complete running executable and interactive menu.

### M2 Xbox timing

**Run native gameplay at 30 simulation ticks per second.** Supply TU with a
60 Hz Xbox video clock on every host, including a desktop set to 50 Hz. Use
the same base rate in campaign and multiplayer, with every data source and
with interpolation on or off. Keep TU pause, speed, catch-up and network
rules intact. The number of ticks completed in a given frame can still vary.

Keep three counts separate on Windows and Linux x86. An **Xbox frame** is one
iteration of the [main loop](../versions/02.09.27.09809_TU1.5/source/main/main.cpp#L259-L317).
It can complete zero, one or several **simulation ticks**. A **desktop present**
delivers a picture to the host. Changing monitors or missing a present must never
select a new game tick rate.

The [Xbox video mode](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_main.cpp#L278-L293)
sets the vertical blank rate. [New game options](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L665-L674)
use [half that rate](../versions/02.09.27.09809_TU1.5/source/main/main_time.cpp#L327-L342).
This gives the original NTSC and PAL60 rate of 30 ticks/s. TU also falls back
to 60 Hz when the video rate is unavailable. Keep the original PAL50 result
of 25 ticks/s for Xbox reference tests only. A 50 Hz desktop must never
select PAL50.

1. **M2.9 graphics.** Schedule 60 Xbox vertical blanks per second from monotonic elapsed time.
   Preserve the vertical blank callback and its swap count. Check the normal
   two-blank minimum during throttled play, late frames, temporary throttle
   overrides and clock resets. Keep the guest
   clock running when the host cannot present, subject to TU pause rules.
2. **M2.10–M2.13 audio, input, Havok and networking.** Preserve each caller's
   place in the Xbox frame. Keep shell, world and game elapsed time distinct.
   Let TU choose the available ticks and handle discarded work. Step physics
   with `game_tick_length()`. Keep both network milliseconds and absolute Xbox
   time, including its rate.
3. **M2.14 integration.** Run the [timing and media checks](m2-integration.md#time-and-media)
   at 30 ticks/s. Vary desktop delivery while replaying identical Xbox inputs.
   Compare each frame and each completed tick. Carry isolated results into
   linked menu, mission and multiplayer checks in M3–M5. Freeze the stock traces
   in M6 before adding [interpolated frames](#m7-frame-presentation).

### Stock menu and loading screen

Keep the TU 1.5 Debug menu and its semantics as the 1:1 reference for every installation.
Use the retail ISO alone through M6. Keep captures and game resources local.

| Stage | Required evidence |
| --- | --- |
| M2 | Trace [menu actions](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_main_menu.cpp#L107) and [widget setup](../versions/02.09.27.09809_TU1.5/source/interface/user_interface_widget_window.cpp#L227). Preserve screen definitions, resource ownership, input dispatch and teardown. |
| M3 | Compare startup media, the interactive menu and animated loading screen. Check layout, fonts, colours, localisation, prompts, highlights, backgrounds, transitions, sounds, music and timing. Replay navigation, focus, back, selection memory, dialogs and attract mode with each input method. |
| M4 | Follow campaign selection through loading, failure, retry, checkpoint restore and return to menu. Check progress and audio on short and long loads without artificial delays. |
| M5 | Repeat through split-screen sign-in, guests, System Link, Xbox Live flows via Blam-Network, matchmaking, lobbies, map changes, disconnect and return. Verify player ownership, errors and recovery. |
| M6 onward | Freeze the stock inputs, state transitions, frame and audio comparisons. Keep a permanent automated run with all OpenH2 UI changes disabled and stock content selected. Repeat on every supported installation combination and after UI changes. Keep security checks and required services active. |

Preserve [loading progress](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_loading_progress.cpp#L60),
the [animated draw](../versions/02.09.27.09809_TU1.5/source/rasterizer/xbox/rasterizer_xbox_fog.cpp#L1194)
and [music transitions](../versions/02.09.27.09809_TU1.5/source/interface/user_interface_main_menu_music.cpp#L156).
Compare the background, sweep, spinners, logos, ticker and fades at equivalent progress
and elapsed time. Verify actual rendering and playback alongside automated comparisons.

## Security throughout Phase 1

Keep the TU 1.5 Debug engine in C++. Preserve its 32-bit guest ABI and all four Xbox
matching builds. Native code must reject unsafe operations even when TU accepts them.
Keep gameplay, simulation, Havok integration, the Vulkan renderer and MCPX audio in C++.
Preserve valid inputs, timing and network behaviour. Apply fixes in the current language
without waiting for a [safe Rust pilot](#incremental-use-of-safe-rust).

Start these checks during R3 and apply them to earlier work as well as new code.
They run alongside the existing milestones. A schedule target cannot waive a check.

| Stage | Required evidence |
| --- | --- |
| S0 · Assess | Track each reported issue locally. Record the revision, affected builds and callers, severity, owner, decision and next check. Distinguish source review from observed behaviour. Check shared code before ruling out a report from another revision. |
| S1 · Protect | Address Critical issues first. Keep remote developer commands disabled in both native builds. Verify that invalid input fails safely before enabling the affected path. |
| S2 · Harden | Resolve applicable High issues in the owning modules. Review dependencies, supported versions and compatibility before replacing a library. |
| S3 · Verify | Exercise valid and rejected cases in Debug and Release. Apply the [native safety checks](../CODINGSTANDARDS.md#native-input-safety) and record platform coverage. |
| S4 · Review | Require independent review of security fixes on the final revision. Check the failure path and TU parity for supported inputs. Record the reviewer and outcome. |
| S5 · Sign off | Account for every reported issue. Require a verified correction or evidence of inapplicability for each High or Critical issue. Reopen affected checks when code, dependencies or coverage change. |

| Milestone | What to verify before sign-off |
| --- | --- |
| R3 and M2 | Revisit M0 and M1 assumptions. Check startup, storage, data loading and failure recovery through TU callers. Repeat isolated checks in the linked game as it becomes available. |
| M3 and M4 | Verify resource loading, audio, rendering, scripts, animation and physics through the menu and mission. Confirm normal play after a rejected load. |
| M5 | Verify [multiplayer safety](#live-multiplayer-safety) with modified clients and hosts in System Link and online play. Check peer and service authority, session changes and recovery. |
| M6 | Complete S5 for both stock desktop packages in the release rehearsal. |
| M7 | Repeat for each data reader, conversion, source transition, custom map path, UI change and desktop option. |
| M8 | Verify guest address translation, permissions and lifecycle on ARM64 hardware. Repeat S5 on the final packages for all 21 [platform and installation combinations](#installation-matrix). |

### Incremental use of safe Rust

Evaluate one new component at a time under `port/`. Start with a new network message
parser if the work calls for one. Keep Rust optional until a pilot demonstrates a
safety benefit that justifies the build, dependency and maintenance costs. Keep all
four Xbox builds independent of the Rust toolchain.

| Candidate | Scope and acceptance check |
| --- | --- |
| M2.13–M5 · Network messages | Decode one bounded message into validated fields without changing game state. Compare valid fields, bytes consumed and writer output against TU where defined. Exercise both host roles. C++ retains session rules, sender authority, rate limits and simulation decisions. |
| New external data readers and standalone validators | Check file structure and referenced ranges before handing data to the engine. Compare accepted results to the owning format and TU behaviour. Keep runtime checks even when a separate tool has checked the file. |
| M7 · MCC and Vista conversion | Evaluate each converter only after M6, MCC first. Verify equivalent game data, failed conversion cleanup and source switching. Leave the retail reader independent. |

Before adopting a pilot, review the [language boundary](../CODINGSTANDARDS.md#safe-rust-components)
independently. Compare valid results, safe rejection, memory use and latency with the
C++ path or a documented budget for new work. Test Debug and Release on Windows and
Linux x86 and repeat on Android ARM64 in M8. Record the decision and evidence.
Keep one production implementation. Never retry rejected input through a second parser.

## Branches and continuous integration

Branch from the latest `main` in `OpenCommunityEdition/OpenH2` and open pull requests
against `main`. Follow the [PR and cleanup rules](../AGENTS.md#contributions-and-review).
Before merging, require review, [complete Xbox matching](#matching-dependencies-and-native-builds)
and passing desktop jobs on the latest revision. Require Android CI from M8.

The [workflow](../.github/workflows/port.yml) runs on pull requests to `main` and pushes
to `main`. Keep clean, SDK-free builds and asset-free tests on both hosts, including
deliberate comparison failures, ABI checks, allocator correctness and the boot survey. Retain
the [TU game report](m2-integration.md#reading-the-native-report) separately from the
September diagnostics. Add Havok tests as each group of functions is integrated. Keep all private inputs
out of CI. Follow the [publication rules](../AGENTS.md#contributions-and-review) for
security changes. Publish only diagnostics cleared for public use. Arrange real Linux
GPU, audio, controller, retail data and mixed-machine tests alongside hosted Linux checks.

### Native Debug and Release builds

Build both configurations from the same TU 1.5 Debug game code. These are native
build options. Keep the four Xbox matching configurations, TU fixes, data layouts,
timing and [network admission rules](m0-network-services.md#tu-debug-join-checks)
unchanged. Switching to Release must not advertise an Xbox Shipping build.

| Native build | On the first failed assertion | On a fatal error |
| --- | --- | --- |
| Debug | Stop at the failing site. Capture the expression, file, line and call stack. Break into an attached debugger or terminate with a diagnostic. | Stop immediately and preserve the first failure. |
| Release | Log a recoverable failure once and keep playing when the game can continue safely. Reject a failed operation before it can publish invalid state or overwrite a good save. | Stop the game with a clear error if safe recovery is impossible. |

Keep validation and required work outside assertions. Both builds must enforce the
same safety checks and reject unauthorised operations even when assertions are disabled.
Stop if safe recovery is impossible. Remove diagnostic work from
Release only after checking its callers and comparing both builds on the same inputs.
For example, verify that omitting a read history leaves transferred bytes, completion
order and error handling unchanged. Retain memory protection and save integrity checks.

In M2, exercise each policy in an isolated process on both x86 targets. Trigger two
assertions and verify Debug stops at the first. Verify Release reaches the next valid
operation after a recoverable failure. Force a fatal error in both and check that no
further game work runs. Repeat on Android in M8.

### Run the x86 check locally

Run [the probe](../port/tools/check_x86.py) from the root with Python 3, LLVM Clang and LLD
on PATH. Require PE32 or ELF32 i386 and four-byte pointers. See the [host
guide](m1-desktop-host.md#build-and-run) for SDL3.

| Host | Prerequisites | Command |
| --- | --- | --- |
| Windows | Visual Studio C++ x86 build tools and Windows SDK | `python port/tools/check_x86.py` |
| Ubuntu 24.04 x86-64 | `clang`, `lld` and `g++-multilib` | `python3 port/tools/check_x86.py` |

## Code review at every milestone

Every change from M0 through M8 follows [AGENTS.md](../AGENTS.md) and
[CODINGSTANDARDS.md](../CODINGSTANDARDS.md). Review the design first, then each change and
the combined milestone diff. Preserve the original engine vocabulary, interfaces, layouts and units.
Trace callers before removing dead code. Condense redundant paths and measure optimisation
against the same workload. Preserve constructs needed for Xbox matching. Apply the [final
pass](../CODINGSTANDARDS.md#final-pass) and rerun affected checks after the last edit. Record
review scope, self-review or independent review, changes, measurements, remaining gaps and
owners. Required checks block closure.

Use the same three results in every PR and milestone review.

| Result | Record separately |
| --- | --- |
| Xbox matching | All four local reports, affected unit checks and data differences. Identify unchanged inputs when reusing objects. |
| Native build | Per target, revision, toolchain, compilation, link, executable format and CI result. |
| Runtime parity | Input, reference, observed behaviour, first difference and next test. Distinguish fixtures, isolated callers, full gameplay and deployed services. |

## Establish the reference

| Decision | Authority |
| --- | --- |
| Game source and behaviour | [March 20, 2007 TU 1.5 Debug](../versions/02.09.27.09809_TU1.5/source) (`tu15_debug`) on every platform. The pinned `halo2debug.xbe` settles behaviour when implementations disagree. |
| Code verification only | September 15 `symbols` and `profile` and September 27 `sep27`. Keep their objects, symbols and test results separate from TU builds and parity results. |
| Game data | Use the [unpatched Xbox retail ISO](m0-retail.md#disc-inventory) through M6. Validate it read-only. Verify MCC and Vista in M7 against the same TU behaviour. |
| Retail addresses | Use the [2004 Shipping map](m0-retail.md#september-build-identification) because all 33 Shipping XBE sections match the audited disc executable. Verify identity again before mapping another binary. |
| Other builds | Keep NearShip and the July 2005 rebuild as historical records. A common build string cannot establish parity. |

### TU 1.5 migration

| Step | Scope and evidence |
| --- | --- |
| R0 · Preserve the baseline | [OpenH2 after PR #37](https://github.com/OpenCommunityEdition/OpenH2/commit/6d441e32f18cdd477843a3d22edb99b33b5013ff) preserves the three 2004 comparisons, native services and M2.8 profile work. [Desktop checks](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52109212529) cover the reviewed PR. |
| R1 · Integrate upstream | Merge [upstream main](https://github.com/OpenCommunityEdition/halo2/commit/205484852cab12954805af9f66aa8576d8ad7ead) with both histories intact. Keep [September checks](m2-integration.md#september-code-verification-only) isolated. |
| R2 · Verify Xbox objects | Require the [four matching results](m0-retail.md#fresh-xbox-object-matching) and record data and standalone differences separately. Verify TU Debug against its own executable. Keep the existing sep27 desktop checks reproducible. |
| R3 · Verify TU behaviour with retail data | Sign-off blocked by the native game link. [Retail replay](m0-retail.md#r3--tu-behaviour-with-retail-data) and isolated desktop checks cover individual decisions. Repeat the [open cases](m0-retail.md#remaining-r3-checks) with real services. Record the first difference, owner and next test. |

Migrate native callers and tests using the [TU manifest](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json).
Verify guest layouts and repeat each check on both desktops. Keep the old
sep27 checks isolated for code verification. Never mix revisions or carry
over pass counts. When the TU executable cannot be exercised, record the
gap and the next test. Shipping cannot resolve it.

If TU expects a different data layout, handle the verified difference in
the reader that owns it. Preserve the player's files and TU semantics.
Record missing content explicitly. Keep all M0–M8 release gates in force.

### 2007 Debug reference

Use the March 20, 2007 Debug executable for TU object matching and callback traces.
Keep `halo2debug.xbe`, `halo2debug.map`, `build_info.txt` and `debug_menu_init.txt`
under ignored `orig/references/tu-1.5-debug/`. Its relationship to the public update remains
unverified. Reproduce the [observed page
protection](m2-physical-memory.md) natively and use the [TU skill thresholds](m0-network-services.md#tu-debug-ranking-and-playlists)
when comparing match results.

### M0 Profile vs Shipping parity audit

The [2004 audit](m0-retail.md) preserves the disc inventory, build identities
and historical comparison results. Recheck each earlier port decision against
the corresponding TU caller and executable. For example, the [TU squad status](m0-network-services.md#tu-debug-join-checks)
advertises protocol 2 and Debug type 2. Profile type 3 and Shipping type 4
fail the TU build check even at version 9809. Verify actual play separately and link results to the
[parity matrix](#parity-review).

### Matching dependencies and native builds

**Require complete local Xbox matching for all four configurations before merging
a Phase 1 PR or closing a milestone.** Run `ninja progress` and check each row
against the [verified baseline](m0-retail.md#fresh-xbox-object-matching).
Require 100% code, every expected function and every file complete in `symbols`,
`profile`, `sep27` and `tu15_debug`. A successful command alone does not establish coverage.

1. Identify the affected units and callers before changing matching sources, headers,
   port hooks, dependencies or build inputs. Record all four results before and after
   the change. Also run [the matching tool](matching.md) on each affected unit in its
   own configuration. Check shared September 15 code with `-v symbols` and `-v profile`.
   Check September 27 with `-v sep27` and March 2007 with `-v tu15_debug`.
   Use each 2004 executable with its original linker map. Use the March 2007
   executable with its [reconstructed map](setup.md#xbox-tu-15-debug).
   Never substitute another build or a level map for the matching inputs.
2. Recompile affected objects with the compiler cache disabled. Verify the source lists,
   dependency records and rebuilt objects. Use a clean four-configuration build at
   milestone sign-off and whenever input coverage is uncertain. For documentation
   or native-only changes, verify that Xbox inputs are unchanged before reusing
   built objects for the complete report.
3. Record the revision, toolchain, build scope, function and file counts, code percentage,
   data differences and standalone results. Investigate any change in coverage or
   disagreement between tools. Keep [known differences](m0-retail.md#standalone-checks)
   visible. Zero compared functions give no function coverage.
4. Missing inputs, skipped configurations or regressions block approval. Run all
   supported unit checks, record the blocker and reproduction steps in the PR, then
   repeat the complete check once resolved. Preserve compiler flags, object lists,
   symbol mappings and comparison rules.

Keep original inputs, [SDKs](setup.md), objects and private reports local. Share
summary counts in the PR. Keep hosted CI SDK-free. Implement native services
independently of proprietary SDK headers and derivatives. The matching results
do not establish [native Havok](#m0-havok-review) or allocator compatibility.

## Step 8 foundation

Build on GuvenHuso's Step 8 for OpenH2 `5064962`. Preserve authorship and dependency credits.
Adopt cleared components in coherent groups using the [pinned patch, 13 source decisions and
notices](m0-step8.md). Exclude Step 8's replacement physics and all its headers, tests and
build inputs. Reproduce the reported menu and Lockout runs on both desktops.

## Native port layout

Keep native code in [port/](../port). Reuse the [driver](../port/build.py),
[manifest](../port/port.json) and [M1 host](m1-desktop-host.md#implementation-and-ownership).
The [integration guide](m2-integration.md) identifies existing, proposed and reference-only files. Share
one implementation per service. Isolate OS calls, fixed-address assumptions and page sizes.
Preserve the 32-bit guest ABI now. Inventory each executable resource at its consumer without
starting alternate readers or Android work early.

### M0 automated comparison tools

Use the [existing runner](m0-comparisons.md) for rendering, audio, physics, matchmaking and
simulation. Keep repeated passes, deliberate failures, malformed inputs and blocked cases in
CI. Connect real producers in M1–M2, replay menu, mission and multiplayer inputs in M3–M5
and repeat on every required package and source in M6–M8. Collect [emulated TU Debug
captures](m0-comparisons.md#tu-debug-evidence-still-needed) as soon as possible. Record
emulator version, settings and gaps. A fixture verifies the comparator only.

### M0 Havok review

**OpenH2 selected [Kirklandsig's Havok reconstruction](m0-havok.md) for M2.12.**
Follow the [integration order](m0-havok.md#integration-order) from allocation
and startup data through world creation and the first simulation step. For each group,
verify the origin, licence and notices of the files and dependencies being imported.
Keep proprietary SDKs local to Xbox matching. Exclude custom and stub physics.

#### Native Havok adapter

Keep Bungie's TU 1.5 callers, names and signatures. Use one shared adapter under
`port/`. Forward verified compatible calls and translate incompatible layouts
explicitly. Keep one authoritative simulation state. Require a real world step, activation,
contacts, callbacks and cleanup on both desktops in M2. Verify determinism through checkpoint
restore.

### M0 network allocator comparison

The [benchmarks](m0-network-allocator.md) leave selection open. Kirk's page allocator leads
on the mixed 1 MiB case. Step 8 handles more small heap requests but lacks required
operations and has benchmark-only clearance. Replay actual TU 1.5 allocation lifetimes and the
first failure against TU Debug at 64 KiB and 1 MiB. Require the original heap interface,
limits, accounting, alignment, teardown, provenance and distribution clearance. Keep Kirk
preferred subject to those checks and measurements. Apply identical criteria to Step 8. Link
only a qualified selection, keep the decision blocked if neither qualifies and repeat under
M5 load.

## NV2A graphics through Vulkan

Keep [frame order and pass selection](m0-comparisons.md#tu-frame-and-layer-order) in the TU 1.5 engine. Both Direct3D draws and direct push-buffer writes feed one
ordered NV2A state, resource and Vulkan pipeline implementation. Pass the [two-path draw and
frame checks](m2-integration.md#nv2a-graphics-through-vulkan) before claiming rendering
parity. Never select fixes by asset identity.

## MCPX audio through SDL3

Keep the game sound manager and one shared MCPX mixer. SDL3 delivers PCM. Repeat the [device and pitch checks](m0-mcpx.md#tu-debug-audio-decisions). Verify [TU Debug DirectSound
call order](../versions/02.09.27.09809_TU1.5/source/sound/sound_dsound_xbox.cpp#L425-L494), retain the [2004 comparison](m0-retail.md#directsound-initialisation) and measure [spatial
routing, effects and packet behaviour](m0-mcpx.md). Require light four-channel HRTF, Doppler
once, speaker modes, mixbins, headroom, filters, crosstalk, chorus, reverb and multiple
listeners. By M2 establish the HRTF and DSP implementation and compare a moving source,
reversal and listener rotation with Doppler enabled and disabled. Capture PCM before
conversion and at playback. Stereo panning, silent effects and unmeasured coefficients cannot
satisfy these checks.

## Native input from startup to gameplay

Use one per-player ownership model. Keep original controller abstraction, independent mouse
displacement and keyboard actions. Prove [both
paths](m2-integration.md#native-input-from-startup-to-gameplay) in menus and gameplay,
including mixed split-screen. Preserve stock defaults through M6. User-facing rebinding and
desktop settings belong in M7.

## Multiplayer and Blam-Network

### Networking by milestone

Work alongside engine integration. Keep offline, System Link, simulated responses and live
results separate. M4 is the first live service gate. If access is late, continue independent
work and keep the live gate open.

| Milestone | Networking and social features | Ranking and matchmaking |
| --- | --- | --- |
| M0 | Mapped [features, owners and gaps](m0-network-services.md#feature-inventory-and-acceptance-tests). | Pinned sep27 defaults and compared selected decisions with Shipping. |
| M1 | Exercised offline identity, guest slots, sign-out and service loss. | Checked isolated scoring and separate playlist and clan records. |
| M2 | Exercise real game tasks against the local test service for sign-in, friends, presence, session creation, search and cleanup. Test LAN discovery on separate machines. | Replay the same candidate sessions on both desktops. Compare search bounds, eligibility, connection quality, team selection and game selection. |
| M3 | Add a friend, send and accept an invite, join a party and change leader from the original menus. Test private and full lobbies. | Verify Quickmatch, Optimatch, rank icons, ranked guest rejection, cancellation and failed joins. |
| M4 | Repeat M1–M3 online tests against the authorised service. Finish mixed Windows/Linux matches over LAN and the internet. Matchmake as a party and use voice. | Compare API scoring with verified TU Debug cases. Complete ranked head-to-head. Retry submission and sign back in. Verify one update per player and the correct rank. |
| M5 | Pass every service case, including split-screen guests, full 16-player games, host loss, reconnects and service outages. | Cover all playlists, clans, ties, quitters, conflicting reports and host migration. Confirm custom and unranked games leave ranked standings intact. |
| M6 | Rehearse the [public release](#public-release-decision) with both packaged clients and the release API. Repeat after rollback and recovery. | Repeat the reference cases and live matches. Verify persistent standings and close every discrepancy against the pinned rules. |
| M7 | Repeat mixed-platform play with different display, frame rate and input settings on each peer. | Confirm identical game inputs still produce the same simulation, match results and persistent standings as M6. |
| M8 | Test Android with both desktops as host and client, including device suspension and reconnection. | Compare ARM64 and x86 state, matchmaking decisions, voice and results across all three data sources. |

### M0 networking and social baseline

The [seven built-in hoppers](m0-network-services.md#rules-and-provenance)
document the 2004 checks. Derive the active defaults and playlist rules
from TU Debug. Track dated overrides separately. A local service fixture
cannot establish historical ordering, live arbitration or service parity.

### Ranking and matchmaking parity

Require 1:1 TU 1.5 Debug ranking and matchmaking. Compare the [built-in rules](m0-network-services.md#tu-debug-ranking-and-playlists)
and client decisions against the TU executable. Keep [2004 code checks](m0-retail.md#matchmaking-client-checks)
and unverified historical server decisions separate.
Replay identical rules, parties, candidates, network conditions, timing and random inputs
through client and service. Require independent server recalculation from validated standings
and pre-match records. Keep OpenH3 TrueSkill separate. Unverified required decisions block
release.

### Halo 2 services in Blam-Network

Use the [proposed Halo 2 contract and acceptance
cases](m0-network-services.md#halo-2-integration-requirements) for original online tasks,
identity, privacy, sessions, friends, parties, clans, invitations, messaging, moderation,
presence, voice, content and persistent results. Develop in the
[OpenCommunityEdition API fork](https://github.com/OpenCommunityEdition/BlamNetwork-api).
Confirm the deployed revision, service owner, staging endpoint and accounts
before live tests. Keep the original UI and completion order.
Verify every online case with real accounts on separate machines.

Keep System Link independent. Preserve the original simulation and host authority. Validate
both ends, bounds, membership and compatible versions. Step 8's private transport is
incompatible with Xbox peers. Never expose it to the internet. Require authenticated online
peers. Test discovery, admission, play, voice and completion separately on same-platform and
mixed peers in both host directions. Include emulated TU Debug where supported. Record
unverified interoperability and apply the [protocol rules](../AGENTS.md#networking).

### Live multiplayer safety

At the first native link, check official Debug and Release builds for developer
listeners. Repeat before M4 live play, at M5 and on each release candidate.
Observe the game process from startup through the menu, a session, disconnect,
restart and shutdown. Check loopback and external interfaces. Account for each
listening socket and bound datagram endpoint. Neither build may open a
developer listener or accept remote developer commands. Keep player networking,
voice and local diagnostics working.

At M5 use separate machines on an isolated System Link network and the authorised
Blam-Network staging service. Run a stock pair first. Repeat with a controlled test build
that reports the stock version. Test both host directions and use authenticated accounts
online. Matching version numbers do not prove that a peer runs official code.
Each receiver must validate its own input, including messages from the host.

| Test pair | Required result |
| --- | --- |
| Official host and modified client | The host rejects actions outside the client's authority. Online, the service independently checks membership, ownership and permissions before changing account or match records. |
| Modified host and official client | The client rejects invalid state and commands outside the host's authority. Online, the service checks results independently of the host's claims. |

Cover discovery, joining, play, voice, host migration, results and teardown.
Reject an invalid operation before applying it. Leave the session if safe recovery
is impossible. Verify that a subsequent valid session works and that rejected
operations leave saves, profiles and standings unchanged.

Record the builds, host roles and service revision. Keep host, client and
service evidence separate and private. Repeat during the M6 desktop rehearsal,
M7 source changes and M8 cross-platform checks. A missing or failed required
check blocks release.

## Parity review

Use TU Debug to check every required mode, map, setting and service. Link the audit,
test and results. Keep M0 and M1 reviews as historical records. For each case and platform
record source, owner, status, first difference and next test. Use **untested**, **blocked**,
**different** or **verified**. A single successful test cannot clear a whole combination.

### Installation matrix

Track each cell separately. Through M6 use only the Xbox row on both desktops.
Add the remaining desktop rows in M7 and the Android column in M8. The primary
column gives the default when the player has no saved preference. Test each
enabled source as primary as well.

| Enabled sources | Primary | Windows x86 | Linux x86 | Android ARM64 |
| --- | --- | --- | --- | --- |
| Xbox retail ISO | Xbox | Blocked · [game link](m2-integration.md#native-game-target) | Blocked · [game link](m2-integration.md#native-game-target) and retail testing | Untested · M8 |
| MCC | MCC | Untested · M7.1 | Untested · M7.1 | Untested · M8 |
| Vista | Vista | Untested · M7.2 | Untested · M7.2 | Untested · M8 |
| Xbox + MCC | Xbox | Untested · M7.3 | Untested · M7.3 | Untested · M8 |
| Xbox + Vista | Xbox | Untested · M7.3 | Untested · M7.3 | Untested · M8 |
| MCC + Vista | MCC | Untested · M7.3 | Untested · M7.3 | Untested · M8 |
| Xbox + MCC + Vista | Xbox | Untested · M7.3 | Untested · M7.3 | Untested · M8 |

### Evidence per combination

| Area | Evidence required |
| --- | --- |
| Startup, UI and storage | First run and restart, [stock UI and loading](#stock-menu-and-loading-screen), all front-end and pause flows, languages, fonts, subtitles, display modes, profile and variant persistence, storage selection, missing data, failed saves and recovery. |
| Campaign and simulation | Full solo and supported co-op runs. Exercise difficulties, AI, weapons, damage, animation, physics, scripts, cinematics, checkpoints, death, revert, mission transitions, credits and return to menu. Compare tick state and event order. |
| Local multiplayer | All maps, game types, options, player counts and team layouts. Verify joining, spawning, scoring, respawn, round transitions, results, rematches and profile ownership. |
| Graphics | Compare moving and still views of HUD, models, BSPs, lightmaps, dynamic lights, shadows, decals, particles, transparency, fog, water, camouflage, exposure and screen effects. Include each supported aspect and split-screen layout. |
| Sound and media | Compare stereo and supported surround modes, spatial cues, transitions, voice saturation, streamed playback, movies and lip sync. Test device loss, map reloads and long sessions. |
| Input | Complete menu and gameplay flows with each device alone and together. Verify bindings after restart, menu hit areas, timing, controller disconnect and reconnect, and independent split-screen input. |
| System Link | Verify host/client agreement through map changes, late joins where supported, departures, loss, reconnection and session teardown. Compare stock peer limits and outcomes. |
| Ranking and matchmaking | Verify the [audited client decisions](#ranking-and-matchmaking-parity) and repeat complete matches against Blam-Network. Record the first difference in search, team selection, placement, XP, rank or persistent state. |
| Online and voice | Pass every [Blam-Network service case](#halo-2-services-in-blam-network) with real accounts. Repeat with multiple local users, service interruption and recovery. |
| Reliability and timing | Repeat load, failure, unload, restart, focus and display changes. Track memory growth, stalls, input latency, audio drift, average and sustained frame rates, time below Xbox cadence and longest stretch below it. |

For each run record the source configuration and commit, native build, game-data source and TU
executable identity, OS, CPU, GPU, driver, audio device, controller, settings, map, mode, player count,
input sequence and comparison point. Keep captures local. Link the local [automated
reports](#m0-automated-comparison-tools) in the private record and identify which conclusions
rely on source, isolated runs, emulated TU Debug, desktop runtime tests or a deployed service.
Record local service tests separately.

Compare exact values where deterministic. For captured pictures and audio, repeat the
reference run to establish capture variation, align frames and samples, and document
acceptance bounds before assessing the port. Inspect local differences even when aggregate
scores look good. A known discrepancy stays open until explained and resolved.

## Public release decision

Keep builds internal through M8. Reuse the same automated suite and manual checks across
packages. Rerun them on each required candidate. Missing features, unverified required
behaviour, simulated-only services and unexplained discrepancies block release.
Missing [security sign-off](#security-throughout-phase-1) or an unresolved applicable
High or Critical issue also blocks release. Record hardware-only uncertainties.
Emulation cannot establish physical NV2A or MCPX behaviour.

### M6 release rehearsal

Complete these checks on clean stock desktop [Release builds](#native-debug-and-release-builds) before M7.
Replay the same sessions in Debug and investigate any difference in game behaviour.
Record the owner and acceptance tests for each additional M7 and M8 launch feature.
At each later rehearsal require both the stock regression suite and the tests for
all features introduced through that stage. Every launch feature must pass before publication.

| Rehearsal | Required evidence |
| --- | --- |
| Coverage | Trace every original Xbox feature to a passing TU case. Recheck inherited behaviour against TU Debug. Verify 1:1 ranking, matchmaking, every service decision and social feature. Record client, API, migration, network and playlist versions together. |
| Player session | Start offline, reach and restore a checkpoint, play split-screen, sign in, invite across platforms, matchmake, use voice, finish, verify results and play again. Interrupt the service and verify recovery, saves and offline play. |
| Service operations | Set and test launch concurrency with simultaneous parties and games. Review account isolation, privacy, abuse reporting, moderation and rate limits. Assign incident owners. Demonstrate monitoring, backup restoration and rollback without lost profiles or duplicate results. |
| Distribution | Install, upgrade and uninstall. Start clean offline, reject missing or incompatible input, select a valid source and verify startup, unchanged data and saves across upgrades. Inspect packages and updates for game files, XBEs, extracted assets, populated caches, SDKs, credentials and private data. Reject any inclusion. Check notices, credits, corresponding source, setup, support and recovery instructions. |

**Freeze the verified stock baseline.** Close all M0–M6 checks on both desktops. Record exact
binaries, inputs, settings, traces and results. Keep TU Debug authoritative for behaviour. If a regression
appears later, pause the affected work, restore parity and rerun affected checks. Review any
reference change independently before accepting new results.

### M7 essential desktop enhancements

Start only after M6 sign-off. Complete each step on both desktops before the next.
For each new source, start with empty caches and both other sources absent. Inventory
maps, shared resources, UI definitions, strings, fonts, artwork, audio, cinematics and
executable data. Keep each reader and conversion separate from the Xbox path. Share
decoding only where layouts, references and results agree. Repeat M6 for each source,
including mixed-source System Link and online play on separate machines.

Resolve the resources required by the [original TU UI](#stock-menu-and-loading-screen)
from the player's own data. Convert incompatible representations into isolated local
caches. An installation's `mainmenu.map` must never dictate a different menu or navigation
flow. Equivalent resources in MCC and Vista remain unverified. Missing required assets
or behaviour block sign-off for that source. Never require a second installation.

#### M7.1 MCC

Add the MCC Halo 2 install folder to the picker. Verify the whole game, menu and loading
sequence with MCC alone. Switch between MCC and the Xbox ISO in both directions and
recheck the independent retail reader.

#### M7.2 Vista

Repeat independently for a Vista ISO, an existing Vista installation and a Project
Cartographer installation. Verify each layout and both directions of source switching.
Keep TU Debug authoritative regardless of the installed executable.

#### M7.3 Simultaneous installations and custom maps

Enable any [combination](#installation-matrix). Remember the player's preferred primary
source for the menu, fonts, startup media and common presentation. Default to Xbox,
then MCC, then Vista. Keep the same menu when returning from another source's map.
Allow a rescan and selection of compatible maps without restarting. If the selected
source disappears, report it and allow reselection without changing saves.

- Build one catalogue through the original [level system](../versions/02.09.27.09809_TU1.5/source/main/levels.cpp#L172)
  and [map selection](../versions/02.09.27.09809_TU1.5/source/interface/screens/screen_custom_game_map_select.cpp#L42).
  Discover stock and compatible custom maps from each enabled source. Validate formats,
  scripts, metadata, previews, dependencies and engine requirements. Explain unsupported
  content. A modded map must never replace the stock menu.
- Collapse only verified equivalent copies, preferring the primary then the default
  order. Keep distinct variants selectable even with identical names. Test ID collisions,
  original limits and stable selection after rescans. Keep campaign progress and
  checkpoints tied to compatible content across source changes.
- Bind each load to the map's installation, shared files and cache through unload.
  Exercise interrupted conversions, stale caches, removal, failed loads, retry and
  switching in both directions. Verify unchanged installations and no stale references.
- Repeat the full parity review for every combination on both desktops. Verify gameplay
  content and simulation agreement across sources in both host directions on System Link
  and Blam-Network. Reject incompatible content before play, even when names or IDs match.

#### M7.4 UI extensions and desktop options

Resolve all earlier gaps first. Use [native C++ definitions](../CODINGSTANDARDS.md#menus-and-game-data)
with the original TU widgets. First test a new submenu, an existing screen change
and a localised rename without injection. Keep stock defaults. Document each
intentional departure, its owner, activation, rollback and tests.

| Change | Example and constraint |
| --- | --- |
| Extension | Add Video Settings or a matchmaking population display. Reuse original navigation, prompts, styling, animations and sound. |
| Override | Change a displayed label or widget action while preserving internal identifiers and the original route in stock mode. |
| Replacement | Replace an individual screen only when smaller changes cannot meet the requirement. Preserve its callers, return path and original implementation. |

Keep Blam-Network behind the original service flows. UI changes confer no authority
to alter ranking, matchmaking, simulation or network admission. Prefer existing
interfaces, programmatic definitions and resource conversion. Runtime tag injection
requires [explicit team approval](../AGENTS.md#systemic-fixes-and-map-compatibility)
as a last resort. Never patch game files.

| Area | Implement and verify on Windows and Linux x86 |
| --- | --- |
| [Frame presentation](#m7-frame-presentation) | Add interpolation, configurable FPS caps and uncapped rendering. Keep simulation, physics, input, audio and network timing unchanged. |
| Display | Support native widescreen and ultrawide beyond the original display modes. Check projection, culling, HUD, scopes, cinematics, split-screen views and menu hitboxes. |
| Controls | Add per-player controller, keyboard and mouse rebinding and mouse settings. Verify dual wielding, zoom, device changes, persistence and restoring defaults. Keep desktop settings separate from Xbox profiles. |
| Configuration | Integrate in-game controls for video, input, enhancements and installation management backed by `config.toml`. Share settings and validation with any optional launcher. Allow direct game startup. Verify persistence in both directions and safe recovery from missing or invalid settings. |

Test options independently and together. Document settings and rebuild both packages. With
options off, repeat the full matrix against TU Debug and M6. With options on, verify intended
differences and identical gameplay for identical inputs. Repeat all five comparisons and the
rehearsal on both exact candidates across all seven installation combinations before M8.

#### M7 frame presentation

Begin in M7.4 after M7.1–M7.3 pass. Work through the
following steps in order on both desktops. At each step, replay the same Xbox
frame with zero, one and several extra desktop frames. **Game state must match
stock at the next Xbox frame and every completed tick** for identical inputs
and service timing.
Keep one authoritative game state. Put presentation storage under `port/`,
outside Xbox structures, saves and network messages.

Keep [`render_frame`](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L186-L248)
on the Xbox schedule. It advances the frame index, borrows Havok memory and
updates visibility. Extra draws must use their own storage and leave these
operations, cache requests and the sound manager on the original schedule.

| Order and subsystem | Implementation | Acceptance test |
| --- | --- | --- |
| 1. Host scheduling and Vulkan | Schedule capped and uncapped output independently of [Xbox timing](#m2-xbox-timing). First repeat completed pictures. Bound queued GPU work and drop late extra pictures. Record the [actual present mode](../port/src/gpu/gpu_vulkan.cpp#L262-L281) and fallback. | A cap below the tick rate still services every due Xbox frame. Exercise slow acquisition, stalls, minimisation, resize and display changes. No extra guest swap, lost input or audio starvation. |
| 2. State capture and lifetime | Retain bounded, read-only copies of consecutive completed poses and each user's final camera, with their own timestamps. Track map, session, full object identity, parent, model and view. Retain resources through GPU completion. | Exercise zero and multiple ticks per camera update, object slot reuse and unload during a draw. Check peak x86 memory and release on failure, disable and shutdown. |
| 3. Cameras and controls | Interpolate [render window copies](../versions/02.09.27.09809_TU1.5/source/main/main_render.cpp#L179-L232). Preserve the observer used by [aim assist](../versions/02.09.27.09809_TU1.5/source/game/aim_assist.cpp#L175-L182) and sound. Keep input sampling on the Xbox frame. | Compare aim, zoom tap and hold, recoil, FOV, collision, HUD alignment and listener positions in one to four views. Test mouse, keyboard and controllers together. No duplicated actions or lost mouse movement. |
| 4. World geometry and visibility | Blend positions and scale, use shortest-path rotations and preserve parent transforms. Sample the result of TU animation and network corrections. Use the same pose for culling, skinning, attachments, shadows, reflections and texture cameras. | Turn past an occluder while a vehicle carries a passenger. Check newly exposed geometry, moving platforms, projectiles and ragdolls. Confirm game visibility, collisions and hit results are unchanged. |
| 5. First-person animation | Sample arms and both weapons relative to the displayed camera. Keep the [stored weapon root](../versions/02.09.27.09809_TU1.5/source/interface/first_person_weapons.cpp#L484-L501) used by [effects](../versions/02.09.27.09809_TU1.5/source/effects/effects.cpp#L3029) on the stock path. | Fire, reload, swap, melee and dual wield while turning. Check muzzle flashes, flashlight and attachment alignment. Compare the next stock marker transforms, ammo and damage. |
| 6. Effects and media | Isolate lighting, occlusion and target history. Sample particles, trails, decals, cloth, weather, water, fog, exposure, camouflage and shader time without advancing their owners. Reuse decoded movie frames. | Compare effect counts, random draws and visibility at stock boundaries. Check fades, in-engine cinematics, movie skip, lip sync, PCM timing and return to play. |
| 7. Settings and recovery | Expose interpolation independently of the FPS cap and uncapped mode through `config.toml`. Keep stock defaults. Discard invalid history before releasing resources. | Test missing and invalid values, persistence, toggles and return to stock. Repeat the transition and timing cases below with each data source. |

**Sampling and latency.** Start with one interval of visual history. Choose a
display time between two compatible samples and clamp its fraction of that
interval to 0–1. At steady 30 Hz and 120 FPS the four pictures span 0%, 25%,
50% and 75% of the motion before the next endpoint. At 144 FPS the ratio is
4.8 pictures per tick. Use timestamps even when TU has no fractional tick left.
Compare endpoints with stock captures and intermediate poses with known motion.
Budget one 30 Hz tick (33.3 ms) for this proposed delay. Measure
input-to-display latency and audio alignment before accepting it.

Hold the last valid pose while its clock is stopped or a sample is missing.
Start fresh on a cut, teleport, respawn, parent or model change, discontinuous
network correction, BSP switch, checkpoint restore, session or view change.
Reject reversed or duplicate sample times. Test fast continuous motion alongside
each jump. Check that no stale pose crosses a load, failed load or recovery.

**Acceptance on both desktops.** Keep the simulation at 30 ticks/s for stock
output, caps below 30 FPS, caps of 30, 50, 60, 90, 120, 144, 165 and 240 FPS,
and uncapped rendering. Verify the guest clock against ten seconds of
monotonic time. In a steady, unpaused local replay at normal speed, sample
[`main_time_get_absolute()`](../versions/02.09.27.09809_TU1.5/source/main/main_time.cpp#L289-L320)
and `game_time_get()` together after each game update. Start with no fractional
carry. Require 300 completed ticks over 600 guest blanks at every presentation
rate. Record the callback count separately because the target blank can lead it.

Switch the host between 50 Hz and 60 Hz during play and verify the guest clock
stays at 60 Hz. Test uneven intervals, CPU and GPU stalls and focus changes
separately against TU catch-up and pause behaviour. Record actual presentation
intervals, repeated and dropped pictures, queue depth and the [timing metrics](#parity-review).
Verify that each cap limits desktop output without changing the Xbox schedule.
In uncapped mode check that the software limiter is inactive and report any
remaining GPU or display limit.

Check controls first with identical device events, then replay identical player
actions to isolate simulation. Compare tick state, event order, Havok contacts,
random seeds, scripts, saves and restored state. Repeat [mixed-peer play](#networking-by-milestone)
with stock and enhanced settings in both host directions. Check packet scheduling,
voice, corrections, migration and results on System Link and online separately.

Follow the [capture format](m0-comparisons.md#capture-format) for comparisons
across frame rates. Record the host refresh rate, cap and interpolation mode in
`configuration`. Keep the same seed, simulation settings and inputs on both sides.
The [runner](../port/tools/compare.py#L137-L182) accepts one simulation record
per tick and one rendering record per tick and camera. Keep an ordered frame
trace alongside these records. If two Xbox frames share a tick and view,
compare the repeated view in a separate trace. Record intermediate pictures
by view, sample pair and presentation time. Apply the same [M7 package checks](#m7-essential-desktop-enhancements)
with the options off and on.

### M8 Android ARM64

**Start only after M7 passes on both desktops.** This is the last milestone before public
release. Keep the Windows and Linux x86 jobs running. Add Android `arm64-v8a` builds and
asset-free checks to CI in M8. Verify the packaged native libraries are AArch64 ELF64 and
test the actual package on physical ARM64 devices.

**32-bit guest, 64-bit host.** Preserve the Xbox guest ABI in memory as well as on disk.
Guest pointers and address-sized fields remain four bytes. Native Android pointers are eight
bytes. Resolve guest addresses through the owning memory or handle service. Never truncate a
host pointer or store it in guest state. Test null and invalid references, bounds, alignment,
lifetimes and round trips with host memory above 4 GiB.

| Area | Required evidence |
| --- | --- |
| Engine and ABI | Use TU 1.5 Debug for code and behaviour. Check guest sizes, offsets and packing. Audit pointer casts, calling conventions and x86 assembly. Compare arithmetic, checksums, Havok and the 30 ticks/s simulation with the verified desktop runs across display refresh rates. |
| Data and lifecycle | Test all seven installation combinations, including custom maps. Verify read-only access, permissions, cache isolation, saves, low storage, interrupted map copies, process death and restart. |
| UI | Repeat stock menu and loading comparisons and test native extensions on device. Check settings, selection and focus after suspension and surface recreation. |
| Devices | Verify SDL3, Vulkan surface recreation, MCPX spatial audio and voice, input and split-screen. Test suspend, resume, focus, device changes, sustained performance and thermal throttling. |
| Multiplayer | Verify System Link, matchmaking, social features and voice with Android, Windows and Linux peers. Swap host roles and compare simulation and results before and after interruptions. |

Repeat the [parity review](#parity-review), all five comparisons and the [release
rehearsal](#m6-release-rehearsal) on the final packages. Verify all 21 cells in the
[installation matrix](#installation-matrix). Check for game files in each package and update.
Record device and OS coverage, failures and skipped tests. Any unverified combination blocks
publication.

### Publication

Publish the three packages verified in M8 unchanged after final review of M0–M8. Require
matching, build and runtime results separately. Any further changes require fresh
verification of the affected packages.
