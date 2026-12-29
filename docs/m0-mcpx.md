# M0 MCPX audio gap analysis

**Preserve the game's pitch decisions. Replace the spatial panner and
verify the effects graph before accepting any spatial audio.** Step 8
passed its isolated mixer checks on Windows x86. Front, rear and overhead
impulses produced identical stereo samples. The retail executable contains
an effects image that Step 8 never loads. These findings leave the
[Phase 1 audio requirements](phase-1.md#mcpx-audio-through-sdl3) open.

The earlier comparison covers sep27 Profile game calls, the local retail disc's
section table and GuvenHuso's [Step 8 snapshot](m0-step8.md). No original
hardware or runnable retail emulator was available for this pass. There
is no retail PCM, device capture or measured Xbox filter response yet.
The archive probe has only run on Windows. Both CI jobs use synthetic
captures to test the probe's validation and reporting.

## TU Debug audio decisions

Run `python port/build.py game --report-only` on desktop x86. The
[isolated test](../port/tests/tu_audio.cpp) uses TU listener and location
layouts, the original [matrix transform](../versions/02.09.27.09809_TU1.5/source/math/matrix_math.cpp#L546)
and [Doppler calculation](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp#L3367-L3383).
The [startup check](m2-integration.md#tu-sound-manager-startup) exercises channel setup.
The complete manager still needs platform sound services. Run
`python port/tests/check_tu_audio.py` locally with the [pinned TU
executable and Unicorn](m0-retail.md#repeat-the-tu-checks) to repeat
the [13 motion cases](../port/tests/check_tu_audio.py) and trace device setup.

Both paths supply one listener and compare pitch to an independent
radial velocity calculation within 0.001 cent to allow for floating-point
rounding. At ten world units per second the result depends on who moves.

| Moving object | Approaching | Receding |
| --- | ---: | ---: |
| Source | +162.603 cents | −148.633 cents |
| Listener | +148.633 cents | −162.603 cents |

Turning the listener by 90 degrees takes its forward motion across the
line to the source and removes the shift. Coincident positions also
give zero. The two limits give +2,400 and −3,600 cents.

In the local executable, [platform_sound_initialize](../versions/02.09.27.09809_TU1.5/source/sound/sound_dsound_xbox.cpp#L425-L494)
calls `DirectSoundUseLightHRTF4Channel` despite the following diagnostic
naming Full HRTF. Simulated device calls record 3.048 metres per world
unit and zero rolloff applied immediately, zero headroom on bins 0–31
and zero device Doppler deferred. Only surround with AC3 enables
supermix in the four cases. Each of the first five fallible device calls
reports an injected error and requests disposal. The other four runs
stop at a forced effects failure and also request disposal. The test
intercepts disposal before resource release.

The TU `DSPImage` section matches the [retail section](#spatial-routing-and-effects)
in size and SHA-256. Loading effects, committing a scene and producing
PCM remain open. Trace [ordinary](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp#L2314-L2324)
and [looping](../versions/02.09.27.09809_TU1.5/source/sound/looping_sound_manager.cpp#L1498-L1508)
sources next. Check the playback controller, class and output factors,
including zero, through [SetPitch](../versions/02.09.27.09809_TU1.5/source/sound/sound_dsound_xbox.cpp#L1581-L1612).
Require a single shift and compare the resulting samples.

## Reproduce the mixer result

From the repository root with Python, Clang, LLD and the Windows x86
toolchain on PATH, point the [probe](../port/tools/check_step8_audio.py)
at the local archive. The example assumes it is in the parent directory.

```sh
python port/tools/check_step8_audio.py ../OpenH2-native-port-step8-2026-12-25.zip
```

The probe checks the archive size and SHA-256 before reading any member.
It compiles only the mixer and its tests with the
[impulse driver](../port/tools/step8_mixer_probe.cpp) in a temporary
directory. It checks the executable architecture, runs `test_mixer`,
then starts a fresh process twice per direction. A successful exit means
repeatable, finite, non-silent captures and a distinct lateral control.
The JSON reports directional equality separately. No game, DirectSound
wrapper, SDL3 device or archive build script runs. Keep the ZIP local.

Windows PE32 i386, Clang 23.1.4, C++17, `-O2 -msse2` gave **9,662 check
evaluations and zero failures**. A mono 48 kHz signed PCM16 packet has
4,096 frames, with value 8,192 at frame 2,048 and silence elsewhere.
It feeds a positional submix with the four 3D front and back bins at
0 dB. Each output had exactly one nonzero stereo frame, at index 2,083.

| Mixer coordinates | Left | Right | Whole capture equal to front |
| --- | ---: | ---: | --- |
| Front (0, 0, 1) | 0.176776692 | 0.176776692 | Yes |
| Back (0, 0, −1) | 0.176776692 | 0.176776692 | Yes |
| Above (0, 1, 0) | 0.176776692 | 0.176776692 | Yes |
| Right (1, 0, 0) | 0.0293843206 | 0.248267114 | No |

The 35-frame offset describes this mixer path alone. The right-side control
shows that the position reaches the mixer. In `audio/mixer.cpp` lines
1343–1353, `mixer_voice_position` uses only the lateral coordinate divided
by distance for equal-power panning. The three centred inputs therefore
collapse to the same gains. Do not use these numbers as TU targets.

## Follow one sound from the game to the device

Archive paths below start at `port/src/`. Keep decisions about which
voices play, when they start and what pitch they request in TU Debug.
Implement Xbox service semantics in `xbox/dsound.cpp`, signal processing
in `audio/mixer.cpp` and device delivery in `audio/audio_output.cpp`.

Integrate in stages through [TU sound_render](../versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp#L508).
First verify voice limits, priority, packet completion and synchronised
starts. Next verify immediate and deferred changes at the original scene
commit, including listener selection and a single Doppler shift. Then
compare the spatial filters, speaker routing and DSP graph. Reuse one
mixer and repeat the earlier checks as each stage lands. Require every
stage for parity even when the emulator cannot supply a reference.

### Pitch and Doppler

The September and Step 8 comparisons below identify cases to repeat
through TU Debug. Only [TU behaviour](phase-1.md#mcpx-audio-through-sdl3)
can settle the native implementation.

1. [sound_render](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L504)
   updates listeners and channels within scene boundaries. Trace
   [ordinary](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L2294-L2304)
   and [looping](../versions/02.09.27.09809/source/sound/looping_sound_manager.cpp#L1460-L1464)
   sources separately. Record the chosen listener, playback controller,
   class and output factors.
2. [calculate_doppler_shift_cents](../versions/02.09.27.09809/source/sound/sound_manager.cpp#L3347-L3364)
   projects velocities along the source direction, clamps the ratio to
   0.125–4 and converts it to cents. [Pitch conversion](../versions/02.09.27.09809/source/sound/sound_dsound.h#L56-L59)
   adds 4,096 units per octave to the rate-specific base and clamps the
   result. The 22, 32 and 44 kHz bases are −4597, −2396 and −501.
   [SetPitch](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L1586-L1610)
   runs on force or an absolute change of at least 1.5 units.
3. Step 8 initialises pitch from the rate, then replaces it on
   `SetPitch` (`dsound.cpp` line 769 and `mixer.cpp` lines 1073 and 1299).
   Retain this candidate and check the resulting sample advance. Avoid
   applying the base, Doppler or distance loss twice. Check one-unit and
   two-unit changes, forced updates, coincident positions, first-person
   sources and zero factors. Compare pitch over time with source and
   listener moving independently in both directions.

[Profile initialisation](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L475-L494)
sets rolloff to zero immediately and Doppler to zero deferred. Both Step 8
setters return success without storing the values. The same applies to
distance factor and mixbin headroom. Test a nonzero headroom change and
restore it before comparing gain. The [original linker maps](m0-retail.md#directsound-initialisation)
confirm the same setters and apply flags in Shipping. Trace the destination
fields through the mixer and measure output. An audible pitch shift
alone cannot establish that the global settings work.

### Spatial routing and effects

| Game request | Step 8 evidence | First comparison |
| --- | --- | --- |
| Light four-channel HRTF and speaker configuration | The call at sep27 line 493 selects light HRTF despite the adjacent Full debug string. `dsound.cpp` lines 266 and 436 leave it empty and report stereo. The game cannot enter the surround plus AC3 supermix branch. `mixer.cpp` lines 601–613 zero the positional back sends and lines 971–974 fold to stereo. | Exercise supported speaker modes separately. Capture each bin before folding, rotate the listener and compare front, rear, elevation, channel order, gain, arrival time and the complete filter response. |
| [Scene commit](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L974), position, orientation and [I3DL2 source](../versions/02.09.27.09809/source/sound/sound_dsound_xbox.cpp#L2175) | `sound_place` projects the relative position on commit. Position and orientation setters ignore the apply flag. `SetI3DL2Source` changes the mixer immediately. | Change position, orientation and obstruction together. Sample before and after commit, repeat with immediate updates and two listeners. Verify a consistent state at the boundary. |
| [Effects image, I3DL2 and crosstalk](../versions/02.09.27.09809/source/sound/platform_sound_effects_xbox.cpp#L173-L211) | `xbox/xbox_system.cpp` lines 78–88 return a four-byte stand-in. `XAudioDownloadEffectsImage` constructs 15 records of 32 words in `dsound.cpp` lines 270–285. The patch skips APU scatter/gather protection. | Verify effect indices, state segments, routing, readback, protection and reset across unload and restart. Keep the game-visible state in the service and avoid host register access. |
| [Chorus and effect updates](../versions/02.09.27.09809/source/sound/platform_sound_effects_xbox.cpp#L374-L386) | `dsound.cpp` lines 288–320 handle distortion and two reverbs. Other requests can report success. Lines 408–425 store raw writes and log a nonzero effect once. No chorus processing follows. | Send nonzero front and back chorus separately. Compare dry and wet impulses, crosstalk, EQ, envelopes, obstruction, occlusion, underwater transitions and tails. Require an observable effect for each active send. |

The [local retail reference](m0-retail.md) contains `DSPImage` at file
offset `0x496000`, virtual address `0x57DD00`, **28,768 bytes**, SHA-256
`e54e4d29d02a3cdaba4be942d702b5e5b29f945d18215d99187603988fa34745`.
This identifies the section only. Its presence gives no measured HRTF
coefficients or proof of a particular response. The mixer's 32-frame
blocks, cubic resampling, triangle oscillator, eight-delay reverb and
distortion model need independent comparisons. By M2, evaluate whether
the measured graph needs more detailed DSP execution. Leave missing
coefficients, routing and unobservable effects explicitly open.

### Packet ownership and output

| Owner | Gap and test |
| --- | --- |
| Game and DirectSound | Preserve the [two queued sounds](../versions/02.09.27.09809/source/sound/sound_dsound_xbox_source.h#L21-L30) per source. Distinguish sounds, the stream's declared packet capacity and the mixer's eight packet slots. `Process` writes the completed size before queue acceptance and `FlushEx` ignores time. Fill the stream, reject one packet and trace size, status and exactly one callback for each accepted packet. Test re-entry, simultaneous starts, starvation, pause, timed flush, looping and unload with Xbox ADPCM and [WMA](../versions/02.09.27.09809/source/sound/sound_dsound_xbox_packet_controller_wma.cpp). |
| Shared mixer | The render path takes a mutex, can initialise reverb storage and appends completions to a vector. Bound storage and separate control updates from rendering. Check callback time, dropped events and underruns under load. Retire packets before freeing map data. |
| SDL3 host | `audio_output.cpp` requests float stereo at 48 kHz in 480-frame chunks. Optional WAV writes can seek and flush on the callback path. A detached silent thread can advance playback when device startup fails. Move capture I/O off the callback. Require explicit failure reporting, shutdown, join and successful retry after device loss. Verify both pre-device PCM and audible output. |

## Evidence still required

- **M1** — Run an x86 device test on Windows and Linux, verifying format,
  channel order, focus, unplug, reopen, shutdown and restart. A silent clock
  can exercise completions only. Measure film drift against video.
- **M2** — Capture a moving source, reversed pass and listener rotation,
  then repeat with Doppler disabled in the game. Record the reference
  build, emulator revision, speaker mode, event marker and observable
  channels. Use the [audio comparison](m0-comparisons.md#rendering-and-audio)
  with identical conversion, signed PCM16 windows and full tails. Keep
  the raw output and voice trace local. A missing emulator effect leaves
  the corresponding requirement open.
- **In game** — Repeat with vehicles, weapons, dialogue, music,
  changing rooms and split-screen listeners. Compare voice priority,
  timing, mixbin levels and each output channel before accepting parity.
