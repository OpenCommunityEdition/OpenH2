# OpenH2 Phase 1 — Public release on Windows, Linux and Android

**[60-day target](#implementation-order)** · Main menu by Day 25 · First
gameplay by Day 30 · [Public release review](#public-release-decision) by Day 60

**M0–M6 establish retail parity and prepare the release.**
[M7](#m7-essential-desktop-enhancements) adds MCC, then Vista, then the
essential desktop options. [M8](#m8-android-arm64) brings the complete
game to Android ARM64 before any platform ships.

**Status — [M2 utility drives and persistent map cache recovery](m2-file-reads.md#utility-drives-and-persistent-recovery).** Run the sep27
[memory](m2-physical-memory.md) and file checks separately from the
[standalone host](m1-review.md) and [boot symbol inventory](m2-boot-symbols.md)
on Windows and Linux x86.
**sep27 is the source baseline. The original Xbox retail ISO defines
correct behaviour throughout Phase 1.** Start the
[Profile vs Shipping parity audit](#m0-profile-vs-shipping-parity-audit)
in M0 and review the findings at every milestone.

Build on [GuvenHuso's Step 8](#step-8-foundation)
with SDL3 for desktop devices and Vulkan for NV2A graphics. Exclude
Step 8's physics implementation. Use
[Kirklandsig's Havok](#m0-havok-review) once it passes M0. Preserve the full
[Xbox MCPX audio requirements](#mcpx-audio-through-sdl3) on both desktops.
Players must be able to start, play and quit with either mouse and keyboard
or a controller. Keep Windows and Linux on 32-bit x86. Start Android
ARM64 only after M7. Defer other architectures and gameplay changes.

The goal is 1:1 behaviour across the whole game. A playable level is an
intermediate milestone. Track every difference from Xbox, including missing
services and hardware features. Native mouse and keyboard are an explicit
desktop addition. Preserve the original actions, game rules and controller feel.

## Day-one player experience

**Bring your own game.** All three release packages must support all three
sources. Players need only one.

| Player supplies | First required |
| --- | --- |
| An ISO of the original Xbox Halo 2 retail disc | M0 through M8, and the behavioural reference throughout |
| Local Halo 2 data from Halo: The Master Chief Collection (MCC) | First in [M7](#m7-essential-desktop-enhancements), after Xbox parity |
| Local Halo 2 for Windows Vista data | Second in M7, also required for release |

Explain the choices before download and show how to select a source on
first launch. If it is missing or incompatible, explain the problem and
let the player choose again. Read each source without modifying it. Keep
[map copies](m2-file-reads.md#threaded-map-copies) local and separate from
the installation. OpenH2 never bundles or downloads the game files.

**Phase 1 requires 1:1 Halo 2 ranking, matchmaking and every original
networking and social feature on all three platforms.** Start in M0 with the
[sep27 defaults](#m0-networking-and-social-baseline). Use the
[Blam-Network API](#halo-2-services-in-blam-network) for all online services.
Local play and System Link must work without an online account, internet
access or a running API. Keep builds internal until all release checks pass.

| Players can… | Required on day one |
| --- | --- |
| Play the whole campaign | Finish solo and [two-player split-screen co-op on one machine](../versions/02.09.27.09809/source/networking/logic/life_cycle/life_cycle_handler_in_game.cpp). Check every mission and difficulty, cinematics, progress, death, restart and the original save rules for each mode. |
| Play together on one PC | Support two to [four local players](../versions/02.09.27.09809/source/game/players.h), independent profiles, controls, HUDs, views, audio and scoring. Exercise supported split-screen combinations on LAN and online too. |
| Run custom games | Play every stock map, preset and [game type](../versions/02.09.27.09809/source/game/game_engine_list.cpp) including Slayer, Capture the Flag, Assault, Oddball, King of the Hill, Juggernaut and Territories. Edit, save, reload and replay variants. |
| Play across machines | Play over System Link without internet access. Play online through Blam-Network, including mixed Windows/Linux groups and [16-player sessions](../versions/02.09.27.09809/source/game/game.h) where allowed. |
| Find friends and stay together | Use the original menus for sign-in, guests, friends, recent players, presence, invitations, parties, clans, messages, voice, privacy and feedback. Keep the party together between games where Xbox does. |
| Compete and track results | Use Quickmatch, Optimatch, custom lobbies, ranked, unranked and clan playlists. See correct results, ranks, leaderboards and service notices after restarting. |
| Configure desktop play | Use the [M7 options](#m7-essential-desktop-enhancements) or retain the verified Xbox presentation and default controls. |

In M0, compare the retail Xbox menus and content with sep27 callers and
data requirements. Record each feature, expected result, evidence,
owner and test on both desktops. Track later title updates and map packs
separately from launch content. Verify the original content and update
flows. Record differences from sep27 in the audit.

## Branches and continuous integration

After this plan merges, create `phase1` from the updated `main` in
`OpenCommunityEdition/OpenH2`. Use the same repository for development,
review and GitHub Actions throughout Phase 1.

| Branch | How changes land |
| --- | --- |
| `main` | Keep the matching decompilation stable. Review the port for merge from `phase1` only after the [public release checks](#public-release-decision) pass. |
| `phase1` | Integrate reviewed changes through pull requests. Require [code review](#code-review-at-every-milestone) and passing Windows and Linux checks on the latest revision before merging. |
| Feature branches | Branch from `phase1` for one independently testable change, such as `native-build-system` or `retail-parity-audit`. Target `phase1` in the pull request and include results and outstanding checks. |

**Day 1 of M0.** The [native port workflow](../.github/workflows/port.yml)
runs **Windows x86** and **Linux x86** on pull requests targeting `phase1`
or `main` and on pushes to `phase1`. Both x86 probes passed on the
[first merged revision, `dc5d4de`](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51868344523).

| When | Required work on each hosted runner |
| --- | --- |
| Day 1 | Compile, link and run a small asset-free program. Verify that it targets x86, uses four-byte pointers and has the expected format (PE32 on Windows, ELF32 on Linux). Fail the job if any check fails or the program cannot run. |
| During M0 | Run the [comparison tool tests](#m0-automated-comparison-tools) as they land, including deliberate differences. Check data layouts and allocator correctness. Add isolated Havok tests once the [dependency review](#m0-havok-review) passes. |
| As native targets become available | Build and link the desktop host and game from a clean checkout. Check dependencies and run the growing asset-free regression suite. Report compilation, linking and test results separately. |

Develop locally on Windows. The hosted Linux job requires no local Linux
installation or WSL. Keep retail images, Xbox executables, proprietary SDKs,
private captures and credentials out of CI. Publish check results without
distributing playable builds. Verify gameplay, GPU output, audio, controllers
and mixed Windows/Linux sessions on suitable systems before release.

### Run the x86 check locally

From the repository root, run the [probe driver](../port/tools/check_x86.py)
with Python 3 and LLVM's `clang++` and LLD on the search path.

| Host | Prerequisites | Command |
| --- | --- | --- |
| Windows | Visual Studio C++ x86 build tools and Windows SDK | `python port/tools/check_x86.py` |
| Ubuntu 24.04 x86-64 | `clang`, `lld` and `g++-multilib` | `python3 port/tools/check_x86.py` |

The driver compiles and links a [standalone program](../port/tools/check_x86.cpp)
in a temporary directory, verifies the executable header and runs it.
Expect `Verified PE32 (i386)` or `Verified ELF32 (i386)`, then
`Pointer size: 4 bytes`. This checks the host toolchain and runtime.
Xbox object matching, the game build and gameplay need separate checks.

Follow the [M0 comparison guide](m0-comparisons.md) to run the five
asset-free cases and the isolated sep27 scoring and random state checks.

## Code review at every milestone

**Every Phase 1 change must follow [AGENTS.md](../AGENTS.md) and
[CODINGSTANDARDS.md](../CODINGSTANDARDS.md).** Read both before each
assignment. Review the design before substantial work, review each change
as it lands and check the combined diff before closing any milestone from
M0 through M8. Include Step 8 code we adopt, new code, tests, build files
and documentation.

| Required review | What to check |
| --- | --- |
| Preserve Xbox matching | Require [fresh local object comparisons](#matching-dependencies-and-native-builds) for every affected Xbox unit and configuration before merge. Report these separately from native CI and runtime tests. |
| Verify retail behaviour | Update the [Profile vs Shipping audit](#m0-profile-vs-shipping-parity-audit) for affected paths. Link the retail evidence, expected result and Windows and Linux checks. Carry unverified cases into the next milestone with an owner and a test. |
| Write in the Xbox style | Read a nearby sep27 implementation and trace a caller. Match its [engine vocabulary](../CODINGSTANDARDS.md#original-engine-vocabulary), naming, declaration order, indentation, braces, section headings and comments in OpenH2 C and C++ code, including new native modules. |
| Preserve engine meaning | Keep original names, types, signatures, constants, units and limits. Use the same term for the same operation across game and port code. Keep host-specific types and conversions at the platform boundary. |
| Remove dead and redundant code | Trace callers, callbacks and build configurations before removing unused paths, obsolete stubs, duplicate work or temporary diagnostics. Preserve validation, useful diagnostics, compatibility paths and regression coverage. |
| Condense for readability | Reuse existing operations and constants where their meaning matches. Simplify control flow, trim unnecessary wrappers and keep ownership clear. Keep distinct behaviour separate even when combining it would save lines. |
| Optimise with evidence | Look for repeated work, unnecessary allocations and retained resources. Measure the same workload before and after an optimisation. Verify output, timing and simulation agreement on affected targets. |

For example, the [sep27 sound manager](../versions/02.09.27.09809/source/sound/sound_manager.cpp)
uses `listener_index` to select a listener and `pitch_in_cents` for pitch.
Use those names for the same values in native audio code. Keep the unit
explicit when converting to a playback rate.

Limit cleanup to the work under review. Preserve apparently redundant
constructs in matching sources, where even an unused local can affect
generated Xbox code. Keep vendored files unchanged and fix generated
code in its generator.

**Before closing each milestone**, complete the [final review](../AGENTS.md#final-review)
and [simplification pass](../CODINGSTANDARDS.md#final-pass). Resolve standards
violations and rerun affected checks after the last edit. Record what was
reviewed, whether review was independent or self-review, changes made,
measurements, test results and any gaps. Keep the milestone open while
required review or verification remains incomplete.

## Step 8 foundation

**GuvenHuso** developed Step 8 against OpenH2 `5064962`. Use his native
port as the starting point for integration. Keep the current OpenH2 checkout
and review the changes in `openh2-port.patch` by subsystem. Preserve his
authorship and the original dependency credits.

| Area | What to carry forward | What to verify or replace |
| --- | --- | --- |
| Desktop and engine services | x86 build driver, SDL3 host, Xbox services, storage, media and tests | Check both builds, memory layouts, game data and every change to sep27. |
| Graphics and input | NV2A translation, Vulkan renderer, SDL3 events and game input | Compare presented frames with [retail Xbox captures](#establish-the-reference). Complete mouse support in menus, key bindings and physical controller tests. |
| Physics | Bungie's existing sep27 game code | Exclude Step 8's `port/src/havok/`, physics headers, tests and build inputs. Connect the game to Kirk's Havok through the [native adapter](#native-havok-adapter). |
| Audio | Verified DirectSound calls, packet handling and SDL3 output | Replace stereo panning and approximate effects with measured MCPX behaviour. |
| Networking | Socket handling and test cases | Resolve the custom transport's Xbox incompatibility. Track online services and voice separately. Compare Step 8's heap with [Kirk's allocator](#m0-network-allocator-comparison) before selecting one. |

GuvenHuso reports the menu and Lockout running on both desktops. Reproduce
both cases with the new physics and audio paths. His results give us a
starting point. Every milestone still needs evidence from our integration.

The reviewed archive is `OpenH2-native-port-step8-2026-12-25.zip` (SHA-256
`5ded96963b605d0f274beda0bebf34c934b5017c2523e9a943069e9427fb5eb3`).
The [M0 Step 8 review](m0-step8.md) records the patch conflict with our
CI workflow, all 13 sep27 edits and the 51 game files blocked after removing
the replacement Havok headers. The [MCPX gap analysis](m0-mcpx.md) includes
a repeatable mixer probe and the retail evidence still needed.

## Establish the reference

At `0d162c3`, the [matching workflow](project.md#known-limits) compares
functions in individual objects. It supplies neither a linked game nor native
build targets. The reported 100% excludes dependencies including Havok,
RockAll, Bink, Xbox libraries and XCR. Global data also needs separate checks.

| Purpose | Phase 1 reference |
| --- | --- |
| Game source | Compile only the [September 27 game source](../versions/02.09.27.09809/source) (`02.09.27.09809`, `sep27`). Preserve its vocabulary, interfaces, layouts and matching Xbox configuration. |
| Behaviour | The original Xbox retail ISO's unpatched `default.xbe` (Shipping) and its own game data settle differences with Profile or Debug. Preserve confirmed retail behaviour, including original bugs, on both desktops. |
| Retail symbols | Use the verified [2004 Sep27 Shipping linker map](m0-retail.md#september-build-identification) to identify calls in the audited disc executable. Recheck section identity before applying it to another executable. |
| Supplementary evidence from M2 onwards | Use earlier September builds, NearShip, the July 2005 rebuild and the [2007 Debug build](#2007-debug-reference) to trace differences and design tests. Confirm behaviour against Shipping. |
| Game data | Use only the read-only Xbox retail ISO through M6 for maps, shared resources, fonts, media and required executable data. In M7 verify each additional source independently against that baseline. |
| Runtime testing | Run the native port with retail data. For comparison, run that disc's `default.xbe` under an Xbox emulator where supported. Label captures as emulated retail. |
| Xbox object matching | Use only the matching revision's verified executable and linker map. September 15 `symbols` and `profile` remain for code verification only. Exclude both from native builds. |

**M0 retail check.** See the [disc inventory and initial parity matrix](m0-retail.md)
for repeatable checks and outstanding evidence. Accept an existing local
image path or use the Git-ignored `orig/retail/Halo 2.iso`. Record separate
SHA-256 hashes for the ISO and
its `default.xbe`, plus build, region, language and title update state.
Check the image against a trusted reference for that release where available.
Compare the executable hash with [Kirk's retail target](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/README.md#L240-L250)
before relying on his decompilation for that disc. Investigate mismatches
and record missing references. Verify the
disc layout, shared resources, cache headers and first menu load as each
path becomes available. Keep the original image unchanged and all extracted
data local.

Original Xbox hardware is unavailable. Record the emulator revision, settings
and limitations. Desktop agreement and emulation alone cannot establish
physical NV2A or MCPX behaviour.

### 2007 Debug reference

The 20 March 2007 Xbox Debug build is an optional reference from M2 through
M8. It shares the `02.09.27.09809` build string with sep27. The supplied
`build_info.txt` labels it TU 1.5. Its relationship to the public title
update remains unverified.

Keep `halo2debug.xbe`, its linker map `halo2debug.map`, `build_info.txt`
and `debug_menu_init.txt` local under the Git-ignored
`orig/references/tu-1.5-debug/`. Exclude them from builds, CI and release
packages. Never use the Debug executable or map for September object matching.

Use the map and executable to trace boot order, Havok calls and MCPX setup.
Use the menu file to identify diagnostic tests. Record Debug findings
separately in the [parity audit](#m0-profile-vs-shipping-parity-audit).
Trace each finding to the sep27 caller and check the same operation in
Shipping. Leave the case open if retail evidence is missing.

For example, [physical memory initialisation](m2-physical-memory.md#shipping-comparison)
requests the same range in both executables, but the initial protection
argument differs. Test the Shipping value. For [ranking](#ranking-and-matchmaking-parity),
use the [verified retail XP thresholds](m0-network-services.md#client-cases)
for both OpenH2 and Blam-Network. The lower Debug thresholds do not establish
historical playlist rules.

### Matching dependencies and native builds

**Fresh Xbox object matching is required throughout Phase 1.** All three
original executable and linker map pairs passed [bootstrap](../bootstrap.py).
The [M2 baseline](m0-retail.md#fresh-xbox-object-matching) records the first
local comparisons and remaining gaps. Use the following procedure for
changes to matching sources, included headers, port hooks or build inputs
that can affect Xbox output.

1. Identify the affected units, including callers that compile changed
   headers. Before editing, run [the matching tool](matching.md) on each
   unit with its original configuration. Use `-v sep27` for September 27
   Profile and both `-v symbols` and `-v profile` for shared September 15
   code. Never substitute Shipping, Debug or a level map for matching inputs.
2. Repeat on the final revision and compare `ninja progress` before and
   after where the complete dependencies are available. If the aggregate
   build is blocked, still compile and compare every supported affected
   unit. Preprocessing, existing reports and green native CI cannot
   establish a fresh match.
3. Record revision, configuration, units, matched and total functions,
   data differences and blocked checks in the PR. Inspect the comparison
   output even on a successful exit. Zero compared functions give no
   function coverage. Resolve regressions before merge and preserve
   the original flags, mappings and comparison rules. Keep blocked units
   open with the missing dependency and a repeatable check.

For documentation or native-only edits with no effect on Xbox compilation,
state why matching is inapplicable. Keep all executables, linker maps,
generated objects and private reports local. Only publish the findings.

M0 and the native build must work without the [matching SDKs](setup.md).
Keep any authorised local copies under `external_libraries/` solely for
matching. Verify both native builds in a clean checkout without these SDKs.

- **Xbox XDK 5849.** Implement Xbox services through the reviewed native
  interfaces. Keep proprietary SDK headers and derivatives out of the port.
- **Havok 2.3.0 for Xbox.** Retain Bungie's sep27 physics callers.
  [Kirk's retail-derived implementation](#m0-havok-review) remains the
  preferred candidate. The [M0 findings](m0-havok.md) keep integration
  blocked pending provenance, rights and compatibility checks.
- **Microsoft Rockall.** Preserve the sep27 [heap interface](../versions/02.09.27.09809/source/memory/rockall_heap.h).
  The [Windows and Linux x86 results](m0-network-allocator.md) leave the
  [M0 selection](#m0-network-allocator-comparison) open pending capacity
  and interface checks. Neither benchmark implementation is linked into the game.

### Engineering references

- **OpenCE.** Compare [shared desktop services](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/port/windows/README.md),
  [NV2A combiner decoding](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/port/linux/src/nv2a_psh.c)
  and [HRTF measurements](https://github.com/OpenCommunityEdition/OpenCE/blob/cc6a0edaf0f5ebab09818519585bc76e04b13a18/tools/harness/tests/test_hrtf.py).
  The measurement method is useful, but its Full HRTF reference differs
  from the light four-channel mode selected by [sep27](#mcpx-audio-through-sdl3).
- **[Kirklandsig's Halo 2 port](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/README.md#L370-L383).**
  Check how it identifies missing symbols, translates graphics to Vulkan
  and compares simulation ticks. Distinguish its native changes from its
  decompilation of the retail executable.
  Review [Havok](#m0-havok-review) and the [network allocator](#m0-network-allocator-comparison)
  independently in M0.

Record the upstream revision, sep27 callers and retail evidence for each decision.
Review provenance and licensing before incorporating any third-party code.

## Implementation order

Day 1 is the first day of M0. The 60 calendar days assume continuous
engineering work. Revisit the forecast after M0 and M1 using measured
progress and outstanding dependencies. Each milestone requires the
[code review above](#code-review-at-every-milestone) and the specific
checks below. Verify native behaviour on **both Windows and Linux x86**.

Start [Windows and Linux CI](#branches-and-continuous-integration) on Day 1.
Record unavailable checks as blocked. Keep the allocator decision open
until comparable benchmarks run on both platforms.

The [M0 review](m0-review.md) records the checks and remaining dependencies.
The [local networking and social baseline](m0-network-services.md) records
the verified retail defaults, client decisions and remaining service tests.

Through M6, preserve stock presentation and controller layouts. Keep
per-player input handling in the port from the start. Defer user-facing
rebinding, desktop sensitivity controls, the settings file and any launcher
to M7. Budget M7 and M8 after M6. If the work exceeds Day 60, revise
the release forecast and keep all three builds internal.

| Days | Milestone | Evidence needed to close the milestone | Required code review focus |
| --- | --- | --- | --- |
| 1–2 | **M0** · Reference and dependencies | Pass both [x86 CI jobs](#branches-and-continuous-integration) on `phase1`. Inventory [retail data](#establish-the-reference), record the [Profile vs Shipping audit](#m0-profile-vs-shipping-parity-audit) and deliver [five automated comparison tools](#m0-automated-comparison-tools). [Review Step 8](#first-changes-to-review) and record MCPX gaps. Complete the [allocator comparison](#m0-network-allocator-comparison), [Havok review](#m0-havok-review) and [local networking baseline](#m0-networking-and-social-baseline). | Trace sep27 edits and dependencies. Verify each tool catches a known difference. |
| 3–5 | **M1** · Desktop host | Build the [Step 8 host](#native-port-layout) independently of physics. Present a frame, recreate the swapchain, play and capture PCM, receive mouse, keyboard and gamepad events, then restart cleanly. | Check startup, cleanup and duplicated platform code. |
| 6–20 | **M2** · Engine integration | Test real sep27 callers for memory, file reads, a Havok world step, a textured quad, [MCPX spatial sound](#mcpx-audio-through-sdl3) and both control paths. Account for every unresolved symbol needed to boot. | Check adapter ownership, units and repeated work per draw, voice and tick. |
| 21–25 | **M3** · Integrated boot | Link with the reviewed Havok implementation and MCPX mixer. Play startup media, capture the visible and audible menu, create and reload a profile, change settings and exit. Repeat with each input method alone. | Remove obsolete boot workarounds and temporary tracing. |
| 26–32 | **M4** · First playable mission | Aim for player control by **Day 30**. By Day 32, compare a full mission using the same retail data on both desktops and in emulation where supported. Cover combat, driving, scripts, a BSP transition, death, checkpoint restore and return to the menu. | Profile gameplay and check tick order after optimisation. |
| 33–48 | **M5** · Full coverage | Complete campaign and local co-op. Exercise every stock map, game type and supported player layout. Verify System Link, voice and online services separately. | Review shared paths, resource lifetime and distinct regression cases. |
| 49–60 | **M6** · Parity review | Repeat on clean installs. Compare captures and timing. Record results by platform and mode against the [parity matrix](#parity-review). | Review the full Phase 1 diff against both guides and recheck fixes. |
| After M6 | **M7** · [Game data and desktop enhancements](#m7-essential-desktop-enhancements) | Verify MCC first, then Vista, then add desktop options. Repeat stock checks against M6. | Require all three sources to pass on both desktops before M8. |
| After M7 | **M8** · [Android ARM64](#m8-android-arm64) | Port the complete game to Android and verify all three data sources on devices. | Repeat the release checks on all three platforms before publication. |

Start physics, graphics, audio, input, LAN and local online service tests
together in M0. Run M0–M3 with local test accounts and scripted responses
while backend access is unavailable. Track live tests separately. M4 is
the first milestone that requires an authorised, working service. If access
is delayed, keep the live checks open and continue desktop, LAN and local
testing. Revisit the release forecast at each review.

| Milestone | Networking and social features | Ranking and matchmaking |
| --- | --- | --- |
| M0 | Map each retail feature to its sep27 callers, proposed service operation or offline path, owner and test. Document access gaps. | Pin the sep27 defaults, compare client decisions with Shipping and identify unknown server decisions. |
| M1 | Test identity, guest slots, sign-out and service loss. Verify offline startup without contacting Blam-Network. | Run the [sep27 scoring cases](#ranking-and-matchmaking-parity) locally. Verify playlist and clan records stay separate. |
| M2 | Exercise real game tasks against the local test service for sign-in, friends, presence, session creation, search and cleanup. Test LAN discovery on separate machines. | Replay the same candidate sessions on both desktops. Compare search bounds, eligibility, connection quality, team selection and game selection. |
| M3 | Add a friend, send and accept an invite, join a party and change leader from the original menus. Test private and full lobbies. | Verify Quickmatch, Optimatch, rank icons, ranked guest rejection, cancellation and failed joins. |
| M4 | Repeat M1–M3 online tests against the authorised service. Finish mixed Windows/Linux matches over LAN and the internet. Matchmake as a party and use voice. | Compare API scoring with the audited retail cases. Complete ranked head-to-head. Retry submission and sign back in. Verify one update per player and the correct rank. |
| M5 | Pass every service case, including split-screen guests, full 16-player games, host loss, reconnects and service outages. | Cover all playlists, clans, ties, quitters, conflicting reports and host migration. Confirm custom and unranked games leave ranked standings intact. |
| M6 | Rehearse the [public release](#public-release-decision) with both packaged clients and the release API. Repeat after rollback and recovery. | Repeat the reference cases and live matches. Verify persistent standings and close every discrepancy against the pinned rules. |
| M7 | Repeat mixed-platform play with different display, frame rate and input settings on each peer. | Confirm identical game inputs still produce the same simulation, match results and persistent standings as M6. |
| M8 | Test Android with both desktops as host and client, including device suspension and reconnection. | Compare ARM64 and x86 state, matchmaking decisions, voice and results across all three data sources. |

Continue independent work while a dependency blocks another path. If any
case remains blocked, unverified or different on Day 60, report the gap
and keep Phase 1 open.

### M0 Profile vs Shipping parity audit

Compare the [sep27 Profile configuration](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/config.json)
(`halo2profile.xbe`) with Shipping on the [retail ISO](#establish-the-reference).
Both [sep27](../versions/02.09.27.09809/source/shell/shell.h#L11-L16) and
[Kirk's retail target](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/version_compatibility.cpp#L8-L20)
record `02.09.27.09809`. A shared build string cannot establish parity.
Compare code, initial data and observable results separately.
The [M2 audit](m0-retail.md#september-build-identification) verified all
33 Shipping sections against the disc. Use both original binaries to
check differences in the source replay. Confirmed examples include
initial page protection and session admission. The [audio call order](m0-retail.md#directsound-initialisation)
agrees, while mixer output still needs measurement.

| Area | First comparison |
| --- | --- |
| Build and data | Identify Profile diagnostics, compile-time branches, calling conventions, initial values, limits and map and save compatibility checks. Separate compiler and layout differences from changes in behaviour. |
| Campaign and simulation | Compare tick order, arithmetic, AI, scripts, Havok calls, progression, checkpoint restore and split-screen state for the same inputs. |
| Presentation and input | Compare NV2A state and output, MCPX voice and effect settings, controller actions, menu responses and per-player views. |
| Networking and social features | Trace session admission, replication, ranking, playlists, matchmaking and online tasks. Separate client decisions from historical service responses. |

**First case — session admission.** [Profile selects](../versions/02.09.27.09809/source/networking/network_utilities.cpp#L36-L44)
[executable type 3](../versions/02.09.27.09809/source/networking/network_utilities.h#L12-L19)
and [checks the type and build range](../versions/02.09.27.09809/source/networking/network_utilities.cpp#L350-L389).
Kirk's retail decompilation [advertises 4](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/network_session_browser_summary.cpp#L131-L136)
and [checks for 4 when joining](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/network_session_client.cpp#L425-L433).
Hold the build at 9809 and vary the executable type. Record acceptance and
rejection against the ISO where observable. Keep compatibility checks intact
and verify actual play separately.

**M0 completion.** Add an initial entry for each area to the
[parity matrix](#parity-review). Record the sep27 caller, retail evidence,
input, expected result, first difference, owner and next test. Mark missing
evidence as unverified. Link each finding to a repeatable comparison or a
specific blocked check. Identify which findings affect the next milestone.

**M1–M6.** Check the disc revision and emulator settings. Trace the first
divergence through the reader, sep27 caller and native service. Fix format
handling in the reader. Reproduce confirmed Shipping behaviour in the owning
native module, preserve Xbox matching and rerun the case on both desktops.
When the ISO cannot settle a question, document the provisional assumption
and keep the case open. Agreement with sep27 or another port alone cannot
close it.

### M0 automated comparison tools

Build one repeatable runner with five comparisons under `port/tools/` and
asset-free tests under `port/tests/`. Start on Day 1. Capture startup, menu,
gameplay and exit from the emulated retail `default.xbe` as far as it runs.
For each unavailable observation, record the last successful step, the
missing evidence and the next test. Use isolated sep27 routines and small
synthetic cases to exercise the tools before the integrated game boots.

| Tool | Compare | Deliberate change the tool must catch in M0 |
| --- | --- | --- |
| Rendering | Align frames by game tick and camera. Compare draw state where available, render targets and presented pixels. Save a difference image and identify the first affected frame and region. | Shift a textured quad by one pixel. |
| Audio | Align PCM at a known event. Compare channels, pitch, arrival time, level, impulse response and reverb decay. Report the first differing sample range and channel. | Swap two distinct channels or apply Doppler twice. |
| Physics | Replay identical world inputs and steps. Compare body transforms, velocities, activation, contacts, ray casts and callback order by stable object ID. | Move a contact to the next step. |
| Matchmaking | Replay the [ranking and matchmaking cases](#ranking-and-matchmaking-parity) with fixed candidates, timing and random inputs. Compare admission, search bounds, teams, game selection, XP and rank. | Change the demotion rule at exactly 7,750 XP for skill 20. |
| Simulation state | Replay tick-indexed inputs and seeds. Compare ordered events, players, objects, AI, scripts, random state and checkpoint restores. Compare named fields and exclude host addresses and padding. | Advance the random sequence once and identify the first divergent tick and field. |

**M0 completion.** Document the command, inputs and expected result for
each tool. Run each twice on identical fixtures on Windows and Linux, then
run the changed case. Require a repeatable pass, a failure that identifies
the first difference, and a distinct blocked result for missing or
incompatible evidence. Produce a readable summary and a machine-readable
report. A fixture pass verifies the comparison tool only.

**Use through M6.** Run asset-free checks in both CI jobs from M0.
Connect each tool to real subsystem output in M1–M2, then replay menu,
mission and multiplayer cases in M3–M5. Repeat all five on both release
builds in M6. Keep game data and captures local. Record the source revision,
configuration, input sequence, seed and comparison settings with each
baseline. Review changes to expected results independently of the run
being evaluated.

### M0 networking and social baseline

Blam-Network development access and historical Xbox Live configuration
files are unavailable. Neither is required for M0. Start with a local test
service under `port/tests/` that exercises requests, responses, timeouts
and cancellations without a remote account. Record the following evidence.

1. **Pin the rules.** Use the built-in sep27 [network configuration](../versions/02.09.27.09809/source/networking/network_configuration.cpp#L271-L399)
   and [seven default playlists](../versions/02.09.27.09809/source/game/multiplayer_game_hopper_file.cpp#L807-L949).
   Record the source revision and version both sets of rules. Generate test
   cases from those defaults. Compare them with the ISO's built-in rules
   and record any confirmed Shipping differences as separate expected results.
   If historical `network_configuration.dat` or
   `multiplayer_hopper.dat` files become available, record their date and
   provenance and compare them separately from the launch defaults.
2. **Inventory every feature.** Trace the [network lifecycle](../versions/02.09.27.09809/source/networking/logic/network_life_cycle.cpp),
   [online services and voice](../versions/02.09.27.09809/source/networking/online)
   and [original menus](../versions/02.09.27.09809/source/interface/screens).
   Use the [service checklist](#halo-2-services-in-blam-network) as a minimum.
   Include permissions, notifications, failure paths, recovery and teardown.
   Record missing peers, accounts, services and peripherals.
3. **Capture reference cases.** Record inputs and outputs for scoring,
   party adjustment, search and team selection. Separate client decisions
   from service decisions. Track Xbox Live candidate ordering and disputed
   match outcomes as open until verified. The defaults alone cannot
   establish what a particular Xbox Live deployment returned.

### M0 network allocator comparison

**Kirklandsig's [page-based allocator](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/pages.c)
is the preferred candidate** for the native network heap. Compare it with
GuvenHuso's Step 8 first-fit allocator in `port/src/rockall_heap.cpp`.
Both manage local memory, so the comparison can run without Blam-Network
access or the Rockall SDK.

| M0 check | Evidence required before adoption |
| --- | --- |
| Provenance and licensing | Review the allocator, headers, tests and dependencies separately from Havok. Check [upstream terms](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LEGAL.md) and [OpenH2's dependency rules](../AGENTS.md#xbox-sdk-game-data-and-dependencies) for each candidate. Record the source revision or archive hash, licence, required notices and any unresolved rights before importing code. |
| sep27 compatibility | Exercise each cleared candidate in isolation through `c_fixed_memory_rockall_heap`. Preserve the [callers and accounting](../versions/02.09.27.09809/source/networking/network_memory.cpp#L844-L934). Verify x86 layouts, alignment, requested sizes, pointer validity, stable live allocations, exhaustion, recovery and teardown. Keep adaptation outside the matching trees. |
| Comparable workloads | Replay identical, seeded allocation and release sequences on Windows and Linux x86. Use both [sep27 heap sizes](../versions/02.09.27.09809/source/networking/network_configuration.cpp#L528-L531) of 64 KiB and 1 MiB. Include [search creation, cancellation and cleanup](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L374-L551), mixed block lifetimes, repeated session changes and fragmented heaps. |
| Benchmark results | Use the same compiler settings and machine for each pair of runs. Record repetitions, throughput, median and 99th-percentile allocation and release times, peak memory including bookkeeping outside the heap, largest free block, allocation failures and memory retained after teardown. |

**M0 decision.** Record the results and trade-offs on both targets. Select
Kirk's allocator if its licence and sep27 compatibility checks pass and the
measurements support adoption. Choose Step 8 only if it passes the same
checks and the evidence favours it or disqualifies Kirk's allocator. If neither qualifies,
keep the decision open and record the blocker. Link only the selected
implementation into the game. In M2, repeat the checks through real sep27
callers and confirm the results under full multiplayer load in M5.

### M0 Havok review

**Kirklandsig's [Havok decompilation](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/docs/DECOMPILING.md#havok)
is the planned native physics library.** Start the review
at `75c48a995`. Keep Bungie's [sep27 physics code](../versions/02.09.27.09809/source/physics)
as the game caller and verify its results against retail. The candidate
targets the retail executable. It shares [the build string](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/version_compatibility.cpp#L9)
and all 47 collision exclusion calls in order with sep27. These are useful
starting points. The retail match count alone cannot establish profile parity.

Record evidence and a result for each check before adopting any files.

1. **Provenance.** Trace each required source, header and generated input
   through its history. Review [upstream's disclosures](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/PROVENANCE.md#known-issues-under-review)
   about earlier naming sources and unresolved library classifications.
   Cross-check the [function inventory](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/config/functions.csv)
   against actual callers, including callbacks into the game. A `havok_`
   filename alone cannot establish ownership. Exclude proprietary SDK
   material and derivatives under the [project rules](../AGENTS.md#xbox-sdk-game-data-and-dependencies).
2. **Licensing.** Verify the [GPL-3.0-or-later grant and its limits](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LEGAL.md#licence-scope)
   for each file and dependency. Check third-party rights separately.
   Document how [GPLv3 section 13](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LICENSE#L552-L561)
   and [OpenH2's AGPLv3 section 13](../LICENSE#L540-L559) apply to the
   combination, including notices, attribution, distribution and remote
   access to corresponding source. Record the revision, checksum, purpose
   and licence of any approved subset. Keep vendored files unchanged.
3. **sep27 compatibility.** Check the required routines and initial data
   against sep27 callers, layouts and isolated tests. Compare observable
   behaviour with retail runs and flag missing startup data or unresolved
   differences. Begin with [world creation](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_creation.cpp#L130-L234),
   collision filters, solver settings and step order. Account for [physics
   startup data](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/README.md#physics-start-up)
   and any upstream changes specific to native builds. Check 32-bit layouts,
   alignment, calling conventions, virtual dispatch, floating-point state
   and object lifetime. Record differences and unverified paths explicitly.

#### Native Havok adapter

During M0, map each sep27 call, direct field access and callback to the
candidate implementation. Record missing operations and who owns each
object. If the review passes, implement one native adapter for both desktops
outside the matching trees. Keep the game-facing names and signatures.
Derive interfaces independently from game callers and verified behaviour.
Forward calls where layouts agree. Where they differ, translate values
explicitly and keep one authoritative copy of each body's simulation state.

- **World step.** Keep [havok_update](../versions/02.09.27.09809/source/physics/havok.cpp)
  responsible for timing and floating-point setup. Map `hkWorld::simulate`
  to [havok_world_simulate_step](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_step_sequence.cpp#L19-L26).
  The [upstream hkWorld declaration](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/include/havok_components.h#L210-L220)
  exposes only part of the world. Check the full layout before sharing storage.
  Verify that the tick duration and its reciprocal reach collision detection
  and island integration in order, once per step.
- **Rigid body.** Keep the fixed-body check in
  [set_rigid_body_linear_velocity](../versions/02.09.27.09809/source/physics/havok_component.cpp).
  For `hkRigidBody::setLinearVelocity`, check whether sep27 requests activation
  before updating a sleeping body's velocity. The [retail helper](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_body_motion_control.cpp#L5-L12)
  does this and is classified as game code. Verify the behaviour with fixed,
  sleeping and active bodies. Check object identity through [listener callbacks](../versions/02.09.27.09809/source/physics/havok_listeners.h)
  and release.

Close the review with a decision to proceed to M2 testing, reject the
candidate or record a blocker and the evidence needed to resolve it.
If any check fails or remains open, keep physics integration blocked.
Do not restore Step 8 physics or stub out simulation to reach the menu.
M2 must exercise the adapter through real sep27 callers on Windows and
Linux x86 before gameplay integration.

### First changes to review

1. **Review Step 8 in M0.** Compare the patch with its base and the current
   tree. Record the origin, licence and notices for each component, including
   the OpenCE-derived interfaces and FFmpeg build. Check headers and generated
   inputs against the [source rules](../CODINGSTANDARDS.md#references-and-source-provenance).
   Review each sep27 edit for necessity and isolation. Use
   `port/tools/check_xbox_path.py` for a preliminary preprocessing check,
   then [recompile and match the affected Xbox objects](#matching-dependencies-and-native-builds).
2. **Inventory and reference cases.** Compare `port/port.json` with the [object list](../config/halo2_xbox_02.09.27.09809_Sep_27_2004_profile/objects.json).
   All 788 sep27 source paths across seven groups exist at `0d162c3`.
   Use full paths to distinguish `shell/shell_xbox.cpp` (the entry point)
   from `shell/xbox/shell_xbox.cpp`. Account for each unit in the native
   build, including the native replacement for `memory/rockall_heap.cpp`
   selected in M0.
   Remove dependencies on Step 8 physics from shared headers, source lists,
   startup code and tests. Map the remaining game calls to the Havok review.
   Distinguish compile errors, missing definitions, external libraries and
   runtime data. Include calls through function pointers, virtual methods and
   direct hardware access. Record which paths need each dependency at boot,
   in a map, online and during shutdown. Record each gap's owner, evidence
   and smallest test.
3. **Extend the [Day 1 CI jobs](#branches-and-continuous-integration).**
   Retain Step 8's `port/build.py` driver,
   Clang/LLD and dependency builds in `port/tools/libraries.py`. Verify
   Windows PE32 and Linux ELF32 machine types, linked libraries and runtime
   startup on each OS. Keep the Xbox build generator unchanged. Document exact
   commands once verified. Run asset-free tests in CI and keep game runs local.
4. **Desktop device test.** Use the same SDL3 host in the test and game.
   Create a [Vulkan surface](https://wiki.libsdl.org/SDL3/SDL_Vulkan_CreateSurface),
   select a present-capable device, clear, present, resize and recover from
   minimisation. Exercise input and [audio output](https://wiki.libsdl.org/SDL3/SDL_OpenAudioDeviceStream)
   during focus changes and device removal. Report missing x86 runtime,
   SDL3, [Vulkan loader or driver](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderDriverInterface.md)
   separately. Run the probe inside the 32-bit process even on a 64-bit host.
5. **First engine tests.** Prove memory translation and timing, then exercise
   the quad, moving sound, controls and physics cases below independently.
   Keep test doubles in tests. Unsupported calls in the game must identify
   the operation and caller and leave that path marked incomplete.
   Extend `port/tools/check_startup.py` to verify a presented menu frame,
   audio output and a visible response to input. A Vulkan initialisation
   message and a loaded map cannot establish an interactive menu.

## Native port layout

Retain Step 8's `port/` layout for the approved components. Keep sep27 as
the single source for both desktops. Audit the Linux build's
generated copy under `build/port/linux/source` for layout and behaviour
changes. Make corrections in the generator or owning source.

| Path under `port/` | Responsibility |
| --- | --- |
| `build.py`, `port.json` | Native build and source selection |
| `include/`, `src/xbox/`, `src/rockall_heap.cpp` | Game-facing interfaces, Xbox services and the sep27 interface to the [selected network allocator](#m0-network-allocator-comparison) |
| `src/windows/`, `src/linux/` | OS-specific services and compatibility |
| `src/gpu/`, `src/xbox/d3d8_*.cpp` | SDL3 window, Direct3D state, NV2A translation and Vulkan presentation |
| `src/gpu/gpu_input.cpp`, `src/xbox/xapi_input.cpp`, `src/game_input.cpp` | SDL3 devices, controller state, mouse and keyboard actions |
| `src/xbox/dsound.cpp`, `src/audio/`, `src/media/` | DirectSound, shared MCPX mixer, SDL3 audio output and media decoding |
| `src/net/`, `src/xbox/xbox_net.cpp` | Transport and Xbox networking services |
| `src/online/` (proposed) | Translate sep27 online tasks to the Halo 2 API and deliver completions to the game |
| `src/havok_adapter/` (proposed) | OpenH2's [native Havok adapter](#native-havok-adapter) for Kirk's implementation |
| `tests/`, `tools/` | [Automated comparisons](#m0-automated-comparison-tools), isolated tests, build helpers, layout checks and startup diagnostics |

Keep approved third-party source separate from our adapters. If the M0
review clears Kirklandsig's implementation for vendoring, keep the pinned
source and notices under `third_party/havok/`. Reserve `external_libraries/`
for locally supplied matching dependencies.

## Engine and platform services

Retain the game code that decides what to draw, play and simulate. Implement
the services it calls. If direct hardware access requires a hook in sep27,
keep it minimal, mark it with a `port:` comment and exclude it from Xbox
compilation. Follow the [source and SDK rules](../AGENTS.md#xbox-sdk-game-data-and-dependencies).
Use public documentation, game callers and observations to establish contracts.
Keep proprietary SDKs out of native development and record dependency origins,
licences and versions before adoption.

Follow [main](../versions/02.09.27.09809/source/shell/shell_xbox.cpp) through
[shell_initialize](../versions/02.09.27.09809/source/shell/shell.cpp) and
[main_loop_body](../versions/02.09.27.09809/source/main/main.cpp). Preserve
preinitialisation, memory stages, async work, preferences, fonts, tags, game
state, rasterizer, input and sound. Test failure after each acquisition and
release resources in the appropriate order. Trace the first bad value at
each boundary before changing a caller.

- **ABI and memory.** Check pointer and integer widths, wide characters,
  packing, alignment, class layout, virtual dispatch, calling conventions,
  exceptions and floating-point state on both compilers. The [physical memory
  map](../versions/02.09.27.09809/source/cache/physical_memory_map.cpp) uses
  `0x80061000` and a cached-address bit. A 32-bit pointer alone does not make
  this a valid host address. Prove bounded translation with allocation from
  both ends, aliasing, protection, stage rollback and reuse. Exercise the
  [RockAll heap](../versions/02.09.27.09809/source/memory/rockall_heap.cpp)
  contract under pressure. Measure address space used by game, driver and
  port allocations. Keep host handles outside stored game structures.
- **Storage.** Map original paths to [read-only game data](m2-file-reads.md) and isolated writable
  caches, profiles and saves. Check case handling, async completion, short
  reads, invalid offsets, shared resources and cancellation across map loads.
  Preserve [cache_file_header_verify](../versions/02.09.27.09809/source/cache/cache_files.cpp).
  Inventory executable data including the screen shader, fallback font,
  UI samples and DSP image. Step 8's `d3d8_draw.cpp` looks in `default.xbe`
  for the text and flat graphics program. Validate its format, bounds and
  inputs against the sep27 caller. Test the resulting text and graphics
  against retail output. Read required data locally from the player's image.
  Keep extracted files out of builds distributed to others.
- **Time and physics.** Preserve input sampling, simulation and network order,
  [game_time_update](../versions/02.09.27.09809/source/game/game_time.cpp),
  `main_render` and `sound_render`. Replay identical inputs at different
  presentation rates and compare tick counts and state. [havok_update](../versions/02.09.27.09809/source/physics/havok.cpp)
  calls an external world simulation using `game_tick_length` and explicit
  floating-point handling. Test the [native Havok adapter](#native-havok-adapter)
  against the M0 reference cases.
  Compare falling bodies, contacts, ray casts, constraints, vehicles and
  checkpoint restores tick by tick.
- **Media.** Trace [Bink playback](../versions/02.09.27.09809/source/bink/bink_playback.cpp)
  through video upload and sound routing. Verify decoding, pacing, channel
  mapping, synchronisation, skip, interruption and return to gameplay. Test
  engine-driven cinematics separately.

## NV2A graphics through Vulkan

Keep the game's pass selection and ordering. Trace both submission paths
through Step 8's Direct3D layer and Vulkan renderer.
[rasterizer_submit_indices](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_submit.cpp)
uses a Direct3D device draw. The [screen quad](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_dynavobgeom.cpp)
sets up its shaders and calls [rasterizer_dynamic_geometry_new](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_dynamic_geometry.cpp),
whose immediate path writes NV2A begin, inline vertex and end commands directly.
Both paths must see the same ordered device state.

1. Record state changes, resource references, push-buffer words and draws
   with a frame and draw index. Decode the methods the game uses, including
   [vertex attribute writes](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_pushbuffer.h).
   Validate lengths, indices, strides and primitive boundaries. Fail a test
   on an unknown method or truncated stream. Preserve state across calls.
2. Verify vertex declarations, constants, vertex programs, texture stages,
   [pixel combiners](../versions/02.09.27.09809/source/rasterizer/xbox/rasterizer_xbox_shader_submit_new.cpp)
   and final outputs. Check the generated GLSL and the [SPIR-V](https://docs.vulkan.org/spec/latest/chapters/shaders.html)
   produced by glslang.
   Test signed inputs, precision, saturation, alpha kill and changes to
   constants between draws. Verify quad expansion, winding, clipping and
   viewport transforms. Reuse pipelines only for equivalent state.
3. Map texture layouts, compressed and swizzled data, mips, filtering, render
   targets, tiling, depth/stencil, blending and resolves. Preserve resource
   aliasing, CPU writes and GPU completion before reuse. Test a render target
   sampled in the next pass and a resource released during a map change.
4. **First proof.** Draw an asymmetric test texture through
   `rasterizer_psuedo_dynamic_screen_quad_draw` and an equivalent indexed
   draw. Compare coverage, orientation, texel centres, colour and alpha
   against the reference. Change one constant between draws to catch stale
   state. Then exercise the real UI, opaque and transparent world passes,
   lighting, shadows and post-processing.

Compare intermediate targets where available and the final presented
sequence at Xbox resolution, aspect, gamma and cadence. Keep desktop scaling
outside game rendering. Find the first divergent draw before adjusting a
later pass. Never select a fix by map, shader name or texture identity.

## MCPX audio through SDL3

Preserve the Xbox sound manager, voice decisions and mix configuration.
Implement the DirectSound and MCPX behaviour consumed by the game in one
shared software mixer. SDL3 delivers the mixed PCM to the device. Capture
the mix before device conversion as well as the audible output.

**M0 audio checks.** In Step 8's `port/src/xbox/dsound.cpp`,
`DirectSoundUseLightHRTF4Channel` is empty and `GetSpeakerConfig` always
returns stereo. In `port/src/audio/mixer.cpp`, `mixer_voice_position` pans left
and right. In M0, trace sep27 voice settings and capture available emulated
retail output. Record which effects and channels can be observed. Keep verified
voice, packet, pitch and output handling. Replace the panner and approximate
effects in the shared mixer. Include chorus and supported surround modes
in the comparison. M1 PCM playback checks the device path only.

| Evidence in sep27 | Native requirement |
| --- | --- |
| [sound_render](../versions/02.09.27.09809/source/sound/sound_manager.cpp) updates listeners, channels and playback between scene boundaries. | Keep voice limits, priority, synchronised starts, completions and immediate versus deferred changes. Apply deferred state at the original commit point. |
| The sound manager and [looping sounds](../versions/02.09.27.09809/source/sound/looping_sound_manager.cpp) use `calculate_doppler_shift_cents` or a playback controller, then apply class and output factors. | Preserve the submitted pitch, sample-rate conversion and update threshold. Apply Doppler once. Test moving sources and listeners, first-person sounds and zero factors. |
| [platform_sound_initialize](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp) sets global Doppler and rolloff to zero and calls `DirectSoundUseLightHRTF4Channel`. The adjacent debug string mentions Full HRTF. | Follow the actual call. Measure the light four-channel HRTF response and speaker routing. Avoid duplicate distance attenuation. Preserve listener orientation, positional voices and the selected output configuration. |
| [platform_sound_xbox_initialize_effects](../versions/02.09.27.09809/source/sound/platform_sound_effects_xbox.cpp) loads `DSPImage`, identifies I3DL2 reverb and crosstalk, and accesses APU memory. | Reproduce effect state, mixbin routing, sends, headroom, filters, obstruction, occlusion, underwater changes and reverb tails. Model the memory the game observes inside the audio service. |

Establish how to reproduce the HRTF filters and DSP graph by M2. Compare
the implementation against independently supported responses. If an emulator
omits an effect, retain the MCPX requirement and flag the missing reference.
Trace differences to the voice or effect and evaluate more detailed DSP execution.
Keep missing coefficients, routing or effect behaviour visible as blockers.
Stereo panning, silent effects and a successful return from an empty service
cannot pass the audio checks.

Exercise Xbox ADPCM and the [WMA packet path](../versions/02.09.27.09809/source/sound/sound_dsound_xbox_packet_controller_wma.cpp)
through queuing, looping, starvation, pause, flush and completion. Keep the
audio callback free of blocking I/O. Retire queued data before releasing map
memory. Check restart and device changes for stale voices and lost events.

**First proof.** Move a test source past a stationary listener, reverse the
motion and rotate the listener. Compare pitch over time, per-channel impulse
responses, arrival times, levels and reverb decay. Repeat with Doppler disabled
by the game. Follow with in-game vehicle passes, weapons, dialogue, music,
environment transitions and multiple local listeners. Measure drift against
video and count underruns.

## Native input from startup to gameplay

[input_get_mouse_state](../versions/02.09.27.09809/source/input/input_xbox.cpp)
returns `NULL`. Both [UI event handling](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp)
and [player_control_get_controller_input](../versions/02.09.27.09809/source/game/player_control.cpp)
check for a gamepad. Handle device ownership, profile selection and UI input
as well as gameplay. A player with only a keyboard and mouse must never
need a connected controller.

Extend Step 8's SDL3 input path with per-player bindings and pointer support
in the menus. Test a physical controller on each desktop as well as replayed
input traces.

- **Controllers.** Feed [SDL3 gamepads](https://wiki.libsdl.org/SDL3/CategoryGamepad)
  through the original [input abstraction](../versions/02.09.27.09809/source/input/input_abstraction.cpp).
  Preserve four player slots, saved layouts, Black and White actions, analog
  thresholds, trigger ranges, dead zones, sensitivity, inversion, acceleration,
  aim assist and rumble. Document differences on digital-only buttons.
- **Mouse and keyboard.** Use [relative motion](https://wiki.libsdl.org/SDL3/SDL_SetWindowRelativeMouseMode)
  in gameplay. Consume each delta once without stick emulation. Evaluate
  the existing `aim_is_instantaneous` branch, which the Xbox controller path
  leaves false. Verify zoom, stun, vehicles and targeting downstream.
  Preserve gameplay rules. Review any proposed change to aim assistance
  separately. Map keyboard, mouse buttons and wheel to actions with press,
  hold and release timing. Keep desktop bindings and sensitivity per player
  outside the original profile layout.
- **Menus.** Support keyboard navigation, [text entry](https://wiki.libsdl.org/SDL3/SDL_StartTextInput),
  pointer hover, click, scroll, accept and back. Use rendered widget bounds
  for hit testing, including letterboxing and split-screen. Check prompts,
  focus and modal dialogs with each device.
- **First proof.** Replay a fixed mouse displacement at different frame rates,
  including frames with zero or multiple ticks. Compare resulting yaw and
  pitch. Replay controller inputs with retail data on both desktops and
  against emulated retail where supported. Test simultaneous dual
  wielding, tap versus hold, hotplug, alt-tab, capture release and mixed
  local play without stuck inputs, double actions or reassigned profiles.

## Multiplayer and Blam-Network

Verify offline, System Link and online sessions independently against the
[M0 inventory](#m0-networking-and-social-baseline). Include transport and
session security. Simulated responses can test error handling. Service
parity requires an authorised, functioning counterpart.

GuvenHuso reports a System Link match between two instances on one Windows
PC. Step 8's custom UDP transport is incompatible with Xbox peers. Keep that
test as a local regression case. Do not expose its unauthenticated transport
to the public internet. Require authenticated online peers and verify
session membership before accepting game traffic.

Check sep27 packet formats, admission rules, simulation ordering, authority
and limits against Shipping in the [parity audit](#m0-profile-vs-shipping-parity-audit).
Compare readers and writers, validate sender and bounds, and test
rejection of incompatible peers before play. Exercise both host directions
between Windows and Linux and test same-platform pairs. Test against an
emulated retail peer where supported. Record discovery, joining, play and
session completion separately. Label any untested interoperability.
Do not infer interoperability from LAN discovery or another port's protocol.

### Ranking and matchmaking parity

**Reproduce the retail client's decisions in OpenH2.** Keep the sep27
cases below as regression tests for the original routines. Where Shipping
differs, use the verified retail result for native and API acceptance.
Blam-Network supplies the playlist rules, player and clan records, session
directory and match arbitration. It must independently recalculate XP and ranks from validated
standings and the pre-match records. Keep Halo 2 scoring separate from
OpenH3's TrueSkill implementation.

Use identical inputs for the game and API checks. Record the rules in
force when the round starts, including both configuration versions. For
matchmaking, replay the same parties, candidate order, network measurements,
timing and random inputs. Compare each decision through to the final result.

| Check | Required result with sep27 defaults |
| --- | --- |
| [XP and levels](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1423-L1662) | Compare wins, losses and ties across all 2,500 pairings of internal skills 0–49. Check all 50 entry thresholds and both sides of every demotion midpoint. Skill 20 drops to 19 at 7,750 XP and stays 20 at 7,751 XP. |
| Player and clan standings | Preserve eligible opponents, team placement, signed integer averaging, multipliers and XP limits. Four eligible free-for-all players starting at skill 20 and 8,000 XP with distinct finishes earn +100, +33, −33 and −100 XP in order. Score clan matches by opposing clan. |
| [Party adjustment](../versions/02.09.27.09809/source/networking/session/network_session.cpp#L983-L1024) | Test the adjustment routine with skills 0 and 20. The lower skill becomes 14 in hopper 1 and remains 0 in hopper 0. Verify actual playlist admission separately, including guests and large parties. |
| [Session search](../versions/02.09.27.09809/source/networking/online/online_session_xbox.cpp#L23-L111) | Test the playlist, average skill, optional bounds and party size. Return up to 50 candidates. Compare filtering and ordering with more than 50 eligible sessions. Check [search expansion](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L719-L736) in ranked and unranked play. |
| Match assembly | Preserve the game's [candidate scoring](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L776-L851), [team balancing](../versions/02.09.27.09809/source/networking/network_team_picker.cpp#L798-L832) and [weighted map and variant selection](../versions/02.09.27.09809/source/game/multiplayer_game_hopper.cpp#L327-L383). Compare skill, party fit, wait time, bandwidth, language and latency. |
| [Arbitration and persistence](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1006-L1228) | Register the round and roster. Reconcile reports, verify the game instance and apply each result once across retries and migration. Check first and subsequent writes, current and peak skill, XP, wins, completions, weekly and monthly boards, and the ranks shown after sign-in. |

### Halo 2 services in Blam-Network

Target a versioned Halo 2 service compatible with [Blam-Network/api](https://github.com/Blam-Network/api).
The integration repository is undecided. Keep the service address and API
version configurable in the client adapter. Develop local tests without
assuming write access to the upstream repository or an OpenH3 fork.
Use the [OpenH3 reference at `760aaf85`](https://github.com/Blam-Network/api/tree/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live)
for design review. Its [module](https://github.com/Blam-Network/api/blob/f02f28dd5a44b692cf20581ef16db564976f564d/src/ares_live/ares_live.module.ts)
was present on `feature/ares-live-signalling` at `f02f28dd`. The same path
was absent from [main at `c2ac57c5`](https://github.com/Blam-Network/api/tree/c2ac57c5e4ad4be785f5897f69fca0447bc89bcd/src).
Before live integration, confirm the authorised repository, revision,
service owner, staging endpoint and test accounts. Record which local
assumptions differ from the deployed service and repeat affected checks.

Evaluate the existing [session lifecycle](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/sessions/session.controller.ts),
[peer signalling](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/websockets/websockets-server.ts),
[cleanup](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/sessions/session-cleanup.service.ts)
and [stats processing](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/statistics/stats.service.ts).
Trace Halo 2 formats and rules from sep27 to the retail client. Label
unverified server behaviour explicitly.
Keep each title's sessions, permissions, leaderboards and storage isolated.
Test existing Blam-Network clients after changes to shared services.

**Client.** Keep the original menus and [online tasks](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp).
Translate each operation in `port/src/online/`. Record its caller, owning
user or session, API operation, response, timeout, cancellation and error
shown to the player. Complete tasks in the game's update order. Discard late
responses after sign-out, profile changes or session teardown.

**Service.** Blam-Network owns online identity, social state, access checks,
session discovery and persistent results. Map each signed-in user and permitted
guest to the correct local controller and game identifier. Reuse common
account services where available. Test the following through the game UI
against a deployed API with separate accounts and machines.

| Area | Required checks |
| --- | --- |
| Accounts and privacy | Sign in and out, switch accounts, handle guests, expired sessions, restrictions, appear-offline status and notifications. Prevent another local user from inheriting access or messages. |
| [Friends and recent players](../versions/02.09.27.09809/source/interface/screens/screen_online_y_menu.cpp) | Find by name, request, accept, decline, remove, inspect presence, join a permitted game and find a recent opponent. Check both users' views after reconnecting. |
| Parties and invitations | Create a party, change privacy, invite, revoke, decline, accept, delegate leadership, leave and regroup. Verify capacity, guest eligibility and host changes across matches. |
| [Clans](../versions/02.09.27.09809/source/networking/online/online_clan_xbox.cpp) | Create, recruit, accept, change privileges, remove, leave and disband. Verify roster visibility, restricted actions, clan games and results. |
| [Messages](../versions/02.09.27.09809/source/networking/online/online_messaging_xbox.cpp) and feedback | Deliver notifications, record and play voice attachments, read and delete messages, verify text checks and follow a player report through moderation. |
| [Live voice](../versions/02.09.27.09809/source/networking/online/voice_observer.h) | Verify lobby, team and proximity audibility, voice masking, headset and speaker routing, per-user mute lists and reconnects. Confirm who cannot hear each transmission. |
| [Matchmaking](../versions/02.09.27.09809/source/networking/online/title_specific_matchmaking.cpp) | Exercise [Quickmatch and Optimatch](../versions/02.09.27.09809/source/interface/screens/screen_xbox_live_main_menu.cpp) with [ranked and unranked free-for-all, team and clan playlists](../versions/02.09.27.09809/source/game/multiplayer_game_hopper.h). Check skill range, squad size, team balance, waiting, cancellation and failed joins. |
| [Results](../versions/02.09.27.09809/source/networking/online/online_statistics_xbox.cpp) and [leaderboards](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp) | Register the round, reconcile player and team reports, handle conflicting results, disconnects and retries. Count a match once. Verify ranks and clan standings persist and unranked games leave ranked results intact. |
| [Storage](../versions/02.09.27.09809/source/networking/online/online_storage_xbox.cpp) and [content](../versions/02.09.27.09809/source/networking/online/online_content_download_xbox.cpp) | Test messages of the day, playlist refresh, service configuration, content availability, authorised downloads, version checks and interrupted updates. Keep proprietary data out of public packages. |

**Transport.** Preserve the game's simulation and host authority. Use
Blam-Network for online session membership, signalling and voice permissions.
Test gameplay and voice traffic separately across real networks, including
restricted NAT, relay fallback where needed, packet loss and host migration.
Verify that players who leave lose access. Keep System Link independent
of Blam-Network. A successful API response alone cannot prove gameplay,
voice delivery or Xbox peer compatibility.

## Parity review

Create a case for every stock mode, map, setting and service in the retail
inventory. Link the [Profile vs Shipping findings](#m0-profile-vs-shipping-parity-audit)
to the affected cases. The matrix gives the minimum checks for each area.
Track Windows and Linux separately, adding Android in M8. Mark each
platform and source combination untested, blocked, different or verified.
Record the first failing step and evidence needed to close every gap.

| Area | Evidence required |
| --- | --- |
| Startup, UI and storage | First run and restart, all front-end and pause flows, languages, fonts, subtitles, display modes, profile and variant persistence, storage selection, missing data, failed saves and recovery. |
| Campaign and simulation | Full solo and supported co-op runs. Exercise difficulties, AI, weapons, damage, animation, physics, scripts, cinematics, checkpoints, death, revert, mission transitions, credits and return to menu. Compare tick state and event order. |
| Local multiplayer | All maps, game types, options, player counts and team layouts. Verify joining, spawning, scoring, respawn, round transitions, results, rematches and profile ownership. |
| Graphics | Compare moving and still views of HUD, models, BSPs, lightmaps, dynamic lights, shadows, decals, particles, transparency, fog, water, camouflage, exposure and screen effects. Include each supported aspect and split-screen layout. |
| Sound and media | Compare stereo and supported surround modes, spatial cues, transitions, voice saturation, streamed playback, movies and lip sync. Test device loss, map reloads and long sessions. |
| Input | Complete menu and gameplay flows with each device alone and together. Verify bindings after restart, menu hit areas, timing, controller disconnect and reconnect, and independent split-screen input. |
| System Link | Verify host/client agreement through map changes, late joins where supported, departures, loss, reconnection and session teardown. Compare stock peer limits and outcomes. |
| Ranking and matchmaking | Verify the [audited client decisions](#ranking-and-matchmaking-parity) and repeat complete matches against Blam-Network. Record the first difference in search, team selection, placement, XP, rank or persistent state. |
| Online and voice | Pass every [Blam-Network service case](#halo-2-services-in-blam-network) with real accounts. Repeat with multiple local users, service interruption and recovery. |
| Reliability and timing | Repeat load, failure, unload, restart, focus and display changes. Track memory growth, stalls, input latency, audio drift, average and sustained frame rates, time below Xbox cadence and longest stretch below it. |

For each run record the sep27 source commit, native build, retail image
and executable identity, OS, CPU, GPU, driver, audio device, controller,
settings, map, mode, player count,
input sequence and comparison point. Keep captures local. Attach the
[automated reports](#m0-automated-comparison-tools) and identify which
conclusions rely on source, isolated runs, emulated retail, desktop runtime
tests or a deployed service. Record local service tests separately.

Compare exact values where deterministic. For captured pictures and audio,
repeat the reference run to establish capture variation, align frames and
samples, and document acceptance bounds before assessing the port. Inspect local
differences even when aggregate scores look good. A known discrepancy stays
open until explained and resolved.

## Public release decision

**Day 60 is the target for a release decision.** Ship only when all checks
pass. If a feature is missing, unverified or dependent on a simulated
service, keep the build internal and revise the forecast.

### M6 release rehearsal

Complete the following work on the stock builds before starting M7.
Finish packaging, installation and recovery tests, documentation, licensing,
service operations and the release procedure. Keep both builds internal.

Original Xbox hardware and historical playlist files are optional references.
Keep [local matching requirements](#matching-dependencies-and-native-builds)
separate from player prerequisites. Document what the available evidence
establishes for each feature. Disclose hardware-only
uncertainties such as exact MCPX filter response and physical console
interoperability. Never claim hardware verification from emulator results.
Missing functionality, insufficient evidence of required behaviour and
unexplained differences remain release blockers.

1. **Complete the inventory.** Trace every retail launch feature to a passing
   [parity case](#parity-review) on both desktops. Close every Profile vs
   Shipping finding with evidence of retail parity or an explanation of
   why the difference cannot affect behaviour. Require 1:1 ranking and
   matchmaking, every networking and social feature, and a verified result
   for each service decision identified in M0. Record the client, API,
   database migration, network configuration and playlist versions together.
2. **Rehearse a player session.** On clean installs, start offline, reach
   and restore a checkpoint, play split-screen, sign in, invite a friend across
   platforms, matchmake, use voice, finish, check results and play again.
   Repeat during service interruption and verify offline play and saves.
3. **Operate the service.** Set a launch concurrency target and test it
   with simultaneous parties and matches. Review account isolation, privacy,
   abuse reporting, moderation and rate limits. Assign incident owners and
   demonstrate monitoring, backup restoration and rollback without losing
   profiles or counting results twice.
4. **Verify distribution.** Install, upgrade and uninstall both x86 packages.
   Inspect both packages and updates for game files, including the XBE,
   extracted assets and populated map caches. Reject any that contain them.
   On a clean offline install, test missing and incompatible images, then
   select a valid player-supplied ISO and verify startup. Check that the ISO
   remains unchanged and saves survive upgrades. Verify licence notices,
   credits, corresponding source, setup instructions, support contacts and
   recovery steps. Exclude SDKs, service credentials and private test data.

**M6 sign-off.** Require evidence for every M0–M6 milestone on both desktops.
Any blocked, unverified or differing retail case keeps M7 closed, including
live services tested only with simulated responses. Record the approved
revision, settings, comparison inputs and results for regression testing.
Keep the original retail ISO as the behavioural authority.

### M7 essential desktop enhancements

**Complete the desktop builds.** Start only after
[M6 sign-off](#m6-release-rehearsal). Leave the original Xbox menus and
retail assets intact. Do not inject tags into the main menu.

**Implement MCC first, then Vista.** Each installation must supply
the full game independently on Windows and Linux x86. Test with the ISO
and the other installation absent, starting with empty caches. Inventory
the files each edition actually supplies. Record gaps in maps, shared
resources, UI, audio, cinematics and executable data. Any dependency on
another edition or on distributing missing game files blocks release.

Compare Vista with the verified MCC reader. Share decoding only where
the layouts, resource references and results agree on both editions.
Keep each format's reader and conversions separate from the Xbox path.
Keep sep27 game logic and the Xbox behavioural reference fixed. Isolate
caches by source and verify switching in both directions without stale
data. Repeat the M6 parity matrix for each source, including mixed-source
System Link and online sessions. Resolve every gap before proceeding.

**Finally, add the desktop options.**

| Area | Implement and verify on Windows and Linux x86 |
| --- | --- |
| Frame presentation | Add frame interpolation, configurable FPS caps and uncapped rendering. Keep simulation ticks, physics, audio and network timing unchanged. Check camera cuts, respawns, teleports and checkpoint restores. |
| Display | Support native widescreen and ultrawide beyond the original display modes. Check projection, culling, HUD, scopes, cinematics, split-screen views and menu hitboxes. |
| Controls | Add per-player controller, keyboard and mouse rebinding and mouse settings. Verify dual wielding, zoom, device changes, persistence and restoring defaults. Keep desktop settings separate from Xbox profiles. |
| Configuration | Expose the options through `config.toml`. If a launcher is included, use the same settings and validation and allow direct game startup. Verify missing and invalid settings recover safely. |

Test each option enabled and disabled, then in combination. Include the
settings documentation and any packaging changes in the same work.
Rebuild both packages and repeat the M6 rehearsal on the exact release
candidates with each of the three sources. Continue the Profile vs Shipping
audit and run all five automated comparisons for each source on both
packages. With enhancements off, rerun the
full parity matrix against the recorded M6 results and retail reference.
With enhancements on, verify the intended differences and unchanged
gameplay for identical inputs.
If a retail regression appears, pause enhancement work, restore parity
and repeat the affected checks before continuing.

### M8 Android ARM64

**Start only after M7 passes on both desktops.** This is the last
milestone before public release. Keep the Windows and Linux x86 jobs
running. Add Android `arm64-v8a` builds and asset-free checks to CI in
M8. Verify the packaged native libraries are AArch64 ELF64 and test the
actual package on physical ARM64 devices.

**32-bit guest, 64-bit host.** Preserve the Xbox guest ABI in memory as
well as on disk. Guest pointers and address-sized fields remain four
bytes. Native Android pointers are eight bytes. Resolve guest addresses
through the owning memory or handle service. Never truncate a host pointer
or store it in guest state. Test null and invalid references, bounds,
alignment, lifetimes and round trips with host memory above 4 GiB.

| Area | Required evidence |
| --- | --- |
| Engine and ABI | Keep sep27 and the Xbox reference. Check guest sizes, offsets and packing. Audit pointer casts, calling conventions and x86 assembly. Compare arithmetic, checksums, Havok and simulation ticks with the verified desktop runs. |
| Data and lifecycle | Select a player-supplied ISO or local MCC or Vista game data. Test each alone. Verify read-only access, permissions, cache isolation, saves, low storage, interrupted map copies, process death and restart. |
| Devices | Verify SDL3, Vulkan surface recreation, MCPX spatial audio and voice, input and split-screen. Test suspend, resume, focus, device changes, sustained performance and thermal throttling. |
| Multiplayer | Verify System Link, matchmaking, social features and voice with Android, Windows and Linux peers. Swap host roles and compare simulation and results before and after interruptions. |

Repeat the [parity review](#parity-review), all five comparisons and
the [release rehearsal](#m6-release-rehearsal) on the final packages.
Verify every combination of the three platforms and three game data
sources. Check for game files in each package and update. Record device
and OS coverage, failures and skipped tests. Any unverified combination
blocks publication.

### Publication

Publish the three packages verified in M8 unchanged once all checks pass. Any
further changes require fresh verification of the affected packages.

Report Xbox object matching, native compilation and linking, and observed
runtime behaviour separately. Full Phase 1 sign-off requires a completed
[code review](#code-review-at-every-milestone) for M0 through M8, evidence
for every area on all three platforms and no unresolved parity gaps.
