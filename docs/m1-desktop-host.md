# M1 standalone desktop host

The host opens an SDL3 window, clears and presents Vulkan images, polls
input and queues PCM. The same process can close everything and start again.
It starts offline without a disc by default. The optional
[read-only DVD checks](m1-offline-startup.md) run before device startup.
The host loads no game objects, Xbox SDK, physics or online services.
See the [M0 handoff](m0-review.md#handoff).

## Build and run

Run from the repository root. Use Python 3, Git, CMake, Clang and LLD.
The first build downloads the pinned SDL3 and Vulkan-Headers sources.
Keep the checkouts under `build/port/source` clean. The driver rejects
modified checkouts and unexpected revisions.

### Windows x86

Use Visual Studio Build Tools with the C++ x86 toolset, MSBuild and Windows
SDK. Put LLVM and CMake on PATH. The local build used Visual Studio 2022,
Clang 23.1.4 and CMake 4.4.4.

```powershell
python port/build.py host
.\build\port\windows\desktop_host.exe --test
```

### Linux x86

Use the [Ubuntu 24.04 CI package list](../.github/workflows/port.yml).
The host needs 32-bit development and runtime libraries even on x86-64.
Use the first two commands on a desktop with Vulkan and stereo playback.
The final command tests X11 presentation with a virtual display and dummy
audio. CI uses Mesa software Vulkan.

```sh
python3 port/build.py host
./build/port/linux/desktop_host --test
SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy xvfb-run -a ./build/port/linux/desktop_host --test
```

### Modes

| Arguments | What to expect |
| --- | --- |
| None | A resizable colour field. Hold W to increase red, a mouse button for green or the first controller's south button for blue. Escape or close exits. These controls belong to the test only. |
| `--test` | Hidden window. Exercise failed startup, input, an audio marker, device reopen, presentation at two sizes, shutdown and a second run. Expect two pairs of presentation messages and a successful restart. |
| `--devices` | Same lifecycle and SDL checks without a Vulkan surface or presentation. In CI set `SDL_VIDEO_DRIVER=dummy` and `SDL_AUDIO_DRIVER=dummy` for this mode. |

The build verifies the executable and SDL runtime as i386 PE32 or ELF32.
Keep `SDL3.dll` or `libSDL3.so.0` beside the executable. Missing or wrong-ABI
libraries can stop the OS loader before the program runs. For a Vulkan
startup failure check the 32-bit loader, Vulkan 1.3 driver and presentation
support for the current window system. An unavailable playback device
fails startup. Use dummy audio only for an explicitly simulated run.

## Implementation and ownership

1. [Build driver](../port/build.py) and [source list](../port/port.json)
   link the host units with [the test entry point](../port/tests/desktop_host.cpp).
   GuvenHuso's [Step 8](m0-step8.md) supplied the layout, SDL3 and Vulkan
   design, library revisions, window defaults and PCM format. The host
   code here was written separately for this target. The private archive,
   replacement physics and game patches stay outside the build.
2. [Window](../port/src/gpu/gpu_window.cpp) owns SDL initialisation and
   shutdown on the main thread. A close request returns to the owner.
   Startup failure unwinds acquired resources before a retry. There are
   no detached window or silent playback threads.
3. [Input](../port/src/gpu/gpu_input.cpp) routes SDL instance IDs to four
   slots, clears held state on focus loss and consumes relative deltas
   once per update. On connection or focus return, read current gamepad
   buttons and axes. A held control may produce no new event.
   The [TU Debug loop](../versions/02.09.27.09809_TU1.5/source/main/main.cpp#L259-L263)
   polls before abstraction. Keep host handles on the desktop side when
   connecting that boundary. Game bindings and rumble are still open.
4. [Vulkan](../port/src/gpu/gpu_vulkan.cpp) loads through SDL, finds a
   graphics queue that can present to this surface and clears a swapchain
   image. One fence protects reuse of the command buffer and acquire
   semaphore. Presentation semaphores belong to individual images. Resize
   and out-of-date results request recreation. A skipped frame cannot
   satisfy the presentation check. This path does not translate NV2A draws.
5. [Audio](../port/src/audio/audio_output.cpp) accepts stereo float PCM at
   48 kHz in blocks of up to 480 frames. Queued input is limited to four
   blocks. [Window events](../port/src/gpu/gpu_window.cpp) notify the audio
   module when playback devices change. Leave migration to SDL when another
   physical device remains. If the logical device or the last output goes
   away, close the stream, log the loss and reject PCM until a playback
   device is added and successfully reopened. The [M1 tests](m1-review.md)
   check the stereo marker on both sides of simulated replacement.

## Dependency record

[Library preparation](../port/tools/libraries.py) checks these upstream
commits. Git tree IDs below identify their source contents. CMake builds
shared SDL3. Vulkan calls go through the platform loader. Preserve original
notices in the source trees and the licence copies beside the build.

| Input | Git tree | Purpose and notices |
| --- | --- | --- |
| [SDL 3.4.22](https://github.com/libsdl-org/SDL/tree/4efb4a0d95e8187a77f2574d197e6843e483c5bf) | `563158cb795464e6ec861066b208b479ffdf220e` | Window, Vulkan surface, input and audio. [zlib licence](https://github.com/libsdl-org/SDL/blob/4efb4a0d95e8187a77f2574d197e6843e483c5bf/LICENSE.txt). |
| [Vulkan-Headers 1.4.370](https://github.com/KhronosGroup/Vulkan-Headers/tree/ca4ece43971296ea761ab4d80425b2bdc142db71) | `6641a90e15db8d21633e584c53d1136c4eefb6e2` | Compile-time declarations. [Apache-2.0 and MIT notices](https://github.com/KhronosGroup/Vulkan-Headers/blob/ca4ece43971296ea761ab4d80425b2bdc142db71/LICENSE.md) as indicated by each file. |

## Evidence and open checks

| Target | Observed | Still needed |
| --- | --- | --- |
| Windows x86 | Local RTX 5070 Ti presented 640×480 and 800×600 twice. WASAPI and dummy audio produced the expected stereo marker. Missing video, audio and Vulkan libraries or drivers were exercised with invalid SDL overrides. | Manually confirm visible output, minimise and restore, audible output and real device removal. Hosted Windows uses dummy video and audio. |
| Linux x86 | Hosted Ubuntu ran the device test and presented both sizes twice through Xvfb and Mesa llvmpipe with dummy audio. | Repeat with a hardware Vulkan driver, desktop compositor, physical input and real playback. |

Both automated paths inject keyboard and mouse events and attach a virtual
gamepad. Repeat with physical devices, simultaneous players and focus changes.
Verify actual device loss and retry separately from injected events.
See the [offline startup cases](m1-offline-startup.md).
Keep the [MCPX requirements](m0-mcpx.md)
and [network service tests](m0-network-services.md) open for integration.
