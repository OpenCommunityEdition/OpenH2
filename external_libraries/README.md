# External libraries

Put your own copies of these SDKs and libraries here. They are copyrighted, so git ignores everything in this folder except this
file. Do not commit them.

| Folder | What goes in it | Needed for |
|---|---|---|
| `havok2/` | Havok 2.3.0 SDK for Xbox | files that use Havok physics |
| `rockall/` | the `heap`, `interface` and `library` folders of Microsoft's Rockall heap | `source/memory/rockall_heap.cpp` |
| `xdk/` | the `XDK` folder of the December 2003 Xbox SDK (5849) | files that include Xbox headers |

You have the right layout when these files exist:

```
external_libraries/havok2/sdk/include/hkbase/config/hkConfigVersion.h
external_libraries/rockall/interface/rockallbackend.hpp
external_libraries/xdk/xbox/include/XTL.h
```

All are optional: files that do not use them build without them. Run `python bootstrap.py` after adding one. It checks
the version and says what is missing. [docs/setup.md](../docs/setup.md) explains how to unpack the Xbox SDK.
