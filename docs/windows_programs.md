# The Windows programs of May 2003

The prototype of May 3 2003 came with Windows programs: `tool.exe`, the tag editor `guerilla.exe`, the level editor `sapien.exe` and the game,
`blam.exe`. All their source is in `versions/02.05.03.1968/source`, together with that of the Xbox game of the day. They link the same
library, `blamlibWin32Tag_Debug`, so a shared file belongs to all of them. The [README](../README.md#progress) has the present numbers.

| Version | Own files | Built with |
|---|---|---|
| `tool` | `tool/`, `toolbox/` | |
| `guerilla` | `guerilla/` | MFC 7.0, ATL 7.0 |
| `sapien` | `sapien/`, and four of `guerilla/` | WTL 7.0, ATL 7.0 |
| `blam` | none | |

## What is open

Nothing, as of December 26 2026: every function of `blam`, `guerilla`, `sapien` and `tool` is equal. In `guerilla.exe`, 20 functions are equal only
with code that was made up, because the linker had dropped the original's. It is marked with "Reconstructed" in the source;
[project.md](project.md#the-prototype-of-may-2003) lists it and what it is based on. If you find a better source for it, replace it.

In sapien, `custom_field_dialogs.cpp` has copies of `point_from_line3d` and `subtract_vectors3d` that nothing in the object calls. An `extern` prototype
makes cl write them; how the original asked for them is not known.

## Who works on what

Look here before you start, put your name behind what you take and push that first.

| Part | Taken by | Since |
|---|---|---|
| names of locals and members in the shared source, data in `symbols.txt` | bnunu | seen in the commits of December 25 2026 |

## Setting up

You need the files of the prototype of May 3 2003, build `02.05.03.1968`, in one folder: `guerilla.exe` and `guerilladebug.map`, `blam.exe`
and `blamdebug.map`, `sapien.exe` and `sapiendebug.map`. With `tool.exe`, `tooldebug.map`, `halo2symbols.xbe` and `halo2symbols.map` from there
you can also check that shared files keep matching **tool** and **may03**.

```shell
python -m pip install -r requirements.txt
python bootstrap.py --orig "path/to/the/prototype"
ninja guerilla    # or blam, sapien
```

Programs whose files are not in that folder are left out. The Havok SDK is needed for the files that use it: see [setup.md](setup.md). The
compiler is Visual C++ 7.0, which `bootstrap.py` downloads with its Windows and DirectX headers.

**MFC and ATL.** guerilla's own files need the headers of MFC 7.0 and ATL 7.0 (`Vc7\atlmfc\include` of Visual Studio .NET 2002). They are
Microsoft's: use your own copy, in `external_libraries/atlmfc/include`. See [setup.md](setup.md#mfc-and-atl). The headers of 7.1 are a different
version. sapien needs ATL 7.0, too, and WTL 7.0: see [setup.md](setup.md#wtl).

## Working on a file

Take one that does not match:

```shell
python tools/match.py -v guerilla memory/data.cpp                    # the functions of a file that do not match
python tools/match.py -v guerilla memory/data.cpp data_new           # how one differs
python tools/match.py -v guerilla -u guerilla/tag_view.cpp --asm x   # the original's code of functions with x in their name
python tools/name_statics.py -v guerilla guerilla/tag_view.cpp       # name its static variables in symbols.txt
```

Run `python bootstrap.py` after adding a file. `tools/ida_import.py` names an IDA database of any of the programs from its map. The
[matching guide](matching.md) explains how the compiler behaves; the notes on optimized code and on `tool.exe` apply here.

- **Look at tool first.** A function of `blamlib` that differs here but matches in **tool** usually differs in the name of a static variable or
  of a function the linker merged, not in its code.
- **Shared files belong to several programs.** After a change run `match.py` with `-v tool` and `-v may03` as well.
- **The maps list static functions**, but not static variables: those go into `config/<version>/symbols.txt`.
- **Functions that only one program has** are missing in the files of the others because their linkers dropped them. Add them to the shared
  file in the order of their addresses.

## What is not certain yet

- **Folders.** Paths come from the assertions, from tool and from the game. No assertion names the source file of most of the programs' own objects:
  `guerilla/` and `sapien/` are guesses for them, and so is `guerilla/` for the four files that both editors have (`structured_resource`,
  `structured_resource_windows`, `tag_information`, which an assertion confirms, and `tag_utilities`). Move them when you know better.
- **Flags** of the programs' own objects. guerilla's are known: `/GR /D_WINDOWS /D_MBCS /DNDEBUG` on top of those of tool, as `config.json`
  explains. `/D_WINDOWS` and the values of `WINVER`, `_WIN32_WINNT` and `_WIN32_IE` in `guerilla/stdafx.h` are guesses: nothing has shown them yet.
  Files whose first initializer is `_$E1` in the map, such as `tag_information`, do not include `stdafx.h`; `atlbase.h` takes the first number.
  sapien's are explained in its `config.json`: the same without `/D_MBCS`. Files in `sapien/` start with `#include "stdafx.h"`.
- **Other people's code.** `GridCtrl`, `GridCell*`, `InPlace*`, `TitleTip`, `PropTree*`, `CoolDialogBar` and `ProgressWnd` are published MFC classes that
  Bungie changed. Where the published source was found, the files come from it and keep its notice: see [project.md](project.md#third-party-code).
- **zlib**: guerilla and sapien contain zlib 1.1.3, compiled without string pooling (`/GF-`); its few changes are listed in
  [project.md](project.md#third-party-code). guerilla takes `adler32` from Direct3D (`d3dx8`), so only sapien has `adler32.c`.
- **Libraries** such as MFC, ATL, Direct3D and Havok are not split and need no work.
