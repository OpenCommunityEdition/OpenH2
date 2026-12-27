# Matching guide

How to get a function to 100%, and what this compiler does. Examples are from `math`.

The tools take a path inside the source folder, such as `math/real_math.cpp`, and look it up in the version given with `-v`. Full paths work too.

## Tools

| Command | What it does |
|---|---|
| `tools/match.py math/integer_math.cpp` | compile a file and list the functions that do not match |
| `tools/match.py math/integer_math.cpp floor_log2` | show how one differs: original on the left, ours on the right (`-a` for the whole function) |
| `tools/match.py -u math/real_math.cpp build/scratch/part1.cpp` | compare any file with a unit, for working on a part of it |
| `tools/match.py -u math/integer_math.cpp --asm floor_log2` | print the original's code |
| `tools/match.py --inlines math/real_math.h` | check a header's inline functions |
| `tools/slots.py result count` | show the order of locals on the stack |
| `tools/slots.py --fit value ? count` | list variable names that sort where the `?` is |
| `tools/name_statics.py math/color_math.cpp` | name unnamed constants from functions that match |

`build/scratch/` is a good place for experiments: git ignores it. When a function will not budge, compile small
variants there and look at what the compiler makes of each.

## TU 1.5 Debug

The [March 2007 Xbox build](../versions/02.09.27.09809_TU1.5/source) keeps assertions and frame pointers with
`/O2 /Oy-`. The compiler can change its choice of registers when the declarations before a function change.
Keep the TU line numbers and assertion strings even where the September 27 version uses different ones.

