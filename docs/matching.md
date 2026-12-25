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
  matches by itself once the function does. Its exception table is compared by name only, not by content.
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
- `!realcmp(a, b)` and `!realcmp_epsilon(a, b, e)` give `fld / fcomip / jbe`, `fabs(a - b) >= e` has one more `fxch`.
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
- **Declarations.** The number of declarations in front of a function matters too, modulo 64 for some decisions and modulo 65536 for others. The original was compiled with a precompiled header whose contents
  are not known, so a few files have an include that only brings the right number. Such an include is not evidence for the original's.
- **Code that depends on `DEBUG`.** Helpers that are macros in one build and functions in the other, counters and variables that only assertions use.
- **Jumps that cost nothing unoptimized**: a common `done:` label, a missing `break` in the last case, a block of its own around a few statements.
- **Numbers that look like addresses.** The splitter can take a constant for a pointer; `constant 0x... object.obj` in `symbols.txt` corrects that. `tools/check_data.py` compares tables and start values, which the
  comparison of functions does not cover.
