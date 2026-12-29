# M0 comparison tools

[One runner](../port/tools/compare.py) compares two recorded traces. It aligns
their inputs, then reports the first different output. The
[synthetic cases](../port/tests/comparison_cases.py) test the comparisons.
The [isolated x86 replay](../port/tests/check_sep27_replay.py) adds sep27
scoring and random state. The [networking checks](m0-network-services.md)
also run selected sep27 routines. Those results verify September code only.
Use [TU Debug](m0-retail.md#r3--tu-behaviour-with-retail-data) for native parity.

## Run the checks

Use Python 3.9 or newer from the repository root. Use `python3` on Linux.
The first command needs only the standard library. The second needs Git and the
[desktop x86 toolchain](phase-1.md#run-the-x86-check-locally).

```sh
python -m unittest discover -s port/tests -p test_comparisons.py -v
python port/tests/check_sep27_replay.py
```

Both [CI jobs](../.github/workflows/port.yml) run these checks. The
[command tests](../port/tests/test_comparisons.py) run each tool twice on
equal traces, compare the two reports, check the deliberate difference
below, then omit a file. They also test malformed and incompatible traces.

To inspect individual results, generate a set of traces in a fresh directory.
Each comparison below deliberately exits with code 1. Run the commands
individually if your shell stops on an error.

```sh
python port/tests/comparison_cases.py build/m0-cases
python port/tools/compare.py build/m0-cases/rendering-reference.json build/m0-cases/rendering-changed.json --out build/m0-rendering
python port/tools/compare.py build/m0-cases/audio-reference.json build/m0-cases/audio-changed.json --out build/m0-audio
python port/tools/compare.py build/m0-cases/physics-reference.json build/m0-cases/physics-changed.json --out build/m0-physics
python port/tools/compare.py build/m0-cases/matchmaking-reference.json build/m0-cases/matchmaking-changed.json --out build/m0-matchmaking
python port/tools/compare.py build/m0-cases/simulation-reference.json build/m0-cases/simulation-changed.json --out build/m0-simulation
```

| Tool | Changed input to the comparator | First expected difference |
| --- | --- | --- |
| Rendering | Move a textured quad right by one pixel. | Tick 31, camera `player_0`, color target, eight pixels from (1, 1) to (4, 2). Open `difference.png` to see the changed pixels in white. |
| Audio | Swap left and right after the impulse marker. | Tick 14, left channel, samples 1–3 inclusive. The first value changes from 8000 to −4000. |
| Physics | Move a contact from step 9 to 10. | Tick 9, `contacts.count` falls from 1 to 0. |
| Matchmaking | Keep skill 20 at 7,750 XP. | Case tick 1, `skill_level` should be 19. The two neighbouring cases use 7,749 and 7,751 XP. |
| Simulation | Advance the random sequence one extra time. | Tick 1, `random_seed` changes from 378494188 to 2479403867. |

Replace `-changed.json` with `-same.json` for a passing case. Use a new
output directory each time. Keep private evidence and reports under
`orig/` or `build/`. Never upload retail captures to CI.

| Exit | Meaning |
| --- | --- |
| 0 · `pass` | The submitted outputs match exactly in the specified window. |
| 1 · `different` | Aligned inputs yielded different outputs. Inspect `difference` in `report.json`. |
| 2 · `blocked` | Evidence is absent, malformed or incompatible. Inspect `reason`. If the output directory already exists or cannot be created, the diagnostic goes to stderr and no report is written there. |

## Capture format

Start with the generated examples. Each JSON file covers one tool and a
short window, up to 64 MiB. Save the original inputs with each report.
Reports identify both traces by SHA-256, source revision and configuration.
Keep expected traces independent of the build being evaluated.

- Set `schema` to 1 and `tool` to the lowercase name in the example command.
  Identify the source commit or executable in `source_revision` and the
  capture environment in `configuration`. These may differ between runs.
- Use the same unsigned 32-bit `seed` and `settings` object on both sides.
  Record explicit units, rule versions and relevant capture settings.
- Use nonblank field names, stable IDs, camera, event and channel names
  and configuration versions. Blank identifiers block even identical traces.
- Supply a nonempty `records` array. Each record needs a nonnegative
  integer `tick` and a nonempty `inputs` object. Use one record per tick,
  or one per tick and `camera` for rendering. Replay the same inputs.
  Missing ticks, duplicate keys, non-finite values and mismatched inputs
  block comparison. Split repeated views or events into separate traces.
- The runner visits ticks numerically, then cameras by name. Ordered lists
  preserve delivery order. Encode stable object IDs as dictionary keys.
  Compare named numeric fields in the same units and JSON types. No
  tolerance or automatic time stretching is applied.

### Rendering and audio

The [media comparisons](../port/tools/compare_media.py) use decoded values.

**Rendering.** Provide a camera name, an optional ordered `draw_state` list,
a `targets` object keyed by target name and the `presented` surface.
Each surface has positive integer `width` and `height` and top-to-bottom
row-major `rgba` hex bytes, four per pixel. Supply the same surfaces and
draw coverage on both sides. The runner checks draw state, targets in name
order and presentation. A pixel difference produces a mask for the first
affected surface, including alpha-only changes. Bounds are inclusive.
A draw-only mismatch has no pixel mask.

**Audio.** Supply `sample_rate` in Hz, ordered `channels` and window length
`frames` in settings. Set `inputs.event` to the trigger name. Mark its frame
in each capture with `event_sample`. Store `samples` as rows of signed
16-bit PCM in channel order. The fixed window starts at the marker, so a
later sound arrival stays observable. Capture the full tail within it.
Every sample counts, including silence. The report gives the first
contiguous differing range on the first affected channel.

For isolated signals, measurements include first nonzero sample, peak,
RMS, pitch estimated from positive-going crossings and samples from arrival
to a 60 dB drop in remaining energy. Missing crossings or an unobserved
decay return null. Measure pitch on a steady tone and decay on an impulse
with trailing silence. These estimates cannot identify a source in a mix
or certify MCPX filters. Compare the complete impulse response as PCM.

### Physics, matchmaking and simulation

**Physics.** Set positive `step_seconds` and record world inputs per step.
Key `bodies` by stable ID. Supply a 12-number `transform` (three basis
vectors then position), three-component `linear_velocity` and
`angular_velocity`, and boolean `active`. Preserve ordered `contacts`,
`ray_casts` and `callbacks` lists with stable IDs.

**Matchmaking.** Pin `network_configuration` and `hopper_configuration`.
The fixtures use the [two local version IDs](m0-network-services.md#rules-and-provenance)
checked against the initialised x86 records. Changing either blocks comparison.
Inputs include ordered `candidates`, `party`, `time_msec`, `random_inputs`
and applicable scores and network observations. Compare one boolean
`admission` per candidate, a pair of `search_bounds`, ordered `teams`,
`game`, `experience` and `skill_level`. The probe runs the
[sep27 defaults](../versions/02.09.27.09809/source/networking/network_configuration.cpp#L271-L399)
and original [XP](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1486-L1527)
and [skill](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1631-L1662)
routines. It checks 2,500 skill pairs for each of win, tie and loss, 50 entry
thresholds and three positions around each of 49 demotion midpoints.
Only the skill result in the three example records comes from that probe.
Session search, placement, game selection and service responses are synthetic.

**Simulation.** Record `random_seed`, ordered `events`, and objects named
`players`, `objects`, `ai`, `scripts` and `checkpoint`. Only the reserved
fields `host_address` and `padding` are omitted from state. The x86 probe
advances the [sep27 seed](../versions/02.09.27.09809/source/math/random_math.h#L11-L36)
three times from 42. The [game tick](../versions/02.09.27.09809/source/game/game.cpp#L1749-L1786)
can consume a different number of draws depending on player actions.

## TU clock and campaign seed

Run `python port/build.py game --report-only` with the [desktop
toolchain](m2-integration.md#native-game-target). The [clock test](../port/tests/tu_time.cpp)
links the complete TU [frame clock](../versions/02.09.27.09809_TU1.5/source/main/main_time.cpp#L97-L342)
and [game clock](../versions/02.09.27.09809_TU1.5/source/game/game_time.cpp#L70-L314)
objects in a separate executable. It supplies the frame inputs, a private
clock allocation, game options, network availability and seed storage.
The [driver](../port/tools/native_game.py) isolates the
[campaign seed pulse](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L1770-L1807).
The [math initialiser](m2-integration.md#tu-math-precision) sets the precision before these tests.
The [desktop frame tests](m2-integration.md#desktop-frame-clock) run
separately from the seed cases. No test services enter the game link.

Run `python port/tests/check_tu_time.py` locally with [the pinned executable
and Unicorn](m0-retail.md#repeat-the-tu-checks). The [seed cases](../port/tests/check_tu_time.py)
use the original clock and random state routines. The harness supplies the
vblank rate, options, memory and network calls. Each run starts the simulation
seed at 42. Only the separate local seed uses simulated system time and `rand`.

| Supplied vblank rate | Simulation rate | Completed ticks across 13 frames |
| --- | --- | --- |
| 60 Hz | 30 Hz | 24 |
| 50 Hz | 25 Hz | 23 |
| Unavailable (0) | 30 Hz | 24 |

A quarter-second frame at 30 Hz normally stops at two ticks in these cases.
During a cinematic it runs seven and retains half a tick. Compare the exact
32-bit duration and fractional tick after every frame, including pause,
remote time adjustment and partial or complete discard. Discarding the only
tick of a 1/16-second frame at 30 Hz leaves 0.875 ticks for the next
frame and reports zero elapsed game time. Starting another map clears the
fraction.

The simulation comparator checks game time and the seed after every
completed tick. With one valid campaign player, positive yaw and zero pitch
consume four draws. Neutral angles consume eight. The cases also use both
ends of the player mask, an empty mask and multiplayer. Other simulation
fields are empty. The test does not run the whole [game tick](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L586-L661)
or establish agreement between live peers.

## TU checkpoint fallback

The [clock commands](#tu-clock-and-campaign-seed) also run the same
[19 decisions](../port/tests/check_tu_checkpoints.py) at 25 and 30 Hz.
[Saving](../versions/02.09.27.09809_TU1.5/source/main/main.cpp#L517-L522)
alternates two slots. When [game_lost](../versions/02.09.27.09809_TU1.5/source/game/game.cpp#L1249-L1258)
first records a loss, [game_state_prepare_for_revert](../versions/02.09.27.09809_TU1.5/source/saved_games/game_state.cpp#L326-L369)
counts losses less than eight seconds after saving. Five in a row select
the older checkpoint if available. A new save restores the fallback.

Save at ticks 100 and 200. Request reverts at 201 through 204, then at
exactly eight nominal seconds after the second save.

| Simulation | Fifth loss | TU Debug selection |
| --- | --- | --- |
| 25 Hz | Tick 400 | Count reaches five. Use the older slot once. |
| 30 Hz | Tick 440 | Count resets to zero. Keep the newer slot. |

The replay runs [real_math_reset_precision](../versions/02.09.27.09809_TU1.5/source/math/real_math.cpp#L152-L173).
TU compares the x87 product of ticks and the stored
[tick length](../versions/02.09.27.09809_TU1.5/source/game/game_time.cpp#L388-L402)
before rounding to a 32-bit float. At 25 Hz the product is about
7.99999982 seconds. Windows rounded it to 8 and kept the newer save.
Only this native comparison uses a double product. Other clock users
keep the original conversion.

The x86 test uses the TU save and revert functions with the compiled clock.
Both runs check callback order, slot, validity, save tick, count and both
complete header copies after each operation. The harness supplies the ticks
and observes file writes. Campaign data and the world state are never restored.

## TU frame and layer order

Run `python port/build.py game --report-only` on desktop x86. The
[frame test](../port/tests/tu_render.cpp) uses the original TU
[frame](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L186-L248),
[detail](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L849-L910)
and [geometry](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L786-L805)
functions in isolation. The full renderer still needs Xbox graphics
declarations. Run `python port/tests/check_tu_render.py` with the
[pinned TU executable and Unicorn](m0-retail.md#repeat-the-tu-checks)
for the [same cases](../port/tests/check_tu_render.py) and seven local scene calls.

Supply one through four player windows and a console window, then return
to one player. The test supplies the arrangement and records frame calls,
including the Havok memory handoff, visibility reset on a fresh frame,
texture camera selection, window occlusion, UI and postprocessing.
Capturing a texture camera skips the ordinary player view only when
`g_render_texture_camera_view` is also set. The console follows the players.

| Players | Maximum detail | Window scale | Object pixel scale | Shader and mip scale |
| --- | ---: | ---: | ---: | ---: |
| 1 | 4 | 1 | 1 | 0.85 |
| 2 or 3 | 3 | 0.5 | 0.8 | 0.3 |
| 4 | 2 | 0.25 | 0.7 | 0.25 |

The test calls the detail function separately from its
[window setup caller](../versions/02.09.27.09809_TU1.5/source/main/main_render.cpp#L179-L216). Only the single-player case enables
light shadows, environment maps, overlays, self-illumination bloom and
decorators. Returning to one player restores those settings.

For each of the [25 layers](../versions/02.09.27.09809_TU1.5/source/render/render_layers.h#L12-L40),
supply both outcomes of `render_layer_begin`. A successful begin requires
one draw and end. Rejection skips both. The debug view skips begin entirely.

Only the executable replay calls [render_scene](../versions/02.09.27.09809_TU1.5/source/render/render.cpp#L549-L748).
It uses the image defaults, no active unit and simulated renderers.
The normal scene requests fog, water alpha, transparency and bloom after
the opaque layers. Near depth omits fog, bloom and scene postprocessing.
The UI also omits water. Debug view submits visible primitives without
drawing a layer. Untextured, progress and suppression cases check reduced
or skipped submission. These checks stop above the device. Trace the
[indexed and immediate paths](m2-integration.md#nv2a-graphics-through-vulkan)
and compare pixels separately.

## TU Debug evidence still needed

Use the retail ISO for input data. Collect expected behaviour from the
[TU Debug executable](phase-1.md#establish-the-reference). Record both
identities separately. Keep 2004 replays for code verification only.

Local TU checks include [startup and tag reads](m0-retail.md#observed-on-windows),
[join decisions](m0-network-services.md#tu-debug-join-checks), [ranking and
playlists](m0-network-services.md#tu-debug-ranking-and-playlists), the
[clock and seed](#tu-clock-and-campaign-seed), [checkpoint fallback](#tu-checkpoint-fallback), [pitch and device calls](m0-mcpx.md#tu-debug-audio-decisions)
and [frame order](#tu-frame-and-layer-order).
The configured emulator, firmware and disk paths were unavailable locally.
No whole-system capture was made.

| Blocked observation | Owner and next test |
| --- | --- |
| Startup and exit | Platform. Use an isolated emulator profile and writable disk copy. Record revision and settings, then capture startup through clean shutdown. |
| Menu | Rendering, audio and input. Record a controller action, its tick, draw state where available, presentation and PCM. Match it with the native menu once available. |
| Gameplay | Physics and simulation. Replay a fixed input sequence and checkpoint, then compare contacts, callbacks and named tick state. |
| Network play | Networking. Capture real client decisions separately from service responses and repeat the [remaining ranking cases](phase-1.md#ranking-and-matchmaking-parity). |

Integrate the native producers in M1–M2 and repeat the
[parity matrix](phase-1.md#parity-review) when actual captures exist.
