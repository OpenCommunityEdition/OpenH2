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

## TU Debug evidence still needed

Use the retail ISO for input data. Collect expected behaviour from the
[TU Debug executable](phase-1.md#establish-the-reference). Record both
identities separately. Keep 2004 replays for code verification only.

Local checks include [TU startup and tag reads](m0-retail.md#observed-on-windows).
The earlier [admission](m0-retail.md#build-and-admission-results) and
[matchmaking](m0-network-services.md#client-cases) comparisons cover 2004 code.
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
