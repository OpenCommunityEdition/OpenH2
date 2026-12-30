# M1 read-only DVD and offline startup

The [standalone host](m1-desktop-host.md#build-and-run) starts offline with
four empty controller slots. No account, service URL or network request is
needed. An explicit image must pass validation. Omitting the image keeps
the existing device test available. The window still shows a colour field.
Loading the game and drawing the menu remain separate work.

## Run locally

Use your own unmodified image. Keep it outside the checkout or in the ignored
local retail folder. The host never extracts files or executes the XBE.

| Arguments | Result |
| --- | --- |
| `--check-disc PATH` | Check the disc and local identities twice, with a shutdown between runs. No window, Vulkan or audio device required. |
| `--image PATH` | Validate the disc, then open the interactive window. Escape exits. |
| `--test --image PATH` | Repeat validation with the hidden Vulkan, audio and input checks. |
| `--devices --image PATH` | Repeat without Vulkan. Use SDL dummy video and audio drivers for unattended runs. |

```powershell
.\build\port\windows\desktop_host.exe --check-disc "C:\Games\Halo 2.iso"
python port/tests/check_offline.py build/port/windows/desktop_host.exe
```

```sh
./build/port/linux/desktop_host --check-disc "/games/Halo 2.iso"
python3 port/tests/check_offline.py build/port/linux/desktop_host
```

The Windows x86 run on the [M0 reference](m0-retail.md) reported 81 files,
30 caches and 71 active shared references on each pass. Startup reports
structural compatibility only. Use the M0 inventory to verify disc identity.
A missing path, failed read or incompatible cache exits with status 1.
Invalid arguments exit with status 2.

## Reading order

1. [start_offline](../port/tests/desktop_host.cpp) opens the requested
   image before starting devices. The outer loop closes the DVD and
   shuts down SDL on failure, exit and restart. Local users last one run.
2. [dvd_open and dvd_read](../port/src/files/dvd.cpp) use one read-only
   SDL stream and 64-bit positions. The [inventory](../port/tools/retail_inventory.py)
   supplies the XDVDFS layout and bounds for a game partition or a full
   DVD. Directory links count four-byte words. The reader bounds directory
   size, traversal and file extents, rejecting cycles and overlapping data.
   A file entry is valid only while that image is open.
3. Case and slash direction can vary in an absolute Xbox DVD path such as
   `d:/Maps/MainMenu.map`. Only indexed ASCII paths resolve. A missing
   entry never falls through to a host path. Keep writable drives separate
   as in [TU map path selection](../versions/02.09.27.09809_TU1.5/source/cache/cache_files_windows.cpp#L1782-L1853).
4. [retail_verify](../port/src/cache/retail.cpp) checks the XBE certificate
   range and title ID, then checks [TU cache fields](../versions/02.09.27.09809_TU1.5/source/cache/cache_files.h#L53-L91)
   including the build, version, size, scenario, tag range, signatures
   and active shared creation dates. Keep the original
   [TU header checks](m0-retail.md#observed-on-windows) in the load path.
   The [TU worker tests](m2-file-reads.md#tu-worker-order-and-shutdown)
   cover cancellation, cache slots and [profile I/O](m2-integration.md#tu-profile-io-on-disk)
   in isolation. Repeat during gameplay and checkpoint recovery.

## Local identity

These sep27 cases verify the [local user table](../port/src/online/local_users.cpp)
with synthetic accounts. Confirm each case through TU Debug before integration. No code here grants
privileges or authenticates with Blam-Network.

| Event | Expected state |
| --- | --- |
| [Select a profile](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L645-L675) | Take the [first available local user](../versions/02.09.27.09809/source/networking/logic/network_session_interface.cpp#L849-L869). Controller 3 can be user 0. The [12-byte identifier](../versions/02.09.27.09809/source/networking/online/online.h#L65-L108) keeps controller 3 in the low bits, six machine bytes above bit 15 and flags 0xBAD00000. Changing the profile on that controller preserves the identifier. |
| [Bind an account](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L986-L1005) | Replace the session identifier with the account XUID. Only a signed-in owner can sponsor guests. Use the [first available guest number](../versions/02.09.27.09809/source/interface/screens/screen_gamertag_select.cpp#L290-L310) from 1 to 3, preserving the other flags. |
| [Sign out](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L2079-L2105) | Release the local slot. An owner also releases [its own guests](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L1204-L1227). |
| [Lose the service](../versions/02.09.27.09809/source/networking/online/online_account_xbox.cpp#L411-L430) | [Clear the online account](../versions/02.09.27.09809/source/interface/user_interface_controller.cpp#L2107-L2124). Retain local profiles and session identifiers. Never infer online access from a retained identifier. |

The standalone host supplies a temporary six-byte value per interactive
run until transport owns it. [Native tests](../port/tests/offline.cpp)
use fixed bytes to verify the layout. There is no persistent machine
identity, profile UI, online sign-in or automatic player creation.

## Coverage

- [The offline checks](../port/tests/check_offline.py) compile the local
  user module with an isolated sep27 identifier routine. Keep the build
  compiler and the pinned SDL headers available. The optional local
  [Shipping comparison](m1-review.md#reproduce-the-review) uses Unicorn.
- Synthetic images exercise both desktop
  builds without retail data. They include Unicode host paths, missing and
  truncated images, invalid directories, malformed headers, failure after
  disc validation, restart and byte preservation. Linux also moves a cache
  beyond 4 GiB in a sparse full-disc fixture.
- [Local service tests](../port/tests/test_network_services.py) use the
  [sep27 hopper probe](../port/tests/sep27_matchmaking.py) to distinguish
  player and clan boards. They discard pending requests on disconnect
  and check a replacement account cannot inherit results. These fixture
  records do not establish server behaviour. Repeat the
  [retail scoring checks](m0-network-services.md) locally.
- Real-disc testing is Windows-only so far. The disc and identity tests do
  not cover a running Xbox session, mixed-platform play or live services.
