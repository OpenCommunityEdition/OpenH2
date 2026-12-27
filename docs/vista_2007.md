# The tools of Halo 2 Vista, August 24 2007

`H2ToolSymbols.exe`, `H2SapienSymbols.exe` and `H2GuerillaSymbols.exe` of build `07.08.24.1808` are the versions `tool07`, `sapien07` and
`guerilla07`. They are not optimized, have assertions and came without maps. The [README](../README.md#progress) has the numbers.

- **Setting up**: `python bootstrap.py --orig "path/to/the/programs"`. It downloads the compiler, Visual C++ 2005 with Service Pack 1 (cl 14.00.50727.762),
  and the C++, MFC and ATL headers and Platform SDK of the version without it, whose lines the assertions of the libraries have. sapien07 needs WTL as sapien04 does.
- **Source**: `versions/07.08.24.1808/source` began as a copy of `02.09.27.09809`, which is three years older. One file is shared by up to three programs.
- **Not in these programs**: the AI's behavior, networking, menus and simulation. `ai/X.cpp` of 2004 lives on as `tags/ailib/architect_X.cpp`, without the behavior.
- **New in 2007**: Direct3D 9 (`rasterizer/dx9`), wide paths and texts, the loading screen, the texts of `h2alang`.
- **Names**: assertions, script and tag tables, the type information of classes and the checks of `/RTC1`, which hold the names of locals, give most names.
  A name that the program does not tell is ours; where that matters, a comment says so.

## Flags

| Flags | Where |
|---|---|
| `/Od /RTC1 /GF /D_DEBUG` | everything; the checks of iterators in the C++ library are on |
| `/DUNICODE` | everything |
| `/ZI` | sapien07: `sapien/`, `guerilla/`, `shell/`, and the files listed in `source_cflags`. `__LINE__` is a variable there |
| `/Yu"stdafx.h"` | `sapien/`, `guerilla/` and two files of `tool/`, except for the files that have the initializers of its headers themselves |

Three things in `tools/cl.py` and `bootstrap.py` make objects from Linux equal to those from Windows: the DLLs that `/ZI` needs, the spaces in
`std::pair<long const ,long>` in the texts of `__FUNCTION__` (`undecorated.py`), and one more check in MFC's `CMap::operator[]`, which came with the service pack.

## Reading unoptimized code

The code follows the source nearly line by line, so small things show:

- **Locals** lie in the order of their declarations, the first nearest to `ebp`. The table behind a function names those whose address is taken.
- **`x * 2.0f`** is `fadd st, st`, **`2.0f * x`** is `fmul qword ptr [2.0]`. `x + 1.0f` is `fadd`, `1.0f + x` is `fld1; faddp`.
- **`const` is visible.** A product or sum has the type of its left operand; when that is `const`, a temporary of 4 bytes is stored before a comparison and in `MIN`, `MAX` and `PIN`.
  Every type has its own copy of the pointer check, `T *` and `T const *` different ones.
- **Registers one further** from some line on, and nothing else: an `if` with an empty body stood there. It leaves no code but takes its register.
- **Two jumps to the same place**: `return` or `goto` in an `if` without `else`. One: an `else` chain. Three: `goto` with an `else`.
- **A jump behind the jump table** of a `switch`: a `break;` before the first `case`. An empty loop at the end of a `case`: a macro for falling through.
- **`bool b = a ? false : true`** is `sete`, `b = !a` is `neg; sbb; add`. `x == y` alone clears `eax` first, `x == y ? true : false` does not.
- **`fmul dword ptr`** with a number: a `real const` variable. `fmul qword ptr`: a literal.
- **Places of unnamed temporaries** under `/ZI`: the compiler numbers everything it reads, and a temporary lies by its number modulo 1024. So a declaration
  more or less in the headers in front rotates them. When only those places differ, the function itself is right.
  **After a change to a header that sapien07's `/ZI` files read, a few functions can lose their match that way**: the listing of the compiler (`/FAs`) shows the
  numbers as `$T<number>`, so one compilation tells how many are missing. A prototype counts 2, a forward declaration or an `extern` variable 1, a macro nothing.
  Some includes in `sapien/stdafx.h` and at the top of six files are there only because their number fits; their comments say so.
- **`std::string` with the constant -1** in place of `npos`, and the order of the inline functions in an object, show the precompiled header and what stood in it.
- **MFC files** have `static char THIS_FILE[] = __FILE__;`: `new` passes that variable, the assertions of the project the literal.

## The game, halo07

`halo2.exe` is optimized (`/O2`, the folder `interface/` with `/Os`), has the assertions, and lacks `TAG_BUILD`, which the three tools define. What only one side has stands in `#ifdef TAG_BUILD`.

- **The order of the functions in an object is the order in which cl compiled them.** It goes through its list, puts off a function whose callee is not compiled yet, and goes through the list again. The first use of a number decides
  whether all of its uses in the object read a named constant of that value or a `__real@` one. So the order can decide about 25 functions at once, as in `ai/behavior.cpp`.
- **Where the inline functions of a precompiled header stand in that list** was measured with small files: cl merges them with the functions of the file by the amount of code in front of them, in the header and in the file. The number of
  lines or declarations does not matter, large functions count more than small ones, and templates that nobody uses do not count. Without a precompiled header all inline functions come first.
- In the original they come later than with `cseries/headers.h` alone: about 640 to 1100 small inline functions stood in front of `real_math.h`. The headers of the standard library bring that, hence `cseries/stl_headers.h`. Over 71 files
  it moves the order towards the original in `ai`, `rasterizer`, `render` and `sound`, and changes nothing in `networking` and `interface`. The exact contents are not known.
- **The number of declarations in front of a function, modulo 64**, decides registers and the order of some instructions. Some files therefore include a header only for that number, with a comment.
- `/FIxmmintrin.h` in front of a file makes its static functions take one parameter less in registers. It is set per file, by measurement.
- `new[]` calls `operator new` unless the file sees a declaration of `operator new[]`, which `<new>` has.

**What to know about halo07 in particular.** It came without a map, so `map.txt` is a reconstruction, and a match proves the code, not the names.

- Some tiny functions have the same code as several others. Their names come from the neighbours or from the exception records and can be mixed up among each other.
- About forty functions that nothing in the game calls have names of ours. The source says so there.
- About 640 functions are marked as code of libraries (C runtime, xlive, Rockall, Havok) and are not counted. 82 of them have no name.
- Where only the registers differed, some code has a form that a person would hardly write: a `volatile` or `__restrict`, a local variable without use, a jump into a branch, a header only for its number of declarations. It behaves as the
  original does, but it is no evidence of how the original was written.

## What a match does not say

- **Names.** Where the program has none, the name is ours, and a comment says so where it matters: functions that nothing calls, members of structures, some files.
  Two functions with the same code can have each other's name when no caller tells them apart.
- **Statements that leave no code**, such as an `if` with an empty body, are there because the registers show them. What stood in them is lost.
- **Shaders.** The arrays with the compiled shaders of the Direct3D 9 files are only declared: they are byte code, not source. A linked program lacks them.
- **Libraries.** Code of Havok, the C++ and Windows libraries and the tables of imports do not count as functions of the project.
- The objects are compared one by one. The programs are not linked from this source yet.

## The maps

`map.txt` was rebuilt by comparing the programs with our compiled source. Its third column says where a name comes from:

| Word | Meaning |
|---|---|
| `code` | the same code as ours, with calls and data that agree |
| `hand` | found by reading: assertions, vtables, callers |
| `ref` | named by a function that matches |
| `place` | named by its order in the object |
| `like` | similar code, can be wrong |
| `library` | belongs to a library |
| `none` | unknown |

The object of a function follows from the paths in assertions, the order of the addresses and our own objects. The names of the libraries are a guess after 2004.
`tools/rebuild_map.py` leaves these maps alone.
