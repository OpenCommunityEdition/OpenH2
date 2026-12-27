# The Windows programs of September 27 2004

`blam.exe`, `tool.exe`, `sapien.exe` and `guerilla.exe` of build `02.09.27.09809` were linked within two minutes of each other, on the same
day as the Xbox game that is version `sep27` here. They share its source, `versions/02.09.27.09809/source`. The [README](../README.md#progress)
has the present numbers.

| Version | Program | Own files | Built with |
|---|---|---|---|
| `blam04` | the game | | |
| `tool04` | imports assets, builds maps | `tool/`, `toolbox/` | |
| `sapien04` | the level editor | `sapien/`, some of `guerilla/` | WTL, ATL 7.1 |
| `guerilla04` | the tag editor | `guerilla/` | MFC 7.1, ATL 7.1 |

Read [windows_programs.md](windows_programs.md) first: those of May 2003 are complete, and most of what it says applies here.

## State

State of December 26 2026: every function and every file of the four programs matches. What was hard, inferred or made up is in
[windows_programs_2004_open.md](windows_programs_2004_open.md).

The linker dropped much code, so what used some of the functions had to be made up; it is marked in the source. `blam.exe` has functions of 1 to 9
bytes that nobody calls and no map names: 7 of them have the name `unknown`.

**What decides whether a function matches** when its code is right, found out on these programs:

- **The order of the functions in the file.** Several differ only because a function in front of them stands elsewhere in the original. The lines in
  the assertions and the addresses show the order. Many of our files do not have it yet; putting them in order rarely changes anything else.
- **The number of declarations** in front of a function, modulo 64: a new constant or prototype in a header that everybody includes swaps two loads in
  about a hundred functions elsewhere, among them all 60 instances of `compute_node_orientations_template` (3 % of each program). Put new
  declarations into the file or a header of its folder. Some files include a header only for this.
- **The order of the parameters of static functions** is in no map, so ours is a guess, and it decides registers in the function that calls them.
- **Precompiled headers.** `sapien/` and `guerilla/` were compiled with one (`stdafx.cpp` makes it), so ours are, too. With it, cl takes the inline
  functions of the header where they are first needed. See `tools/cl_precompiled.py`.
- **Stack slots**: cl sorts the variables by size, then by the number of instructions that name them, and gives each the newest slot that is free while
  it lives. Wrong slots mean a use too many or too few, two variables that are really one, or a structure in the wrong block; neither names nor the
  order of the declarations matter.

Things that the source leaves out or that should not be trusted:

- **Names.** Where neither an assertion, a string, the run-time type information, May 2003 nor the Xbox game has a name, it is ours. That holds for many
  classes of `sapien/` and `tool/` that are new in 2004, for the members of dialogs, and for names of files that no assertion shows. Where it is not
  obvious, a comment says so (`git grep -i "inferred\|a guess"`).
- **Assertions that are always true** leave no text in the program. Where only their effect on the registers shows one, its text and line are
  inferred, and a comment says so: in `ai/sector_optimization.cpp`, `sapien/light_volume_wrapper.inl`,
  `sapien/scenario_light_volume_game_view_message_handler.cpp`, `tag_files/tag_groups.cpp`, `tool/fix_tag_group.cpp` and
  `tool/geometry/collision_geometry/reduce_collision_geometry.cpp`.
- **Forms that leave no code**: the `do { } while (false)` around the body of `c_nu_grid::build`, the checks around the loops of
  `add_scenery_object_to_world_proxy`, the flag that nothing clears in `copy_tags` and the loop without a result in `build_light_transport_managers`
  are what makes these functions match. What really stood there is not known.
- **Folded functions.** The linker merged functions with the same code, so where an empty function or one that returns 0 is called, the name is the
  most likely one and not proven.
- **`tool/lightmaps/lightmap_farm.cpp`** leaves out the password for a database server that the original has in plain text, so that function cannot match.

The data of the tag definitions was compared as well: `tools/check_tag_definitions.py`. The four programs agree with ours except for a few texts of
maximums and sizes, whose numbers are right.

## Setting up

```shell
python -m pip install -r requirements.txt
python bootstrap.py --orig "path/to/the/programs"    # the folder with blam.exe, tool.exe, sapien.exe and guerilla.exe
ninja blam04                                         # or tool04, sapien04, guerilla04
```

The compiler is the one of the game, and MFC and ATL 7.1 come with it. The Windows and DirectX 8 headers are those of the package of Visual C++
7.0, which `bootstrap.py` downloads as well. The Xbox and Havok SDKs are needed as for the game, and WTL for sapien: see [setup.md](setup.md).

## There is no map

These programs came without maps, so `tools/rebuild_map.py` made one for each: `config/<version>/map.txt`. Every line says how its name is known:

| Evidence | Meaning | Right, in the test below |
|---|---|---|
| `code` | the code is that of our source, down to everything it calls and reads | 99.9 % |
| `ref` | proven code calls or reads it under this name | 99.8 % |
| `place` | similar code at the place between two proven functions where the source has it | 99 % |
| `hand` | entered by a person | |
| `none` | not known. `blam04_sub_00401230` is the function that `blam.exe` has at that address, in all four programs | |

`# maybe NAME` after a line is a hint that is right in nine of ten cases. The test: the same tool on tool, sapien and guerilla of May 2003, a third of
whose functions it was not given, against their real maps. Apart from that, in the programs of 2004 the names from code agree with the source files
that the functions' own assertions name.

The objects are certain where an assertion names the file, and otherwise follow from the neighbours, because the linker keeps an object together.
That there are the same libraries as in the game (`objectslib`, `networkinglib`, `graphicslib`) is a guess.

**When you know a name**, change `none` to `hand` in `map.txt`, write the mangled name, and run `python bootstrap.py`. The other three programs
probably have the same function under the same `..._sub_...` name.

**When more of the source matches**, run `ninja` and then `python tools/rebuild_map.py`. It proves the names of what the new code uses, keeps
what is known, and prints what contradicts it.

## Working on a file

1. Take a file from `config/<version>/objects.json`. Files that all four programs have are worth most.
2. If it is in the list `unported` of `config.json`, it does not compile for Windows, mostly because it is only for the Xbox.
3. If it does not exist, look for it in `versions/02.05.03.1968/source`, and take that as the start. Structures changed in between.
4. `python tools/match.py -v blam04 <file>` compares it. **After a change of a header that the game includes too, check the game: `-v sep27`.** The compiler's
   choice of registers depends on how many names it has seen, so a new constant or prototype can change a function of the game that has nothing to do
   with it. What only the Windows programs need belongs into `#ifdef TAG_BUILD`.

What the source of 2004 needs to know about these programs:

- **`TAG_BUILD`** is defined in all four. A tag block has a third member there and a tag reference has the name of the tag: see `tag_files/tag_groups.h`.
  Structures of tags with members that only exist while editing need the same. A `flags_definition` has 12 bytes in these programs, the last four always
  0, and 8 in those of May 2003.
- **`_XBOX`** is only defined for the game. `cseries/system_headers.h` includes `xtl.h` or the headers of Windows. Its name is our own.
- **`interface/`** is optimized for size, like in the game: its functions are not aligned. No assertion of an unaligned function names a file elsewhere.
- **Havok** uses its scalar math here, not that for SSE.
- **SwitchToThread** and **WS2_32.dll** are imported, so the programs were built for Windows NT 4 or later and use Winsock 2.

## What is not certain

- **Flags of the programs' own objects** are those of May 2003. Only `/O2 /Oy-` and `/DHK_DEBUG` were compared with others.
- **WTL**: the headers are those of 7.0. Which version sapien used in 2004 has not been checked.
- **Data**: variables have names where proven code uses them. Sizes and the rest belong into `symbols.txt`, as in the other versions.
- **Three more files** came with the programs. `toolrelease.exe` is tool without assertions, whose flags are not known yet. `prt_sim.exe` is mostly
  Direct3D's own code. Neither is set up.
