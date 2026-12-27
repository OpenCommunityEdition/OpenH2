# About the project

OpenH2 builds the [native game](m2-integration.md#native-game-target)
from `tu15_debug` alone. The retail ISO supplies game data. The other
versions below describe matching targets. All three September Xbox
configurations are for code verification only.

## The versions

| Version | Source | Executable | Main flags | |
|---|---|---|---|---|
| **symbols** | [`02.09.15.09656`](../versions/02.09.15.09656/source) | `halo2symbols.xbe` | `/Od /GS /Gs100` | unoptimized and with asserts: the closest to the original source |
| **profile** | [`02.09.15.09656`](../versions/02.09.15.09656/source) | `halo2profile.xbe` | `/O2 /Gz /Gs100` | optimized, without asserts and debug checks, from the same source |
| **sep27** | [`02.09.27.09809`](../versions/02.09.27.09809/source) | `halo2profile.xbe` of Sep 27 | `/O2 /Gz`, no stack probes | twelve days later |
| **tu15_debug** | [`02.09.27.09809_TU1.5`](../versions/02.09.27.09809_TU1.5/source) | `halo2debug.xbe` of Mar 20 2007 | `/O2 /Oy- /Z7`, `DEBUG` | Xbox Title Update 1.5, with asserts and a reconstructed map |
| **may03** | [`02.05.03.1968`](../versions/02.05.03.1968/source) | `halo2symbols.xbe` of May 3 2003 | `/Od /GS` | sixteen months earlier, unoptimized and with asserts |
| **tool** | [`02.05.03.1968`](../versions/02.05.03.1968/source) | `tool.exe` of May 3 2003 | `/O2 /Oy-`, for Windows | optimized, with asserts, from the same source as may03 |
| **guerilla** | [`02.05.03.1968`](../versions/02.05.03.1968/source) | `guerilla.exe` of May 3 2003 | as tool, with MFC | the tag editor |
| **blam** | [`02.05.03.1968`](../versions/02.05.03.1968/source) | `blam.exe` of May 3 2003 | as tool | the game for Windows |
| **sapien** | [`02.05.03.1968`](../versions/02.05.03.1968/source) | `sapien.exe` of May 3 2003 | as tool, with WTL | the level editor |
| **blam04** | [`02.09.27.09809`](../versions/02.09.27.09809/source) | `blam.exe` of Sep 27 2004 | `/O2 /Oy-`, for Windows | the game for Windows, from the same source as sep27 |
| **tool04** | [`02.09.27.09809`](../versions/02.09.27.09809/source) | `tool.exe` of Sep 27 2004 | as blam04 | imports assets and builds maps |
| **sapien04** | [`02.09.27.09809`](../versions/02.09.27.09809/source) | `sapien.exe` of Sep 27 2004 | as blam04, with WTL | the level editor |
| **guerilla04** | [`02.09.27.09809`](../versions/02.09.27.09809/source) | `guerilla.exe` of Sep 27 2004 | as blam04, with MFC | the tag editor |
| **halo07** | [`07.08.24.1808`](../versions/07.08.24.1808/source) | `halo2.exe` of Aug 24 2007 | `/O2 /Z7`, cl 14.00 | the game for Windows Vista, optimized with asserts |
| **tool07** | [`07.08.24.1808`](../versions/07.08.24.1808/source) | `H2ToolSymbols.exe` of Aug 24 2007 | `/Od /RTC1`, cl 14.00 | [Halo 2 Vista](vista_2007.md), unoptimized |
| **sapien07** | [`07.08.24.1808`](../versions/07.08.24.1808/source) | `H2SapienSymbols.exe` of Aug 24 2007 | as tool07, with WTL | the level editor of Halo 2 Vista |
| **guerilla07** | [`07.08.24.1808`](../versions/07.08.24.1808/source) | `H2GuerillaSymbols.exe` of Aug 24 2007 | as tool07, with MFC | the tag editor of Halo 2 Vista |

The compiler is `cl` 13.10.3077 (Visual C++ 7.1) for 2004 and TU 1.5, 13.00.9466 (Visual C++ 7.0) for May 2003 and 14.00.50727.762 (Visual C++ 2005 SP1) for
Halo 2 Vista. `ninja progress` prints the numbers of each version by source folder.

The March 2007 Xbox executable still calls itself `02.09.27.09809`. It has a separate source folder so that changes for
the title update leave `sep27` and the four Windows programs of September 2004 alone. Its
[map.txt](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/map.txt) is the exact `halo2debug.map` generated
with Claude Opus 5.6. No original linker map or matching PDB is available. The [TU comparison](matching.md#tu-15-debug)
checks the compiled objects against the XBE. The [object list](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json),
function names and boundaries remain provisional. Functions missing from the reconstruction can be absent from the totals.

## Layout

| Path | Contents |
|---|---|
| `config/<build>/config.json` | the executable, libraries to split and compiler flags, with the evidence for them |
| `config/<build>/objects.json` | source path of every original object |
| `config/<build>/symbols.txt` | hand-made names for static variables, and corrections to the split, including [TU function starts](matching.md#tu-15-debug) |
| `config/<build>/map.txt` | a rebuilt map. Windows maps record evidence for each name; [TU 1.5](matching.md#corrections-to-the-reconstructed-map) retains the linker map format |
| `config/<build>/symbol_mappings.json` | `{unit: {target symbol: our symbol}}`, for names that cannot match |
| `versions/02.09.15.09656/source` | decompiled source of Sep 15, the same for the symbols and the profile version |
| `versions/02.09.27.09809/source` | decompiled source of Sep 27, for the game and the Windows programs of that day: see [windows_programs_2004.md](windows_programs_2004.md) |
| `versions/02.09.27.09809_TU1.5/source` | [Xbox TU 1.5 Debug](../versions/02.09.27.09809_TU1.5/source), with the evidence for differences from the 2004 builds |
| `versions/02.05.03.1968/source` | decompiled source of May 3 2003, for the game and the Windows programs: see [below](#the-prototype-of-may-2003) |
| `versions/07.08.24.1808/source` | Halo 2 Vista and the [Windows tools of August 2007](vista_2007.md) |
| `versions/<build>/external_libraries` | link to `external_libraries`, made by `bootstrap.py`, so that `__FILE__` in the Havok headers is the same as in the original |
| `external_libraries/havok2` | your copy of the Havok 2.3.0 SDK (ignored by git) |
| `external_libraries/rockall` | your copy of the Rockall heap (ignored by git) |
| `external_libraries/xdk` | your copy of the Xbox SDK 5849 (ignored by git) |
| `tools/split.py` | reads the XBE and map, and drives [delink](https://github.com/HaydnTrigg/delink) |
| `tools/statics.py` | finds the static functions of a build whose map does not list them |
| `tools/folded.py` | gives functions that the linker merged the same name on both sides |
| `tools/check_data.py` | compares the values of variables |
| `tools/codeview.py` | reads declared data sizes from the rebuilt TU objects |
| `tools/dialog_text.py` | extracts localized dialog text from the local TU XBE for the generated includes |
| `tools/verify_matches.py` | checks TU functions reported as matching, using the compiler's relocations |
| `tools/check_unwind.py` | compares the TU exception tables and cleanup code |
| `tools/check_tag_definitions.py` | compares the tag definitions of the Windows programs, whose maps name no data |
| `tools/check_initializers.py` | compares the initializers of global objects in May 2003 |
| `tools/verify_split.py` | checks the split objects against the original bytes |
| `tools/read_pdb.py` | structures, functions and locals from an old `.pdb`, such as that of Halo PC |
| `tools/rebuild_map.py` | makes `map.txt` from the source that matches |
| `tools/ida_import.py` | names an IDA database |
| `build/<build>/target`, `obj` | original and compiled objects |

For `symbols`, source paths come from assert strings for 665 of the 800 objects. Another 76 were placed by matching file names in
later and earlier Halo source trees, so their folders are guesses. 36 are libtiff and zlib. The last 23 were placed by
their neighbours: the linker kept the objects in the order of the projects, which is mostly by folder. The least certain
of those are `main/level_definitions.cpp`, `test/web_functions.cpp` and `tag_files/windows_file_wrappers.cpp`.

Two objects are called `shell_xbox.obj`. The one with `main` belongs to the executable itself, together with `shell`, `stack_walk_windows`
and the editor stubs (`executable` in `config.json`). The other is in `blamlib`; its folder `shell/xbox` is a guess.

## Third-party code

Halo 2 contains two open source libraries, which are included in the source folders instead of being decompiled. `tool.exe` of May 2003
has five more, in `versions/02.05.03.1968/source`. The Windows programs of 2004 use some of them, too: `versions/02.09.27.09809/source` has the
same files, with the same notices and terms.

| Folder | Library | Source |
|---|---|---|
| `zlib` | zlib 1.1.4, with minizip's `zip.c` | [madler/zlib, tag v1.1.4](https://github.com/madler/zlib/tree/v1.1.4), with Bungie's changes |
| `zlib` in `versions/02.05.03.1968/source` | zlib 1.1.3, in `guerilla.exe` and `sapien.exe` of May 2003 | [madler/zlib, tag v1.1.3](https://github.com/madler/zlib/tree/v1.1.3), changed: `zlibVersion` and `zError` begin with `blam_`; three loops in `trees.c` and `inftrees.c` test `> 0` instead of `!= 0` |
| `libtiff` | libtiff by Sam Leffler, 1992 | [the Halo 1 decomp](https://github.com/punpckhdq/halo/tree/main/source/bitmaps/libtiff), modified |
| `boost` | Boost 1.28.0: the smart pointers, `function`, `bind`, `mem_fn`, `ref`, `tokenizer`, `iterator_adaptors` and what they include, with the license in each file | [boostorg/smart_ptr, tag boost-1.28.0](https://github.com/boostorg/smart_ptr/tree/boost-1.28.0), with `function`, `bind`, `config`, `type_traits`, `static_assert`, `preprocessor`, `utility`, `tokenizer`, `iterator`, `concept_check` and `detail`; `type.hpp` from `core` |
| `wtl/atlmisc.h` | parts of `CString` of WTL 7.5, Common Public License (`CPL.TXT`) | [WTL on SourceForge](https://sourceforge.net/projects/wtl/) |
| `tool/geometry/render_geometry/NvTriStrip*`, `VertexCache.h` | NvTriStrip by NVIDIA | [turbulenz/NvTriStrip](https://github.com/turbulenz/NvTriStrip) |
| `tool/geometry/render_geometry/PT_CustomArray.*` | `CustomArray` from "Creating Efficient Triangle Strips" by Pierre Terdiman, 2000 | `Strips.zip` of [the article](http://www.codercorner.com/Strips.htm), only the include lines and types changed |
| `tool/lightmaps/NEUQUANT.*` | NeuQuant by Anthony Dekker, 1994, with the license in the file | the author's page is gone; compared with the copy in [libgd](https://github.com/libgd/libgd/blob/master/src/gd_nnquant.c), which is based on it |
| `guerilla/GridCtrl.*`, `GridCell*`, `CellRange.h`, `MemDC.h`, `GridDropTarget.*`, `TitleTip.*`, `InPlace*` | MFC Grid Control 2.23 by Chris Maunder, 1998-2001 (`MemDC.h` by Keith Rule), with the notice in each file | [MFC Grid control](https://www.codeproject.com/Articles/8/MFC-Grid-control-2-27) on CodeProject offers 2.27 ([author's repository](https://github.com/ChrisMaunder/MFC-GridCtrl)); compared with the copies of 2.23 in [HexEdit](https://github.com/AndrewWPhillips/HexEdit/tree/master/HexEdit/GridCtrl_src) and of 2.24 in [CdCoverCreator](https://github.com/matthias-christen/CdCoverCreator); changed as in the original |
| `sapien/ProgressWindow.*` | `CProgressWnd` by Chris Maunder, 1998, with the notice in the files | "A Popup Progress Window" on [CodeProject](https://www.codeproject.com/Articles/73/A-Popup-Progress-Window), compared with the copy in [RenLib](https://github.com/gomoku/RenLib/blob/master/ProgressWnd.cpp); changed to WTL as in the original |
| `guerilla/PropTree.*`, `PropTreeList`, `PropTreeInfo`, `PropTreeItem`, `PropTreeItemColor`, `PropTreeItemCombo`, `PropTreeItemEdit`, `PropTreeItemStatic` | `CPropTree` 1.0 by Scott Ramsay, 1998-2001, with the notice in the files; changed by Bungie | [CodeProject](https://www.codeproject.com/articles/1703), compared with the copy in the [Doom 3 source](https://github.com/id-Software/DOOM-3) (`neo/tools/common/PropTree`) |

In libtiff, the calls to Halo 1's `match_malloc`, `match_realloc` and `match_free` are changed back to the plain `malloc`,
`realloc` and `free` that Halo 2 uses. `tiffcompat.h` has a block that was added for Halo 1, marked `halo decomp add`.

**NvTriStrip has no license text**: NVIDIA published the source, and neither that repository nor its files say under which terms it may be
passed on. Pierre Terdiman allows the use of `PT_CustomArray` in commercial and other products and asks for a mail to him in return.
NeuQuant may be used freely as long as its notice stays in the files, which it does.
**The MFC Grid Control** may be used freely in compiled form; its notice allows passing the files on "unmodified", and these are changed. The
author has since put version 2.27 under the Code Project Open License, which allows changed copies.

NvTriStrip and NeuQuant are formatted and in places written in the form that gives the original's code. In Boost,
two files are changed: `config/user.hpp` defines `BOOST_HAS_THREADS`, and `type_traits/transform_traits_spec.hpp` has one very
long macro split into several, because the compiler crashes on it under wibo. The tool of 2003 used an older WTL than 7.5, which was not open source yet.
`wtl/atl_stand_in.h` is our own replacement for the few things those files need from Microsoft's ATL.

`guerilla/CoolDialogBar.*` is a class that was published on CodeGuru
([A DevStudio like CControlBar(2)](https://www.codeguru.com/windows/a-devstudio-like-ccontrolbar2/)). The published file was not available, so
it is decompiled here like Bungie's own code: a notice or terms of its author may be missing, and members that the original's code does not name have our names.

`guerilla/ProgressWnd.*` is `CProgressWnd` by Chris Maunder, 1998, published as
[A Popup Progress Window](https://www.codeproject.com/Articles/73/A-Popup-Progress-Window), with small changes by Bungie. The published file
could not be downloaded, so the source has not been compared with it, and the notice in the header gives the author's terms in our words.

Havok 2.3.0, the Xbox SDK, the Windows and DirectX headers and the compiler are not in this repository. `source_safe/ssauto.h`
is written for this project: it declares the four functions of the SourceSafe interfaces that tool calls, and only counts the others.

Bungie changed zlib and libtiff a little: `compress3` and `uncompress2` in zlib and a few places in libtiff are those changes. All of
their functions match. The game compiled them without `/GS`.

## Names from Halo 2 Vista

The unoptimized tools of Halo 2 Vista (August 2007) tell original names that the programs of 2003 and 2004 do not:

- They were built with run-time checks (`/RTC1`), which keep the name, size and place of every array and of every local whose address is taken. Our
  source was compiled the same way, the functions of the two were matched by their texts, calls and instructions, and the variables by the
  instructions that use them.
- Assertions and the pointer checks of 2007 contain their expressions as text, so they show names of members, parameters and plain locals.
- The type information (RTTI) has the names of the classes with virtual functions.

About 5,100 local variables, 40 classes and some members, methods and constants of `02.09.27.09809` have their names from there, and about 1,000 and
1,700 variables of `02.09.15.09656` and `02.05.03.1968`. 5,700 of our names were the same already.

These are the names of 2007. Where they contradict the builds of 2003 and 2004 they are not used: a linker map or an assertion shows another name, or
the order of the locals in the unoptimized Xbox builds, which depends on a hash of the names, comes out wrong. What no program names is still ours.

## Known limits

- Functions the linker merged share one address. References to them use one of the names, which may not be the one
  the source uses. `symbol_mappings.json` can fix that per unit. In the profile version the linker merged all
  functions with the same code (`/OPT:ICF`), so a call there cannot tell them apart: both sides are given the same name.
- Exception-handler funclets (`$L...` in `.text$x`) are outside the function totals. TU 1.5 has a [separate comparison](matching.md#c-exception-cleanup) for them.
- Sizes of global variables run up to the next named symbol, so they can include unnamed statics after them.
- Havok, RockAll, Bink, the Xbox SDK libraries and `testlib_sym`, which is Microsoft's controller recorder XCR, are not split.
  Havok is not decompiled at all.
- Objects are compared one by one. Relinking a complete XBE is not supported.

## The prototype of May 2003

`versions/02.05.03.1968` started from the source of Sep 15 2004: every function that gives the original's code unchanged was brought
over. The rest was written from the original's code, with 2004 and [the Halo 1 decomp](https://github.com/punpckhdq/halo) (AGPL-3.0) as
references: 280 of the files share their name with one of Halo 1. See [Working on May 2003](matching.md#working-on-may-2003).

All functions match and all variables that can be compared have the original's values. Some things that does not prove:

- **Static functions**: the linker map does not list them. `tools/statics.py` finds them in the code, and their names in `symbols.txt` are
  those of the Windows programs of the same day (`tool`, `blam`, `guerilla`, `sapien`), whose maps list them, where these have the
  function; else those of 2004 or Halo 1, and invented where neither has it. On the build of Sep 15, whose map has them, the tool
  finds every one in aligned game code and no wrong ones. Between two objects it can take a function for one of the neighbour's: about 2%
  are in the wrong object there.
- **Locals**: the order on the stack only shows the hash of a name. Where 2004 and Halo 1 have no name that fits, it was chosen because it
  sorts into the right place.
- **Empty `if`s**: about 30 `if (x) {}` stand where the registers show that the original evaluated something. What the condition was, and
  what stood in the block, is a guess. So is an empty `else` in `rasterizer_lens_flares_draw`, which only the registers of `blam` and `sapien` show.
- **Assertions that are always true** leave no text in the program, in none of the programs. Where only its effect on the code around it shows
  one, its text and line are inferred, and a comment says so (seven places: four in `tool`'s own files, two in
  `animations/animation_graph_definitions.cpp`, one in `sapien/scenario_light_volume_game_view_message_handler.cpp`;
  in the programs of September 27 2004 three more in `ai/sector_optimization.cpp`).
- **Structure members** that no function uses come from 2004 or Halo 1, or are called `unknown_XX`.
- **Static variables** are in none of the maps, so their names come from Halo 1 or 2004 or are invented, and the addresses do not show whether
  a variable directly behind a `*_globals` structure is its last member or a static of its own. In `cseries/profile.cpp` `sort_mode` and
  `summary_mode` are members of `profile_globals`, because `profile_dump` of `blam` only matches with the first as a member, and the second then
  lies inside the structure's size. The two versions of September 2004 have the same two variables at the same place behind `profile_globals`,
  there still as the statics `g_profile_sort_mode` and `g_profile_summary_mode`: candidates for members, but Halo 3 has a variable
  `g_profile_summary_mode` of its own.
- **String ids**: the strings are not in the executable. Names were chosen by their length and order in `string_ids.h`.
- **Folders** of 16 files are guesses, because no assertion names them and neither the game of 2004 nor Halo 1 has a file of that name:
  most of `ai/behavior_*`, `damage_resistance_definitions`, `particle_variable_definitions`, `user_interface_process`,
  `rasterizer_xbox_shaders` and `rasterizer_xbox_stencilshadow_helpers`.
- **SDK**: the original used the Xbox SDK of April 2003 (5455). It is not available, so the headers of 5849 are used.

For `tool.exe`, whose map lists static functions too:

- **One function does not match yet**: `import_font`. Everything it does is written;
  [windows_programs.md](windows_programs.md#what-is-open) tells what differs.
- **Functions that tool's linker left out** are in the source when the game or another program of that day has them, or when tool's own data
  shows that they were there. For the last kind the name and the code are inferred, and a comment in the source says so: `import_strings`,
  `real_polygon2d` and a few of `error_geometry_old.cpp`. Of `import_hud_text.cpp` only two texts are left,
  so its function is an empty stand-in.
- **Small static functions** that the compiler inlined everywhere leave no name: their code is proven by the functions they are part of, their
  names are invented.

For `guerilla.exe`:

Every function that the map names is equal. But for 20 of them the original's object had code around them that the linker dropped (`/OPT:REF`), and
that code was made up. It is marked with "Reconstructed" in the source. It proves nothing about the original: the functions it brings in would be equal
with other code that uses them, too.

- **`create_field_dialogs`** in `guerilla/tag_remote_command_view.cpp`: brings in 14 functions, the inline methods of `c_child_dialog_layout_manager`
  and its `std::deque`. In September 2004 `create_field_dialogs` is what uses them, so it was written after that version, for the interfaces of May
  2003. This is the best founded of the five.
- **`guerilla/music_play_dialog.cpp`**, the whole file: the map has only three inline functions of `CListBox` from it (`GetItemData`, `SetItemData`,
  `ResetContent`). Dialog template 6035 of the program, which nothing uses, has two lists and the buttons Add, Remove, Move Up, Move Down, Play and
  Stop, so it is most likely its layout. Class name and code follow `sound_playback_dialog.cpp`.
- **`tag_live_update_timer`** in `guerilla/tag_live_update.cpp`: brings in `boost::counted_base::use_count`. Only the two maps of the file are known.
- **`operator>>` for `CString`** in `guerilla/structured_resource.cpp`: without an earlier user of `_bstr_t::operator const char*` in the file,
  `get_node_ref` calls the operator, where the original inlines it (see "A call where the original inlines" in `docs/matching.md`). There is an
  `operator<<` for strings; that its counterpart was this user is a guess.
- **`dump_data_object_formats`** in `guerilla/guerilla_application.cpp`: an inlined helper that does nothing. The exception state numbers of
  `extract_text_from_data_object` show three objects with destructors, one inside the other, in code that the compiler removed. A disabled listing of
  the formats of the data object has just these three; what it really was is unknown.
- **The four functions** of `hs/remote/hs_remote_glue.cpp`: only the names of their commands are left, as strings of this object in the map.

For `sapien.exe`, **`sapien/cluster_palette_node_helper.cpp`**, the whole file: the map only has the type information of its base class,
`node_information_helper`, from it. What it does follows `scenario_object_node_helper.cpp`.

The initializers of global objects (`_$E1`) are not part of the progress, because the map does not list them either.
`tools/check_initializers.py` compares them: all 2,916 are equal. The original has eight more. They probably belong to an object between
`havok_shapes` and `hud_draw` that left no other trace.

In the other direction, every function, variable, string and constant that our objects make public is in the original's map,
except for what the reconstructed code of `guerilla.exe` and `sapien.exe` above adds.
