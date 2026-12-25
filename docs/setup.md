# Setting up the SDKs

A complete build needs three things that are copyrighted and not in this repository. Files that do not use them build without
them. [external_libraries/README.md](../external_libraries/README.md) lists what goes where. Run `python bootstrap.py` after
adding one.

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

`bootstrap.py` tells you if the SDK is missing and rejects other versions. When it is there, its compiler is used. That
is the same compiler `bootstrap.py` downloads, but on Windows the download lacks `msvcr71.dll`, which the SDK has.

## Rockall

`memory/rockall_heap.cpp` needs the `heap`, `interface` and `library` folders of Microsoft's Rockall heap in
`external_libraries/rockall`.

## IDA

`tools/ida_import.py` names an IDA 9 database from the map:

```shell
idat -A -S"tools/ida_import.py" orig/<build>/halo2symbols.xbe
```

This takes several minutes. IDA is only for reading code; the build does not need it.