After [setup](setup.md#xbox-tu-15-debug), use these checks:

```shell
ninja tu15_debug
python tools/match.py -v tu15_debug math/integer_math.cpp
python tools/progress.py --built tu15_debug --verify
python tools/check_data.py -v tu15_debug --all-symbols
python tools/check_unwind.py -v tu15_debug
```

With some SDKs missing, `ninja -k 0 tu15_debug` tries every object and reports the compilation failures. `--built`
asks Ninja which objects need rebuilding and compares only current ones in a temporary project. Missing and stale
objects stay in the totals as unmatched. The regular report and README stay untouched.

`--verify` is for `tu15_debug`. It checks every reported function name and size against the split, then replays the
compiler's relocations for each match and compares the bytes, jump tables and pooled literals with `halo2debug.xbe`.
An unresolved reference fails the check. `tools/match.py` uses the project's name mappings when scoring callers and
also shows the raw score where it differs. Try `python tools/match.py -v tu15_debug ai/behavior.cpp test_child_entry`.

The data and cleanup checks read compiled objects on disk. Rebuild first. `check_data.py` compares initial values
and reports unresolved pointers and short declarations separately. `--all-symbols` includes compiler-generated data
and checks the section and linkage of each definition. Look at the coverage counts even when no value differs.
The [CodeView reader](../tools/codeview.py) uses type records in the rebuilt objects to distinguish a declared value
from the alignment bytes before the next symbol. The same storage can occur in more than one named range.

### Corrections to the reconstructed map

The [TU map](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/map.txt) was generated with Claude Opus 5.6.
It retains the section ranges and inline flags that the Xbox splitter uses to check the corrections below.
It has no per-name evidence column and can omit functions or assign them to the wrong objects.
Check calls, independent table entries, instruction boundaries and adjacent functions against the XBE. Keep the
input map unchanged. Record confirmed corrections in [symbols.txt](../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/symbols.txt):

- `function 0xADDRESS library/file.obj global|static name` adds a function at an Xbox virtual address. Use
  `executable/` for a directly linked object. Add any newly identified object to `objects.json` exactly once.
- `inline 0xADDRESS library/from.obj [library/]to.obj name` moves an existing inline definition to the object
  that emitted it. `pooled` does the same for a pooled string in `.rdata`. Check the owner and all uses first.
- Append `global` to a sized variable for external linkage and `exact` when an independent reference establishes
  its exact size. For example, the animation cache walks all 19 entries of `g_stat_names`.
- `literal 0xADDRESS 0xVALUE` and `pointer 0xADDRESS 0xVALUE` classify a data word. Both require the recorded value
  at that address. For a reference to a boundary between arrays, `outside 0xADDRESS file.obj variable +0xN`
  accepts `in function at 0xOFFSET` for a relative operand location, or `at 0xADDRESS` for an absolute one.

Run `python bootstrap.py` after changing a split. For TU it passes `--reconstructed-map` to the splitter and
`--strict` to the split verifier. It checks the object list and publishes the split stamp after generating
the includes and project. Finish bootstrap before comparing objects. The tests use synthetic inputs:
`python -m unittest discover -s tools -p "test_*.py"`.

### C++ exception cleanup

The named VC7.1 exception handlers are part of the ordinary report. The cleanup routines before them have labels
in `.text$x`. `tools/check_unwind.py` follows each parent function's handler registration to its unwind table,
compares the predecessor states and cleanup actions, and checks the compiled code and relocations against the XBE.
It fails on a missing object with a named handler, a mismatch or an unsupported table layout. Its counts are
separate from `ninja progress`.

## The compiler: cl 13.10.3077, `/Od`

Nothing is optimized, so the code follows the source closely. That makes most differences easy to read.

- **Source order is code order.** `a->i * b->i + a->j * b->j` loads `i` first. Write expressions the natural way. The
  Halo 3 reference often has its operands shuffled, because it matches optimized code: undo that.
- **Locals are ordered by a hash of their names**, not by declaration. If only `[ebp-N]` offsets differ, a variable has
  the wrong *name*. Use `tools/slots.py`. There are 16 hash buckets; within one, the variable declared later is nearer to
  `ebp`. Variables of inner scopes are sorted among themselves. Prefer names that say what the variable is.
- **Every named variable gets a slot.** An extra `mov [ebp-N]` is a variable the original does not have, or the reverse.
- **`? :`, `MIN`, `MAX` and `PIN` need temporaries**, `if`/`else` does not. That tells them apart.
- **`if (a) {} else {}` against `if (!a)`**: the jump goes to the `else` part, so its condition is the opposite of the
  one in the source. If the two blocks are swapped, swap them in the source.
- **`for` loops** jump to the condition first and have the increment before it. `while` loops test at the top and jump back.
- **`short` arithmetic**: `mov ax` / `add ax, 1` is `x++`; `movsx eax` / `add eax, 1` / `mov ax` is `x = x + 1` or `x += 1`
  written out.
- **A variable declared in a `for`** belongs to an inner scope, so it comes after all variables of the function, and every
  loop gets its own. If several loops share one slot, the counter was declared at the top. Bare `{ }` blocks work the same.
- **Structs and arrays** are placed at multiples of 8, so a gap of 4 bytes next to one is no variable.
- **`real x = f(); return x;`** ends in `fst [slot]`; `return f();` has no slot.
- **`if (CONSTANT)`** stays in the code as `mov eax, 1` / `test` / `je`, or `xor eax, eax` / `je`, and so does the dead branch.
- **Unused variables** still take a slot. Temporaries come after the named variables.
- **`else {}` after a `return`** and macros wrapped in `do {} while (0)` leave code behind. `profile_enter` and `profile_exit`
  are plain `if` blocks.
- **`!(a > b)` is not `a <= b`** for reals, and `!(p && q)` is not `!p || !q`: the jumps differ.
- **Empty blocks are visible.** `if (x) {} else { ... }` is a `je` followed by a `jmp`. An empty `if (x) {}` emits nothing but
  still moves the compiler on to the next register: suspect one when only registers differ from some point on.
- **A `const` local** with a constant value keeps its slot and its store, but uses of it become literals.
- **`bool b = x == 0; return b;`** stores to a slot, `return x == 0;` does not. `x ? true : false` gives `setne` without the
  `xor eax, eax` of `x != 0`.
- **Only jump targets differ?** Then a statement is on the wrong side of the end of an `if` or a loop.
- **`100.0f / 512`** is folded, `100.0f / (real)k` with `long const k = 512` is not.
- **`f(255.0f * x->red)`** loads the constant first, `255.0f * (x->red)` the member: macros put parentheses around arguments.
- **`x % size`** uses `div` when either side is unsigned, which a `sizeof` in the expression is enough for.
- **`return a && b;`** makes a temporary set to 1 or 0. `if (a && b) return true; return false;` does not.
- **`real` results** are returned on the x87 stack. `fld`/`fmul` for a returned expression and `movss`/`mulss` for one that is
  stored are both normal.
- **`comiss` operand order** shows which side is which: `if (a > b)` loads `a`; `if (b < a)` loads `a` too, but `<=` and
  `>=` with `jb`/`jbe` differ. Try both spellings.
- **Overloads**: use `sqrt`, `fabs`, `sin` on `real`, not `sqrtf`. The SDK's C++ `math.h` has inline `float` versions, and
  calls to those are what the original has.
  A few places do call `fabsf`, `sqrtf`, `sinf` or `cosf` directly. The integer and `double` overload is `abs`.
- **Parentheses around a real argument matter**: `f(sine(x))` reuses the stack slot, `f((sine(x)))` pops and pushes it. So does
  `(a.x) - (b.x)`, which is what a macro makes of it.
- **`x + x`** is `addss`, `x * 2.0f` is `mulss`. `-x` is `0.0f - x`. `realcmp(x, 0.0f)` really subtracts zero.
- **Double literals** (`1.0` instead of `1.0f`) move the whole expression to x87: `fadd qword ptr`.
- **An assignment inside an expression** makes that operand go first: see `_random_range`.
- **Asm**: optimized-looking code in the middle of `/Od` code, such as packed SSE or values kept in registers, was `__asm`
  in the original. Write it as such.
- **Struct copies** (`*a = *b`) use `mov` through several registers, or `rep movsd` when large. Member by member copies of
  reals use `movss`.

## Literals and constants

- `__real@3f800000` in the original is a literal (`1.0f`).
- `data_XXXXXXXX` is something the linker map does not name: a `static` variable or constant. `real_math.h` defines several,
  such as `k_real_epsilon` and `k_pi`, and every file has its own copies. Use the constant, not a literal, when the original
  reads one.
- `tools/match.py` marks functions where only such names differ. Then `tools/name_statics.py` works out the names, and
  `python bootstrap.py` applies them.
- A number that happens to be an address, such as a string id, can show up as `data_XXXXXXXX` too. List it in `symbols.txt`
  as `constant 0xNUMBER object.obj`.
- Large tables that are the game's data, such as a font, do not go into the repository: list them under `extracted_data` in
  `config.json`, and `bootstrap.py` takes them from the executable. `"type": "word"` gives 16 bit numbers, `"long"` 32 bit ones. Mark tables without
  pointers `raw` in `symbols.txt`: a color such as `0x00FFFF00` also looks like an address.
- `array[i - 1]` compiles to a pointer that lies before the array. Mark such arrays with `from:0xN` in `symbols.txt`.
- The last variable or virtual table before another object's data seems larger than it is until `symbols.txt` has its size.
- The same static listed at two addresses is a mistake: one of the two hides that the code matches.
- A pointer into the middle of a variable only gets its name when `symbols.txt` has the variable's size.
- Before naming a new static, look for a variable of another file that contains its address: a debug switch or a setting that seems to be
  a file's own is often a member of `rasterizer_debug_options`, `stencilshadow_control` or `g_network_configuration`.

- A `static` variable whose value is not a compile-time constant gets a function `_$E21` that sets it. The compiler numbers
  these over the whole file, headers included. That is why `real_math.h` has all ten of its run-time constants, in order,
  even those nothing uses. The original had a precompiled header, so our objects have extra `_$E` functions.
- `static` variables inside a function are set the first time it runs, behind a guard variable.
- An `#include` that brings in variables with a run-time value adds `_$E` functions to the file. Only include such headers
  (`camera/observer.h`, for one) where the original has them.
- The linker map lists public names first and static functions under `Static symbols`. A function that is static there is
  `static` here, and has no prototype in a header. An `i` before the object's name marks an inline function.

## Flags

The game was built with debug information. It shows in functions with an aligned local, `__declspec(align(16))`: with `/Z7`
their prologue copies the return address to the new frame.

The user interface was built with `/Os` on top: calls clean up with `pop ecx`, and `eax` is used for everything. The paths are
in `source_cflags` in `config.json`. If a function there or elsewhere differs only in registers, check that first.

## C++

- An empty `if (flags & mask) { }` moves the compiler on by one register, one that loads a member through an index by two. A
  function that differs only in a register, with nothing else around, may have had a condition whose body is gone.
- `bool b = (x & 4) != 0;` is `neg / sbb / neg`, `bool const b = (x & 4) != 0;` and `return x ? true : false;` are `setne`.
- `x -= 1` on a `char` or `short` extends it first, `x--` does not.
- `f() ? a() : b();` with `void` calls stores a 0 after each call.
- `a = b = NULL` stores to `b`, reads it back and stores to `a`.
- Converting a `real` to `unsigned long` calls `__ftol2`, to `long` it is `cvttss2si`. From `unsigned long` it goes through `fild`.
- Static members and variables without an initializer can end up in another order than they are defined: try `= 0`.
- A local may have the name of its type, `creature_definition *creature_definition`: write the cast as `(::creature_definition *)`.
- When only `[ebp-N]` differs and `tools/slots.py --fit` has no answer for a group of similar locals, search for a whole scheme:
  put the names of many schemes through `slots.buckets()` at once, and keep those whose ranks have the original's order.
  `r_top`, `r_bot`, `r_final` and so on in `bitmap_expand` were found that way.
- `x += y` evaluates `y` first, `x = x + y` loads `x` first. `(x + 1) * x` and `x * (x + 1)` differ as well.
- A `real const` local is read from its slot, unlike an integer one, whose uses become literals.
- A local that sits after the locals of a loop although the whole function uses it was declared in a `{ }` block of its own.
- A `static const` table inside a function gets a section of its own, between the string literals. One outside of functions
  is with the other tables of the file.
- `byte unknown[]` in a structure on the stack brings a security cookie that `long unknown[]` does not.
- `(byte)(int)x` converts a `real` with `cvttss2si`, `(byte)x` calls `__ftol2`.
- `&array[i] + 1` is one `lea` with the size added, `&array[i + 1]` adds 1 to the index first.
- A local that only `sizeof` uses still takes its space on the stack.
- An array of structs that contain a `char` array gets the security cookie, an array of `pixel32` of the same size does not.
- The mangled name says how a method is declared: access, `static`, `virtual` and `const`. `tools/match.py` shows it, and
  `llvm-undname` or `undname` spells it out.
- `__ehhandler$name` exists when a function has objects to destroy, such as a `c_profile_section_scoped`, or uses `new`. It
  matches by itself once the function does. The ordinary report compares its exception table by name. TU 1.5 also
  [checks the contents](#c-exception-cleanup).
- Implicit destructors do not store the virtual table pointer again. If the original does, the destructor was written out.
- With `/GS`, the cookie is placed just before the first array of its scope, so other variables can be nearer to `ebp`.
- `/GS` does not see an array inside an anonymous union. If the original has a cookie where ours has none, or has it on the other
  side of a structure, the union had a name or was not there.
- `QBM` in a mangled name is a parameter written `real const x[]`, `PBM` is `real const *x`. `char x[][64]` and `char (*x)[64]`
  differ in the same way. The first declaration decides, usually the one in the header.
- `f((a->b))` with a `real` argument is `push ecx / movss [esp]`, `f(a->b)` is `mov / push`. Macros that put parentheses around
  an argument show that way, and those that do not: `ABS(a < b ? c : d)` compares the wrong thing in the original.
- `(x) * (x)` loads the second index after the first value, `x * x` loads both first. It points to a squaring macro.
- `if (x) { } else { break; }` has one jump more than `if (!x) break;`.
- `i < NUMBEROF(x)` with a `long` counter is `jae`. `jge` means that the bound was an enumerator.
- `BOOL b = x != y ? true : false;` is `setne / movzx`, without the `?:` it is `xor / setne`.
- `for (long i = 0, count = f(); ...)` stores `i` before the call.
- Counters of two loops that lie in reverse order were declared at the top of the block, not in the `for`.
- `new t_type[n]` of a plain type calls `??_U` only when `<new>` is included, `??2` otherwise. `delete[]` is the same.
- An unused `static` function is left out of the object, even with `/Od`.
- `static` variables with an initializer inside of a function are laid out in reverse order, those of the file in their own.
- When a table is initialized at run time, a member without a value is cleared through a register, one with an explicit 0 with an
  immediate, and padding not at all.
- `if ((x -= y) < 0.0f)` loads `x` and the constant into registers. As two statements it compares `x` in memory. The same holds
  for `+=` and for `FLOOR(member, constant)` against `MAX(member, constant)`.
- `bool b = p && q;` uses a dword temporary, `bool const b = p && q;` and `p && q ? true : false` a byte one. `||`, `>` and `>=`
  on reals are the same. `bool const b = x == y;` is `cmp / sete`, without `const` it is `sub / neg / sbb / inc`.
- An argument with `? :`, `&&` or `||` is computed into a temporary before any argument is pushed. A call that returns a structure
  goes before the arguments to its right.
- `x++` on a bit-field or a `byte` works in the byte register, `x += 1` extends it first.
- `FLAG_RANGE(0, n - 1)` loads the shift count before the 1, `MASK(n)` after it.
- `!realcmp(a, b)` and `!_realcmp(a, b, e)` give `fld / fcomip / jbe`, `fabs(a - b) >= e` has one more `fxch`.
- `!(x < a || x > b)` has two jumps to one exit that are both `ja`, `x >= a && x <= b` has a `jb`.
- `if (a || b) { } else if (c)` is a short `jne` to a lone `jmp`. `if (x != A && x != B) { } else` is `je / je / jmp` and looks like
  a `switch`. A real `switch` copies its value to a temporary and tests the cases in order of value.
- A variable declared directly in the body of a `switch` gets its slot before those in the blocks of the cases.
- `if (a) { } else { ... }` and `if (a) return; ...` can have the same jumps, but the locals of the rest are in other scopes.
- Several conditions that all jump to one exit with a single store before it were a `goto`.
- A gap of 4 or 8 bytes between two structures on the stack can mean that both are members of a larger one.
- A structure of four bytes is copied as one dword, one of three as a word and a byte.
- `array_of_member_pointers[i] != NULL` compares with -1. A member pointer as a template argument is mangled as its offset.
- `x == 0 ? A : B` with constants that differ by 1 is `setne` and an `add`: two string ids in a row show up like that.
- `0.05f * 0.05f` is not `0.0025f`: the last bit differs. `24.75f * _pi / 180.0f` and `0.55f * _pi / 4.0f` differ as well.
- A function that returns a structure must be declared after the whole structure, or its calls get a hidden pointer.
- The number in `?name@?BB@??function@@...` counts the scopes before the variable, so a missing `{ }` shows in the name.
- Which header a run-time constant is in shows in `_$E21`, `_$E23`, ...: three times degrees (70, 1 and 110) is
  `camera/observer.h`, a division for the speed of sound is `sound/sound_manager_internals.h`.
- A public `bool` in `.data` starts as `true`. A read of the executable settles it.
- `static unsigned long const x = { value };` is read from memory, `= value;` becomes a literal.
- `x[i][j]++` and `x[i][j] += 1` differ: the second computes the address twice.
- `if (!flag && enumerator)` turns `!flag` into a value first, `if (!flag && enumerator != 0)` has a plain `test / jne`.
- `c > 1 ? NULL : &variable` is `setg / dec / and reg, offset variable`. That address only gets a name with the variable's size.
- An empty `if` on two integers moves the register choice on, one on reals or a statement without effect does not.
- An empty `if (x) { }` also moves on the scope numbers in the names of the static locals after it (`?event@?GM@??...`).
- `mov eax, [x]` followed by `mov [x], eax` on one stack slot is a variable that is assigned to itself: `a = a = f()`, or `a += 0`.
- A virtual call on a pointer that a function returns, `f()->g()`, keeps the pointer in a temporary, which looks like a named local.
- An index that is computed before the arguments of a call are pushed was a named variable.
- `__FILE__` keeps the slashes of the `#include`, and the first `#include` of a header decides, even one inside another header. The
  asserts of the Havok headers show which way it was.
- Bungie's Havok differs from SDK 2.3.0 in places. `physics/havok_math.h`, `havok_referenced_object.h`, `havok_material.h`,
  `havok_shape_collection.h` and `havok_memory_interface.h` take the place of SDK headers through their include guards, so they have to come
  before any SDK header. Included too late they do nothing, and there is no error.
- In functions with an exception handler and aligned locals (`hkVector4`), the slots follow the order of declaration, not the hash.

## Asserts

`match_assert(THIS_FILE, line, expression)` with the original line. The expression becomes a string, so its spacing has to be
the original's. The kinds:

| Macro | In the original |
|---|---|
| `match_assert` | `push 1` before the line number; the string is the expression |
| `match_warn` | `push 0` instead |
| `match_vassert`, `match_vwarn` | the message comes from a call, usually `csnzprintf(temporary, sizeof(temporary), "...", ...)` |

String symbols such as `??_C@_0CD@LCFGIGOK@...bitstream?4c@` are cut short: that file is `bitstream.cpp`. The field after `_0`
is the length (`CD` is 35, with the terminator).

In headers the file is `..\..\source\math\real_math.h`.

## Style

- Tabs, braces on their own lines, `real` rather than `float`, `type const *name`.
- `NULL`, `NONE`, `true`, `false`. No `nullptr`, `auto` or anything newer than C++98.
- Code should read as if Bungie wrote it. No `goto`, casts or asm just to force a match, unless the original clearly has
  them. A clean function at 99% is better than an ugly one at 100%: leave it and say why.
- Comments only where something is not obvious, such as a bug of the original or an odd construct that has to stay. No
  addresses, sizes or match percentages.
- Files are divided by markers, in this order: `/* ---------- headers */`, `constants`, `macros`, `forward declarations`, `types`,
  `prototypes`, `globals`, `private code`, `public code`, or just `code` where the original mixes the two. Functions keep the original's order.
- A type is defined once, in the header of the file it belongs to. The same goes for constants, prototypes and `extern`s.
- `THIS_FILE` holds the path for the asserts of a `.cpp`.
- Use the accessors instead of casts: `object_get`, `unit_get`, `actor_get`, `player_get`, `tag_get`, `TAG_BLOCK_GET_ELEMENT`, `TEST_BIT`.
- Events are logged with `NETWORK_EVENT(_network_event_level_error, ("transport: error %ld", error));`. This compiler has no macros with a
  variable number of arguments, hence the second pair of parentheses.

## Names

Where a name comes from, best first:

1. An assert, a string or the linker map of this build.
2. The same function or structure in Halo 3 or Halo 1, when its use, type and neighbours agree.
3. What the code does with it. Say what a variable holds, not only its type.

- A name that fits the stack slot is not proof. Compare it with the value the variable gets.
- Names of locals decide the order on the stack; those of parameters, members, constants and static functions change nothing.
- A member that nothing reads and no other game explains stays `unknown` with its offset, `long unknown14;`. Keep its element type: an array of
  `char` or `byte` gives functions that have the structure on the stack a security cookie, an array of `long` does not.

## The profile version

It is compiled from the same source with `/O2 /Gz` and without `DEBUG`. The symbols version has to stay at 100%, so what
differs between the two is under `#ifdef DEBUG` or in a macro. Look at the symbols version first: it shows the statements that
the optimizer hides.

- **Accessors are macros.** `DATUM_GET`, `tag_get`, `object_get`, `TAG_BLOCK_GET_ELEMENT` and `global_scenario_get` read the
  memory directly instead of calling a function that checks the index. The header defines the macro under `#ifndef DEBUG`;
  the prototype and the function are under `#ifdef DEBUG`.
- **Allocations don't say where they were made.** `data_new`, `lruv_new`, `UI_NEW` and others drop the file and line.
- **Asserts are gone**, and so are the variables and calls that only they use.
- **`inline` matters.** `f i` in the maps marks a function that was `inline`. The source has to say so for the same functions.
  Functions of other files are only inlined when they are in a header.
- **Every function is `__stdcall`** (`/Gz`), which is `@@YG` in its name. `@@YA` means that the source says `__cdecl`.
- **`interface` is compiled for size** (`/O2 /Os`): `push 4` / `pop eax` instead of `mov eax, 4`.
- **Stack frames of 100 bytes and more** start with a call to `__alloca_probe` (`/Gs100`).

## When only the optimized build differs

Found while matching the last functions of the profile builds. None of this is visible in the unoptimized code.

- **Order of operands and calls.** The optimizer sorts them by numbers that depend on everything it has seen in the function: written locals, blocks, casts, parentheses around float expressions, every
  distinct member path of a global. One nested structure, an array instead of two members, an array initializer or a point instead of two reals can be the whole difference.
- **A NULL test too few or too many.** Once a pointer has been written through, cl knows that it is not NULL and drops later tests of it, also around a loop, if that holds for every assignment that reaches the
  test. If the original has the test, look at the jumps of the loop: one case of a `switch` in a `while` that ends in `continue` instead of `break` makes cl forget it, with no other trace in the code
  (`build_pixel_shader_combiners` of the old shader builder).
- **`static __declspec(align(16))`.** One aligned variable in a function, even a `static` one that needs no room on the stack, makes cl reserve the second frame register that aligned locals would need. Nothing
  is realigned, but on the Xbox the function has a frame pointer although the others have none, and in the Windows programs it never uses `ebx`, so that `this` goes to the stack. An inlined function hands this on
  to its caller: `blend_pixel32s` does it to `c_function_definition::evaluate_color`.
- **Declarations.** The number of declarations in front of a function matters too, modulo 64 for some decisions and modulo 65536 for others. The original was compiled with a precompiled header whose contents
  are not known, so a few files have an include that only brings the right number. Such an include is not evidence for the original's.
  Measured with 0 to 63 dummies in front of a function: a member counts, an enum counts like each of its constants, and so does every header file that is included for the first time (a class that moves
  from its own header into another one saves one). A macro does not. So a count constant that nobody uses (`NUMBER_OF_..._FLAGS`) can be the one too many.
- **The common precompiled header.** The libraries of September 2004 had one, made by `headers.cpp`, and our build does not use it. What is known:
  - The map of Sep 15 has `headers.obj` with the initializers `_$E1` to `_$E19` of `math/real_math.h`'s ten run-time constants, and 167 objects whose own initializers begin with `_$E21`. Those that begin with 9
    or 17 use `k_full_circle` or `k_golden_ratio`, and an object repeats the initializer of a constant that it uses. May 2003 has `cseries/headers.cpp`.
  - The Windows programs have the whole block of these constants once (blam, tool) or twice (sapien, guerilla). An ordinary header would leave it in every object that includes it.
  - `cseries/cseries.h` and `math/real_math.h` are inside. The objects show it: cl puts the inline functions of such a header where they are first needed, those of other headers first. `scenario/wind.cpp` and
    `sound/game_sound_definitions.cpp` have the original's order only this way. Outside are, by the same test, `math/random_math.h`, `math/color_math.h`, `cseries/profile.h`, `cseries/async.h`, `memory/data.h`,
    `memory/static_arrays.h` and the headers of the game, and `real_to_long_round`, `_floor`, `_ceiling` and `_chop`, which were not in `real_math.h`. The physics files had Havok's headers up to `hkRigidBody.h` in theirs.
  - It is worth 21 declarations more than our two headers, modulo 64: with 21 dummies in it, and with no other number from 0 to 63, 16 functions of 15 files in blam were exact at once. The dummies are a measurement, no
    source. The missing declarations are not known. By the lines of its assertions the original's `real_math.h` has about 500 lines before `uniform_cubic_spline` that ours lacks, and inline functions that nobody calls
    leave no name. The five that only May 2003 has are worth 19, which proves nothing. `cseries/cseries_windows.h` and the headers of Windows are not among them: files that include them need the same 21.
  - Some of the missing declarations are the limits. A tag block keeps the text of its maximum with all macros replaced, and the programs have `SHORT_MAX`, `UNSIGNED_SHORT_MAX`, `LONG_MAX`, `LONG_BITS` and
    `LONG_BITS_BITS` there, so these five were enumerators, as in our `cseries.h` of May 2003, and not macros. `LONG_MAX` also shows that `limits.h` did not stand between them and `game/game_globals.cpp`. Assertions
    keep a macro's name in any case and prove nothing. The vector macro was `((((bit_count)+(LONG_BITS-1))>>LONG_BITS_BITS))`. Written so in the place of the macros it costs blam 44 functions (84,755 bytes)
    with these five and 53 (96,174 bytes) with the whole family of twelve (`CHAR_`, `SHORT_` and `LONG_` with `MIN`, `MAX` and `BITS`, the unsigned ones), because every file was matched without them. Until the
    header is complete they stay macros, but ten files that lose nothing by it define `LIMITS_ARE_ENUMERATORS` in front of `cseries.h` and see them as enumerators. `ai/sector.cpp` would lose
    `create_pathfinding_data` (4,334 bytes; with 10, 14, 15 or 19 declarations more, among others, it would not, but none are known), so only its strings (three) still differ in `tools/check_tag_definitions.py`. The tenth
    file is `tool/lightmaps/texture_atlas.cpp`: its write_out_radiance_bitmap needs their declarations, for which it used to include `sine_table.h` without any use of it.
  - Switched on with the 21 it wins none of the functions still open and loses about 45,000 bytes in each Windows program, nearly all in `animations/animation_compute_orientations.cpp`, because our files were
    matched without it. Without the 21, more files lose. So it is right for the original and of no use before its declarations are known.
  - A second scan compared the order of the functions of all 820 game files of blam. The best list found puts 251 functions more in their place (77 files better, 41 worse): our two headers, then `physics/havok_memory_interface.h`,
    `havok_referenced_object.h`, `havok_math.h`, `havok_material.h` and `havok_shape_collection.h`, then of Havok `hkRigidBody.h`, `hkWorld.h` and the box, sphere, triangle, capsule, transform and list shapes. The five headers that
    Bungie changed have to come first: over the 58 files with Havok they are worth about 60 places more than `havok_math.h` alone. This is the best fit of the lists tried, no proof.
  - The same scan puts outside `physics/havok_component.h`, `physics/physics_model_definitions.h`, the constraints of Havok, `animations/animation_id.h` and `interface/user_interface_widget.h`, and agrees on `random_math.h` and
    `profile.h`. `color_math.h`, `async.h`, `data.h` and `static_arrays.h` made no file worse there, 60 files each, so for these four that scan has no evidence.
  - Open is `hkWorld.h`: `physics/havok_component.cpp` and `havok_listeners.cpp` speak for it, `havok_utilities.cpp` against it.
  - With that list, and without the 21 declarations, blam wins three functions (1.3 KB: `build_shape_display`, `calculate_rigid_body_index_from_node_index`, `scale_real_decibel`) and loses 78 KB in about 60 others. `havok_dump_polygons`
    is equal with `hkRigidBody.h` but not with the whole list. `havok_dump.cpp`, `havok_shapes.cpp`, `physics_model_definitions.cpp` and `game_sound_definitions.cpp` therefore make a precompiled header of their own today. Three files do not compile with the list, because `physics/havok_tag_shapes.h` replaces shapes of the SDK.
  - Not explained by any header, switch or debug format tried: where several functions wait for a callee, the original often has a caller right behind it, ours after all the others, as in `visibility/visibility_test.cpp`. For cl 14 the cause is known since 2026-12-27: the amount of code in front of the inline functions in the precompiled header, see [vista_2007.md](vista_2007.md).
- **What lies behind differences in registers and slots** when the instructions are right. Found with a search that varies the structure of the source, not single expressions; each of these had withstood hundreds to thousands of variants:
  - *A local whose address went to a function lives until the last call in its block*, because that call could still use it. In `actor_move_calculate_directional_flying_movement` one vector is declared outside the block between
    `profile_enter` and `profile_exit`: then `profile_exit` keeps its slot taken.
  - *The same code twice.* cl joins equal ends of blocks last of all, so a comparison written in two cases of a `switch` is one in the code, but its registers were chosen for two (`get_cell_click_character`).
  - *The order of two stores.* `geometry_section_add_resource` aligns the offset before it stores the alignment. The other way round a constant did not get a register.
  - *A test whose results are the same* (`if (x) return x; return NULL;` in an inline function) leaves no code, but separates blocks (`source_depot_build_changelist_text`).
  - *A local of an inline function* counts among the locals of its caller even when it leaves no code. `return` from both branches instead of one local for the result put two slots of `update_potentially_audible_looping_sound` right.
  - *What stands outside a block.* In `hud_messaging_render` one pointer is declared before the block that draws; that alone put the order of three instructions right.
  - *A value that is computed in one step and tested in the next*, with the condition asked twice (`tag_file_get_file_reference`).
- **Stack slots follow a rule.** It gives the places of all locals in 344 of 344 small functions made to test it: with one size and several, blocks inside blocks, loops, an exception handler. In them every local has its
  address passed to a call.
  1. The locals are put in order of size, small ones first; those of one size by the number of their references, many first; then by first use.
  2. In that order each one looks for a place to share: the last one so far whose locals are all in blocks that do not overlap with its own, and that is at least half as large as the local. If there is none it gets a
     new place. Blocks inside the same loop count as overlapping. A smaller local lies at the end of the place that is nearer to `ebp`.
  3. If all places together have more than 128 bytes, a quicksort orders them by references divided by size, the highest nearest to `ebp`. It is the plain one of Kernighan and Ritchie, with the middle one,
     `(low + high) / 2`, as pivot. It is not stable: places with the same quotient end up in an order that depends on the whole list.

  What follows from it:
  - Names do not matter, and declarations only as far as they move the first use. The block does matter: it decides what a local can share a place with.
  - Two `long`s that are one `long_point2d` are one local of 8 bytes. That was the last difference of `c_texture_chart_subchart::reduce`.
  - One place more or fewer, anywhere, can turn places with the same quotient.
  - Code that can never run, parameters and locals that stay in registers do not count.

  In real functions the difficulty is the number of references: usually it is that of the final code, but references that vanish later count too. Scalars that are only spilled share a place by lifetime instead of by block. With
  the visible references the rule gives all places of `compute_light_probe` (31 locals); for `update_potentially_audible_looping_sound` counts that lie near the visible ones explain 25 of 25 measured orders.
  If no counts explain the order, the *places* are read wrongly: smaller locals lie at the end nearer to `ebp`, so what looks like two neighbouring places of 40 bytes can be one of 80 whose largest local is the only one
  that starts at the lower address. In `compute_light_probe` that was a `filename[80]` in a block of its own, taken for a `filename[40]` beside the ray.
- **Two causes at once.** In `animations/animation_compute_orientations.cpp` 32 of 60 template instances differed. The order of the x87 products came from parentheses around a whole sum, `real dot = (a + b + c + d);`, in
  a helper that is inlined earlier; the order of two loads came from the number of declarations modulo 64 (a variable, a parameter, a local and an enum constant count one each). Either fix alone looked useless. Add 0 to 63
  `extern int dummy_N;` first to see which differences move with the number, and look for the cause of the others separately. Putting the functions into the order of their assertions' line numbers can bring the right number.
- **`[base + index]` or `[index + base]`** (optimized) can depend on how many temporaries and dead assignments the whole function has, at any place, also
  after the instruction. Declarations in front of the function, empty `if`s and assertions that are always true do not count. In
  merge_radiance_bitmaps it takes 60: unused locals, inline functions in a branch that is never taken (`if (false)`), sums in steps. A header
  function in the object that nothing calls is a hint at such a branch.
- **Code that depends on `DEBUG`.** Helpers that are macros in one build and functions in the other, counters and variables that only assertions use.
- **Jumps that cost nothing unoptimized**: a common `done:` label, a missing `break` in the last case, a block of its own around a few statements.
- **A call where the original inlines** can mean that another function is missing. In `guerilla/structured_resource.cpp` (cl 13.00.9466, `/O2`) the first function of the object that uses
  `_bstr_t::operator const char*` calls it, and every later one inlines it. "First" is the order in which cl compiles them: functions defined outside a class before those defined inside. In the original all of
  them inline it and the map does not have the operator, so the first user was a function that the linker dropped. An unused `static` or `inline` function does not count, because cl does not compile it.
- **The order of the tables in the original tells their order in the source.** cl 13.10 writes the initialized variables of a file in the order of their definitions, but each one after those that it points to and that
  the same file defines, depth first. Two tables that point to each other show which one stood first: the kill trigger volumes of a scenario come before the trigger volumes. Variables with a constructor come last.
  Seen in scenario/scenario_definitions.cpp only; its scenario_tags_v2 stands behind even those in the original, which is not explained.
- **The order of the functions in the original tells which of them are inline.** cl 13.10 puts the callees of ordinary functions *before* their callers. Virtual functions defined in their class, and everything
  inline that only they use, come at the end instead, each one *before* its callees. Functions of one file that follow their caller in the map are therefore inline: members defined in the class, `inline` functions,
  templates. Written like that, cl also inlines the same calls as the original. In `sapien/sphere_tree_test_game_view_message_handler.cpp` this alone solved three functions, and the others needed only small changes.
- **A table that nothing uses brings its enumerators.** `scenario/scenario_definitions.cpp` lacked three tables, and with them `create_objects` differed in one register. May 2003 has two enumerations that belong to two of the
  tables, `NUMBER_OF_SCENARIO_FUNCTION_FLAGS` and `NUMBER_OF_SCENARIO_FUNCTION_BOUNDS_MODES`; with these it is equal. That Sep 27 still had them is inferred from that.
  It is no rule: the unused tables of `object_definitions.cpp`, `character_definitions.cpp`, `squads.cpp` and `ai_scenario_definitions.cpp` cost nothing alone, and with their enumerators in the headers exact functions are lost.
- **Numbers that look like addresses.** The splitter can take a constant for a pointer; `constant 0x... object.obj` in `symbols.txt` corrects that. `tools/check_data.py` compares tables and start values, which the
  comparison of functions does not cover.

## Working on May 2003

`may03` is unoptimized like `symbols`, so nearly everything in this guide applies. What is different:

- The compiler is cl 13.00.9466. It rejects `= {}`, `long long` and `ULL`.
- `wchar_t` is `unsigned short`, `interface` is not compiled for size. `config.json` has the evidence.
- Assertions name their file as `\\prophets\\source\\...` instead of `\\halo2\\source\\...`: see `THIS_FILE`.
- The few objects of the executable itself (`executable` in `config.json`) have `/RTC1`: their locals lie in order of declaration, not by hash.
- The map has no static functions. One that `symbols.txt` does not name is called `sub_XXXXXXXX`: add `name = 0xADDRESS object.obj`, with
  the mangled name, and run `python bootstrap.py`. `python tools/name_statics.py -v may03` names variables from functions that match.

What helped most:

- **Empty `if`s and registers**: `if (!local) {}` uses up one register, `if (p->member) {}` two. 2004 or Halo 1 often show what stood there.
- **Data in the middle of a structure** shows as `data_XXXXXXXX` until the structure has its `size:` in `symbols.txt`. A number that only
  looks like an address needs `constant 0x... object.obj`.
- **`*(c ? p : q)`** has one pointer temporary less than `c ? *p : *q`.
- **`dist < x * 2.0`** ends in `fcompp`, `dist < x * 2.0f` in `fcomp [mem]`.
- **A local declared in a `case` without braces** belongs to the scope of the `switch`, after those of the function.
- **A local with the name of its type** (`weapon *weapon`) needs `struct weapon` for the type from there on.
- **Script globals**: the table in `hs/hs_globals_external.cpp` names many variables and members, with their types.

About 135 files no longer exist in 2004, and many of those come from **Halo 1**: `actor_type_*`, `particles`, `model_animations`,
`physics`, the `hud_*` files, the network managers. Two references helped with them:

- [The Halo 1 decomp](https://github.com/punpckhdq/halo) has source for 75 of them.
- The `.pdb` of the Halo PC trial (`01.00.00.0578`) has the original structures, parameters and local variables. More than 1,700 functions
  of May 2003 have the same name there. That build is optimized: variables the compiler removed are missing.

```shell
python tools/read_pdb.py halo.pdb type particle_datum      # members with their offsets
python tools/read_pdb.py halo.pdb function particle_new    # parameters and locals
python tools/read_pdb.py halo.pdb file particles.c         # all functions of a file
```
