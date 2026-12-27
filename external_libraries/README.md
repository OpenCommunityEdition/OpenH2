# External libraries

Put your own copies of these SDKs and libraries here. They are copyrighted, so git ignores everything in this folder except this
file. Do not commit them.

| Folder | What goes in it | Needed for |
|---|---|---|
| `atlmfc/` | the `include` folder of MFC 7.0 and ATL 7.0, from Visual Studio .NET 2002 | the own files of `guerilla.exe` and `sapien.exe` |
| `havok2/` | Havok 2.3.0 SDK for Xbox | files that use Havok physics |
| `rockall/` | the `heap`, `interface` and `library` folders of Microsoft's Rockall heap | `source/memory/rockall_heap.cpp` |
| `wtl/` | the `include` folder of WTL 7.0 | the own files of `sapien.exe` |
| `xdk/` | the `XDK` folder of the December 2003 Xbox SDK (5849) | files that include Xbox headers |

You have the right layout when these files exist:

```
external_libraries/atlmfc/include/afxver_.h
external_libraries/havok2/sdk/include/hkbase/config/hkConfigVersion.h
external_libraries/rockall/interface/rockallbackend.hpp
external_libraries/rockall/interface/rockallfrontend.hpp
external_libraries/wtl/include/atlapp.h
external_libraries/xdk/xbox/include/XTL.h
```

All are optional: files that do not use them build without them. Run `python bootstrap.py` after adding one. It checks
the version and says what is missing. [docs/setup.md](../docs/setup.md) explains how to unpack the Xbox SDK.
