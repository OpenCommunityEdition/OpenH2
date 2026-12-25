# About the project

## Layout

| Path | Contents |
|---|---|
| `config/<build>/config.json` | the executable, libraries to split and compiler flags, with the evidence for them |
| `config/<build>/objects.json` | source path of every original object |
| `config/<build>/symbols.txt` | hand-made names for static variables |
| `config/<build>/symbol_mappings.json` | `{unit: {target symbol: our symbol}}`, for names that cannot match |
| `versions/02.09.15.09656/source` | decompiled source of Sep 15, the same for the symbols and the profile version |
| `versions/02.09.27.09809/source` | decompiled source of Sep 27 |
| `versions/<build>/external_libraries` | link to `external_libraries`, made by `bootstrap.py`, so that `__FILE__` in the Havok headers is the same as in the original |
| `external_libraries/havok2` | your copy of the Havok 2.3.0 SDK (ignored by git) |
| `external_libraries/xdk` | your copy of the Xbox SDK 5849 (ignored by git) |
| `tools/split.py` | reads the XBE and map, and drives [delink](https://github.com/HaydnTrigg/delink) |
| `tools/folded.py` | gives functions that the linker merged the same name on both sides |
| `tools/verify_split.py` | checks the split objects against the original bytes |
| `tools/ida_import.py` | names an IDA database |
| `build/<build>/target`, `obj` | original and compiled objects |

Source paths come from assert strings for 665 of the 800 objects. Another 76 were placed by matching file names in
later and earlier Halo source trees, so their folders are guesses. 36 are libtiff and zlib. The last 23 were placed by
their neighbours: the linker kept the objects in the order of the projects, which is mostly by folder. The least certain
of those are `main/level_definitions.cpp`, `test/web_functions.cpp` and `tag_files/windows_file_wrappers.cpp`.

Two objects are called `shell_xbox.obj`. The one with `main` belongs to the executable itself, together with `shell`, `stack_walk_windows`
and the editor stubs (`executable` in `config.json`). The other is in `blamlib`; its folder `shell/xbox` is a guess.

## Third-party code

Halo 2 contains two open source libraries, which are included in the source folders instead of being decompiled:

| Folder | Library | Source |
|---|---|---|
| `zlib` | zlib 1.1.4, with minizip's `zip.c` | [madler/zlib, tag v1.1.4](https://github.com/madler/zlib/tree/v1.1.4), with Bungie's changes |
| `libtiff` | libtiff by Sam Leffler, 1992 | [the Halo 1 decomp](https://github.com/punpckhdq/halo/tree/main/source/bitmaps/libtiff), modified |

In libtiff, the calls to Halo 1's `match_malloc`, `match_realloc` and `match_free` are changed back to the plain `malloc`,
`realloc` and `free` that Halo 2 uses. `tiffcompat.h` has a block that was added for Halo 1, marked `halo decomp add`.

Bungie changed both libraries a little: `compress3` and `uncompress2` in zlib and a few places in libtiff are those changes. All of
their functions match. The game compiled them without `/GS`.

## Known limits

- Functions the linker merged share one address. References to them use one of the names, which may not be the one
  the source uses. `symbol_mappings.json` can fix that per unit. In the profile version the linker merged all
  functions with the same code (`/OPT:ICF`), so a call there cannot tell them apart: both sides are given the same name.
- Exception-handler funclets (`$L...` in `.text$x`) are not split out, so they are not compared.
- Sizes of global variables run up to the next named symbol, so they can include unnamed statics after them.
- Havok, RockAll, Bink, the Xbox SDK libraries and `testlib_sym`, which is Microsoft's controller recorder XCR, are not split.
  Havok is not decompiled at all.
- Objects are compared one by one. Relinking a complete XBE is not supported.
