# Setting up the SDKs

A complete build needs some things that are copyrighted and not in this repository. Files that do not use them build without
them. [external_libraries/README.md](../external_libraries/README.md) lists what goes where. Run `python bootstrap.py` after
adding one.

Bootstrap creates a link at `versions/<build>/external_libraries` to the shared SDK folder so the compiler sees the
original include paths. Git ignores that link, the SDKs and the generated `build/` directories. Only
[`external_libraries/README.md`](../external_libraries/README.md) is tracked in the shared folder.

## Havok

Halo 2 uses **Havok 2.3.0**: most of `physics/havok_*`, and every file that includes a Havok header. Put your copy of
the SDK for Xbox in `external_libraries/havok2`:

```
external_libraries/havok2/sdk/include/hkbase/config/hkConfigVersion.h
external_libraries/havok2/sdk/include/hkdynamics2/...
external_libraries/havok2/sdk/lib/xbox-net/...
```

`bootstrap.py` tells you if it is missing and rejects any other version. The folder is the one the original was
compiled with, so asserts in Havok's headers produce the original strings:

```c++
#include <hkdynamics2/world/hkWorld.h>
```

Bungie changed Havok in places. `physics/havok_math.h`, `havok_referenced_object.h`, `havok_material.h`,
`havok_shape_collection.h` and `havok_memory_interface.h` take the place of SDK headers for that, so include them before any
SDK header. Do not commit SDK files.

## Xbox SDK

Files that include Xbox headers (`xtl.h`, Direct3D, DirectSound, Xbox Live) need the **December 2003 Xbox SDK, version
5849**. Put the contents of its `XDK` folder in `external_libraries/xdk`:

```
external_libraries/xdk/xbox/include/XTL.h
external_libraries/xdk/xbox/bin/vc71/CL.Exe
external_libraries/xdk/xbox/lib/xapilibd.lib
```

The installer, `XDKSetup5849.exe`, does not have to be run. 7-Zip unpacks it:

```shell
7z x XDKSetup5849.exe -oxdk_unpack
```

then move `xdk_unpack/XDK` to `external_libraries/xdk`. A complaint about an unexpected end of the archive is harmless
if the installer had its signature removed. On Linux you may also get both an `xbox` and an `XBox` folder; the one with
`include` is the one that is needed.

`bootstrap.py` checks the version in `XTL.h`. For Visual C++ 7.1 it uses the SDK compiler when available, including
when only part of the SDK is installed. The downloaded compiler is the same version, but on Windows it lacks
`msvcr71.dll`, which the SDK has.

## Rockall

`memory/rockall_heap.cpp` needs the `heap`, `interface` and `library` folders of Microsoft's Rockall heap in
`external_libraries/rockall`. The `interface` folder must contain both `rockallbackend.hpp` and `rockallfrontend.hpp`.

## Xbox TU 1.5 Debug

Point `--orig` at the folder containing the March 20 2007 `halo2debug.xbe`. Other Debug builds use the same filename.
Bootstrap reads the [reconstructed map](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/map.txt) from the repository
and ignores any local `halo2debug.map`. The [configuration](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/config.json)
pins the SHA-256 of both files. No original linker map or IDA database is needed.

With the [Xbox SDK](#xbox-sdk), [Havok](#havok) and [Rockall](#rockall) installed, run:

```shell
python bootstrap.py --orig "path/to/Halo 2 (Debug 02.09.27.09809)"
ninja tu15_debug
python tools/progress.py --built tu15_debug --verify
```

Bootstrap copies the XBE into `orig/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/`. Move a mismatched XBE aside before
importing a new one. If the map fails the check, restore `map.txt` from Git with its original CRLF line endings.
Keep the executable and the includes generated under `build/`, including the embedded font and dialog text, local.

See [matching TU 1.5](matching.md#tu-15-debug) for partial builds, data and exception checks. `ninja progress` covers
all configured programs. `ninja readme` replaces the progress tables with those results, so run it only with every
program available when updating the repository's tables.

## MFC and ATL

guerilla's own files need **MFC 7.0 and ATL 7.0**, sapien's need ATL 7.0. Both came with Visual Studio .NET 2002. Put the contents of its folder
`Vc7\atlmfc\include` (only the files, not the folders `l.*` and `res`) in `external_libraries/atlmfc/include`:

```
external_libraries/atlmfc/include/afxver_.h
external_libraries/atlmfc/include/afxwin.h
external_libraries/atlmfc/include/atlbase.h
```

`bootstrap.py` tells you if they are missing and rejects other versions: those of Visual Studio .NET 2003 (7.1) have other code in `CString`.
The editors of September 2004 use MFC and ATL 7.1. Those come with the compiler: there is nothing to do.

The compiler asks Windows' `ole32.dll` for help with `__interface` in these headers. On Linux, wibo has only half of what it needs, and
cl.exe ends without a message (code 127). `bootstrap.py` compiles `tools/ole32.c` and puts that DLL beside cl.exe. The same goes
for `advapi32.dll` (`tools/advapi32.c`), without which it cannot write a precompiled header (`/Yc`). For 7.1 that DLL
is in `build/precompiled`. If it cannot be made, `bootstrap.py` says so, and the files with such a header are compiled without it: a few functions do not match then.

## WTL

sapien's own files need **WTL 7.0** (build 2088, March 2002), a download of Microsoft's of that time. It is not open source: use your own copy and put the
files of its `include` folder in `external_libraries/wtl/include`:

```
external_libraries/wtl/include/atlapp.h
external_libraries/wtl/include/atlframe.h
```

`atlapp.h` has `#define _WTL_VER 0x0700`. WTL 7.5 is open source, but has other code, for example in `DDX_Float` and `CAppModule::GetMessageLoop`.

## IDA

`tools/ida_import.py` names an IDA 9 database of any of the executables from its map:

```shell
idat -A -S"tools/ida_import.py" orig/<build>/halo2symbols.xbe
```

This takes several minutes. IDA is only for reading code; the build does not need it.
For TU 1.5, import into a fresh database. The script applies the supplemental function starts and object assignments
to the reconstructed map and can replace existing names. Keep any annotated database separate.

## The prototype of May 2003

Copy `halo2symbols.xbe` and `halo2symbols.map` of build `02.05.03.1968` with
`python bootstrap.py --orig "path/to/the/prototype"`, or put them in `orig/halo2_xbox_02.05.03.1968_May_3_2003_symbols`. `bootstrap.py`
downloads the compiler, Visual C++ 7.0.

The Windows programs of that day are versions of their own: `tool.exe`, `guerilla.exe`, `blam.exe` and `sapien.exe`, each with its map
(`tooldebug.map` and so on). The same command copies those that are in the folder. See [windows_programs.md](windows_programs.md).

## The Windows programs of September 2004

`python bootstrap.py --orig "path/to/the/programs"` copies `blam.exe`, `tool.exe`, `sapien.exe` and `guerilla.exe` of build `02.09.27.09809`. They
have no maps: `config/<version>/map.txt` takes their place. See [windows_programs_2004.md](windows_programs_2004.md).
