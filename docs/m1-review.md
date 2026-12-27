# M1 code review and parity audit

**Historical M1 review.** The September checks here verify earlier code.
Use [TU Debug](phase-1.md#establish-the-reference) for all game behaviour. The desktop host can start offline, check the disc,
exercise its devices and restart. The game has yet to boot on this branch.
Keep the Day 25 menu and Day 60 release targets provisional. Two host PRs
established the desktop boundary. They supply no measured rate for closing
game symbols, bringing up Havok or reproducing MCPX effects.

## Review scope

Self-review of the [combined M1 changes](https://github.com/OpenCommunityEdition/OpenH2/compare/860e44a...168d1d1)
through PRs #11 and #12, plus the corrections below. Both jobs passed on
[the merged host](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51882444560)
and [offline startup](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/51883906793).
Check the review PR's own run for the new cases.

- **Xbox matching.** No changes under `versions/`, `config/` or root
  `tools/`. Original development inputs remain unavailable for fresh
  object checks or `ninja progress`. The isolated sep27 probes do not
  establish object matching.
- **Native builds.** The [driver](../port/build.py) checks the executable
  and SDL library as PE32 or ELF32. The [workflow](../.github/workflows/port.yml)
  builds the same host modules on both desktops. GuvenHuso's
  [Step 8 design and dependency record](m1-desktop-host.md#dependency-record)
  remain separate from the private patch, its physics and any SDK.
- **Runtime.** Windows x86 used Clang 23.1.4, SDL 3.4.22, an RTX 5070 Ti,
  WASAPI and the [audited USA/Europe disc](m0-retail.md#disc-inventory).
  Hosted Linux uses dummy audio and X11 with Xvfb and Mesa software Vulkan.
  Hosted Windows uses dummy devices. Retail comparisons use Unicorn 2.1.4
  locally on Windows. No original console, full-system emulator session,
  deployed service or second player machine was available.

## Findings and corrections

| Reproduction on the merged host | First difference and fix | Regression check |
| --- | --- | --- |
| Hold South, lose focus, change the left stick from 12345 to −15000, then regain focus. | [Input](../port/src/gpu/gpu_input.cpp) cleared both values on loss and only set the focus flag on return. Read the attached gamepad state on connection and focus gain. | The virtual pad is neutral while unfocused, then reports the held button and current axis. A replacement in that slot ignores a late event from the old ID. Mouse deltas remain single-use. |
| Remove the active logical playback device while four blocks are queued on a paused stream. | [The window loop](../port/src/gpu/gpu_window.cpp) sent the event to input and retained the stream. [Audio output](../port/src/audio/audio_output.cpp) now owns removal and reopening. | A fifth block is refused. Recording events leave playback alone. Removal closes the stream and rejects writes. Addition restores stereo playback. A stale removal cannot close the replacement. |

Both failures reproduced before the fixes. The [test host](../port/tests/desktop_host.cpp)
now checks each recovery twice per process. Ten additional Windows dummy
runs completed 20 starts. Invalid video, audio and Vulkan overrides each
reported an error and exited with status 1. These tests inject device
events. Physical unplugging and default-output migration still need a
real device test.

The review traced input, postmix callback ownership, Vulkan submission and
presentation, DVD bounds and teardown, account lifetime, build inputs,
tests and documentation. The new pad reads run on events, outside the
per-frame path. Device enumeration runs on playback changes. The PCM
comparison uses the existing M0 tool. No gameplay performance conclusion
can be drawn from the clear screen.

## Parity audit

| Area | Evidence and result | Remaining check and owner |
| --- | --- | --- |
| Disc and startup | [DVD reader](../port/src/files/dvd.cpp) and [header checks](../port/src/cache/retail.cpp) found 81 files, 30 caches and 71 active references twice. Ten cache headers start above 4 GiB. Both desktop jobs use synthetic images, including a sparse high-offset case on Linux. | Storage owns actual [sep27 header verification](../versions/02.09.27.09809/source/cache/cache_files.cpp#L193-L269), short reads, cancellation, shared map changes and isolated writes in M2. Real-disc Linux testing remains open. |
| Presentation and input | The [host loop](m1-desktop-host.md#implementation-and-ownership) clears, presents, resizes from 640×480 to 800×600 and restarts. The device test exercises keys, relative motion and gamepad focus recovery. | Graphics and input own hardware minimise/restore, independent physical controllers, mouse capture and the first textured quad through [real callers](m0-retail.md#initial-parity-matrix). No NV2A frame or menu response comparison yet. |
| Audio | The test sends a 48 kHz stereo pulse. The [PCM comparator](../port/tools/compare.py) checks four 64-frame dummy postmix windows, each aligned at first signal. Expected signed samples are 60 frames of (655, −328) then four silent frames. WASAPI checks the stereo relationship. | Sound owns audible output, latency, device changes and [MCPX routing](m0-mcpx.md). Measure arrival from a game event, light four-channel HRTF, Doppler once and reverb. The host window excludes leading silence and cannot establish those effects. |
| Offline profiles | [Native, sep27 and Shipping](#offline-identifier-evidence) agreed on all 4,096 identifier cases. [Account and guest tests](m1-offline-startup.md#local-identity) exercise slot reuse, two sponsors, sign-out and service loss. Offline startup needs no Blam-Network endpoint. | Interface and transport own persistent identity, real profile selection and task cleanup. Verify the guest and service-loss fixtures against TU Debug. |
| Admission | [Build replay](../port/tools/check_retail_build.py) keeps Profile type 3. Selecting the release enum in an isolated second probe reproduces Shipping type 4, protocol 2, build and minimum 9809. The four build strings and eight remote tuples match [retail](m0-retail.md#build-and-admission-results). | Networking owns the actual status writer and join gate. No packet layout, protocol or deployed client changed. Test both peer directions and separate discovery, admission and play. |
| Matchmaking and social | [Client replays](m0-network-services.md#client-cases) agree on seven hoppers, 7,500 XP deltas, 50 skill entries, 49 demotion midpoints and 36 session comparisons. [Local tests](../port/tests/test_network_services.py) distinguish player and clan records, discard pending work on disconnect and isolate the next account. | Networking owns real TU Debug task callbacks, search and party decisions on both desktops, plus two-machine LAN tests. Live ordering, voice and server scoring remain unverified. |

### Offline identifier evidence

[Profile selection](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L645-L675)
uses the controller index, even when the first available user slot differs.
[The sep27 builder](../versions/02.09.27.09809/source/networking/online/online.h#L93-L108)
places six transport bytes above the low 16 bits and writes flags 0xBAD00000.
The audited Shipping calls at `0x18FB70` and `0x64644` target `0x14B410`.
This routine reads six bytes at `0x4CF7CC`, writes the 12-byte result
through ECX and pops the index argument on return.

[The replay](../port/tests/check_offline.py) links the actual local user
module into an x86 probe beside the isolated sep27 routine. It varies
256 machine inputs, four starting controllers and four slot assignments.
For each case the optional retail replay checks the return address,
stack cleanup and every output byte. The pinned executable check runs
before emulation. This settles the identifier calculation only.
The standalone host still supplies a temporary value until transport is integrated.

## Reproduce the review

Follow the [build instructions](m1-desktop-host.md#build-and-run) first.
Use `python3` on Linux. Replace `HOST` below with the executable path
shown by the build. The first group is asset-free.

```sh
python -m unittest discover -s port/tests
python port/tools/check_retail_build.py --profile-only
python port/tests/check_sep27_replay.py
python port/tests/check_offline.py HOST
```

The offline script requests dummy PCM with `OPENH2_TEST_POSTMIX` only
for its child processes. It removes synthetic images after the run.
Use [Unicorn and the local reference](m0-retail.md#build-and-admission-results)
for the remaining commands. Keep the ISO and its contents out of CI.

```sh
python port/tests/check_offline.py HOST --image "path/to/Halo 2.iso"
python port/tools/check_retail_build.py --image "path/to/Halo 2.iso"
python port/tests/check_retail_matchmaking.py --image "path/to/Halo 2.iso"
HOST --test --image "path/to/Halo 2.iso"
```

## M2 handoff

Use the [TU game inventory](m2-integration.md#reading-the-native-report). Trace
memory and file operations through the owning TU Debug callers. Keep
[allocator selection](m0-network-allocator.md#selection-checks) open until
both candidates meet the engine contract. The [Havok review](m0-havok.md)
still gates a world step on provenance, licence scope, initialisation data
and interface coverage. Keep the [five comparisons](m0-comparisons.md)
tied to real producers as each comes online. A passing device or fixture
test cannot clear those dependencies.
