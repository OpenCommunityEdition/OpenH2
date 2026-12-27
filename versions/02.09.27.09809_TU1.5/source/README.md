# TU 1.5 Debug

This source targets the March 20, 2007 Xbox build. The reference is
the local `halo2debug.xbe`. Its banner identifies `02.09.27.09809` Debug
and the build time `20:14:28`. Its assertions use `\halo2\main\source`.

**The [reconstructed map](../../../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/map.txt)
is a byte-for-byte copy of `halo2debug.map` generated with Claude Opus 5.6.**
No original linker map or matching PDB is available. Some names were transferred
between Debug databases. A matching IDA label can come from the same transfer.
Treat names, function limits, library assignments and the set of objects as
provisional. The input hashes pin the two files used by bootstrap. The link
timestamp alone cannot authenticate the map.

The [build checks](#checking-the-build) reproduce all 26,662 identified
functions in 810 objects. The [coverage limits](#coverage-limits) explain
which parts of the executable the comparison can establish.

The embedded PE debug directory identifies `halo2debug.pdb` by its
CodeView `RSDS` GUID `5785E436-32E7-4BE8-986C-B1DE401CB2C6` and age **11**
(decimal). Check both values before using a PDB to identify a function.
The earlier Xbox Debug builds use the same filename with different GUIDs.
The March executable has no COFF symbol or line-number records.

## Source and comparison

The [object list](../../../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/objects.json)
records 810 expected source paths. All have translation units in this tree.
Bootstrap includes every target object in the comparison. The build uses
the same VC7.1 compiler and local SDK directories as the 2004 builds.

This tree comes from the TU 1.5 work in an OpenH2 checkout based on
[`9a07a07`](https://github.com/OpenCommunityEdition/OpenH2/tree/9a07a072b839075a11beae07c982b2b3e20f3765).
Its initial 799 translation units and their headers come from the
September 15 symbols tree, which retains assertions and debug accessors.
The September 27 tree at the same revision supplied later changes, including
the game-save callbacks, weather random-number calls and the clan cache.
TU-specific corrections include the build banner, version 41 network
configuration and multiplayer tag adjustments. Bootstrap extracts the embedded
arrays, scenario records, campaign names and localized matchmaking text from
the local Debug XBE. The generated includes stay under `build/`.

### Relationship to September 27

The [September 27 source](../../02.09.27.09809/source) also builds four Windows
programs. To review its changes from the first Vista targets to the migration
baseline, run `git log 3ea5a5f9^..a5a6a1f2 -- versions/02.09.27.09809`.
Two commits in that range touched September 27: `4b84dfe4` recovered names and
corrected declarations, and `922b8eff` removed duplicate prototypes. Of the
459 paths in their combined diff, 188 have the same relative path here.
The initial migration changed declarations or names in 144 of those files. In
the other 44, the TU source already agreed or lacked the affected code.
Related declarations, callers and earlier name recoveries account for 38
more files. These counts exclude whitespace changes and the later pass
over the names recovered in `dc1910ea` and `dc01377e`.

The Xbox code uses the recovered names where the definitions agree. For
example, [geometry parts](geometry/geometry_definitions_new.h) and their
[rendering code](rasterizer/xbox/rasterizer_xbox_visible_section.cpp) both
use `indices_start_index` and `indices_length`. The [level records](main/level_definitions.h)
share `e_scenario_type` with the scenario code and retain the March layout.
The header forward-declares that enum. Including `scenario/scenario.h`
there brings 84 bytes of unused math constants into `level_definitions.obj`.
The TU controller assertion keeps its own line number, 1193.

The Vista tools supply local and member names in both September trees.
For example, [`c_havok_component::c_constraint::render_debug`](physics/havok_component.cpp)
uses `constraint_position_a` and `constraint_position_b` for the two transformed
pivots. Windows editors and tag builders have no corresponding Xbox runtime
code here.

The bodies of [`game_engine_update_performance_throttles`](game/game_engine.cpp)
and [`player_effect_clear_initial_screen_fade`](effects/player_effects.cpp)
agree with September 27. Their names are in `symbols.txt` because the
reconstructed map omits both starts. No other TU file calls the fade routine.
Adding its prototype to `player_effects.h` reverses two loads in `game_options_match`
and changes the stack slots in `unit_euler_axis_buildplan` with VC7.1.

The [rasterizer debug header](rasterizer/rasterizer_debug.h) uses `p0` and
`p1` in `rasterizer_debug_line_screenspace`. The
[Xbox implementation](rasterizer/xbox/rasterizer_xbox_debug.cpp) names both
in its assertion at line 255. The September 27 header uses `point0` and
`point1`, as does the Windows implementation.

One change spans two structures. The 64-byte cluster bit vector now starts
[`s_visible_items`](visibility/visibility_collection.h). The compiled type
records put it at byte 544 of `c_visibility_collection`, with the subpart bit
vector at byte 608, as before. The enclosing object still takes 10,980 bytes.

### Checking the build

The shared object names establish a starting point. Check individual functions,
assertion line numbers and static data against this build before relying on them.
The [setup guide](../../../docs/setup.md#xbox-tu-15-debug) lists the required
XBE and SDKs. Run these commands from the repository root:

```sh
python bootstrap.py --orig "path/to/Halo 2 (Debug 02.09.27.09809)"
ninja tu15_debug
ninja progress
python tools/progress.py --built tu15_debug --verify
python tools/check_data.py -v tu15_debug
python tools/check_data.py -v tu15_debug --all-symbols
python tools/check_unwind.py -v tu15_debug
python tools/match.py -v tu15_debug math/integer_math.cpp
```

With only the Xbox headers, use the
[partial comparison](../../../docs/matching.md#tu-15-debug). The 45 Havok
consumers and `memory/rockall_heap.cpp` remain in the totals. Rebuild with
the matching dependencies before drawing conclusions about those units.

The clean VC7.1 build emits warnings. In particular, C4731 flags `ebx` in
the [quaternion interpolation code](animations/codecs/compression_tools.h)
when it is inlined into animation decompression. The same assembly occurs
in both 2004 trees. The affected TU functions match the XBE. Other warnings
include UI constructors passing `this`, a rasterizer filter comparison and
legacy C declarations and return types in the TIFF build.

Use raw call destinations, assertion text, pointer tables and compiled code to
check the assignment. `verify_split.py` checks that the split bytes and
relocations reproduce the executable. A call to the wrong function plus an
offset can reproduce the same bytes. `python tools/progress.py --built tu15_debug --verify`
checks the name and size of every reported function against the split,
including missing bodies. It also checks the references emitted by the
compiler for the reported matches.

The exact contents of the original precompiled header are unknown. VC7.1 can
schedule independent loads differently when the declarations above a function
change. This tree includes C++98 layout checks at several boundaries where
Xbox allocations, field accesses or tables establish the sizes. For example,
[`game_options_match`](game/game.cpp) reads the local machine flag at `0x2CC`
and steps between players by `0xE4`. The checkpoint code calls it when
comparing a saved header with the current game. The checks document the
reconstructed layouts and can also affect instruction order. Their spelling
and placement are reconstruction choices.

The [AI diagnostics](ai/ai_debug.cpp) reproduce all 93 functions with
optimization off in the implementation section. The
[shared map lookup](cache/cache_files_windows.cpp) uses `__declspec(noinline)`.
The XBE calls `cached_map_file_get_shared` at `0x003987F0` from
`cached_map_files_open_all`. Its 46-byte body survives as a separate routine.
These directives describe the observed code generation. The inline assembly
in [`matrix4x3_transform_points`](math/matrix_math.cpp),
[`sh_dot_order3`](math/spherical_harmonics.cpp) and
[`blend_pixel32s`](math/function_definitions.cpp) comes from the September 27 tree.

Definition order also affects this compiler. For example, grouping the
[Havok culling routines](physics/havok.cpp) with
`havok_make_space_for_connected_rigid_bodies` puts the reclaim level in
`ebx` in the filter and its caller. Moving the same bodies earlier in the
file puts the level on the stack. This tree puts `calculate_constraint_transforms`
before `calculate_rigid_body_index_from_node_index` in
[`havok_component.cpp`](physics/havok_component.cpp) and `is_key_alive` next
to `getChildShape` in [`havok_shapes.cpp`](physics/havok_shapes.cpp). The
placement of the [graph-change handler](animations/animation_manager.cpp)
after its caller also affects register use. These choices reproduce the
instructions. The original source order remains uncertain. Keep the assertion
line numbers from the XBE even where they run out of order.

The data comparison uses the rebuilt object's type records to check the
range assigned to each variable. For example, the XBE contains all 19
[animation cache statistic names](cache/xbox_animation_cache.cpp), including
the last two for locked pages and efficiency. The constructor of the
[storage interface](networking/logic/storage/network_storage_item.cpp)
clears three more 32-bit fields after the first 48 bytes. Both complete ranges
are part of the comparison.

The [exception cleanup check](../../../docs/matching.md#c-exception-cleanup)
covers 1,499 game handlers and 3,228 cleanup routines, including 44,714 bytes
outside the named function totals. For example, in
[`build_rigid_body`](physics/havok_component.cpp), the body transform and the
Debug matrix used to check the phantom transform have separate lifetimes.
This lets the compiler share their stack space. The destructor action at
`0x006A1760` refers to the same `hkRigidBodyCinfo` as the constructor.

## Linked libraries

The XBE records Xbox SDK build 5849. It also contains linked Havok and
Rockall code. The original game objects call those routines, and some
header functions appear in the game objects themselves. Follow the
[SDK setup guide](../../../docs/setup.md) to supply the declarations,
layouts and inline code required by the compiler. The named game
libraries in `config.json` define the extent of the source comparison.

- In [`havok_dispose_object_rigid_bodies`](physics/havok.cpp), the
  `deletion_iterations==0` assertion runs before the three-pass limit.
  The call at `0x0031AC70` passes a `0.01f` step and its inverse to
  `hkWorld::simulate` at `0x005DC010`. That routine calls collision
  detection and then integration with the same world and step.
- The [runtime pool](physics/havok_runtime_pool.cpp) calls the four
  page and allocation tracking helpers out of line. Compiling them with
  `inline` reproduces these calls. The memory statistics loops use 53
  class records, each 36 bytes, followed by an empty record.
- Both [Rockall heap wrappers](memory/rockall_heap.cpp) pass the same
  small-cache, large-cache and page-size tables to `ROCKALL_FRONT_END`
  at `0x006126D0`. The fixed back end reserves its first 4 KiB page
  for bookkeeping. Its constructor calls the linked base constructor
  at `0x00611A80` and then installs the game's own virtual table.

The fixed and capped back ends were exercised with synthetic allocations,
including page reuse, alignment, allocation failure and the size cap. The
world teardown check covered twelve combinations of pass count and object
count. These x86 tests ran the linked Xbox routines with the page allocator,
game iterators, collision and integration calls simulated.

These calls and tables can be checked without the SDKs. Compiling a
procedure in isolation can also confirm its arithmetic, but can change
how VC7.1 passes arguments to other local functions. Only complete
objects count toward the project comparison.

## Examples to check

- [`scenario_tags_fixup`](scenario/scenario.cpp) calls the netpoint and
  [multiplayer tag](game/game_engine.cpp) routines at `0x002420AD` and
  `0x002420B2`. This XBE moves teleporters on Beavercreek and Dune and
  adjusts weapon, grenade and damage settings in memory. The routines
  operate on the loaded tags and restore page protection. They belong to
  this Xbox build only. The map files on disk and the 2004 sources stay unchanged.
  The July 8, 2005 Debug build has the same 799-byte netpoint routine
  after accounting for relocated addresses. Its unoptimized Symbols build
  shows each loop initializing both reference points, with the protection
  changes around that loop. This structure reproduces all 38 references
  and the instruction bytes in the March 2007 XBE.
  A comparison of the original and rebuilt routines tested 44 synthetic
  cases. Two Dune positions distinguish the order of the floating-point
  additions in `distance_squared3d` at the cutoff.
- [Aim assist](game/aim_assist.cpp) checks both plasma lock-on flags.
  The biped mask is `0x06` at `0x0039CC04` and the model target mask is
  `0x12` at `0x0039CD3C`. [Weapon targeting](items/weapons.cpp) then
  distinguishes a shield-dependent lock from an unconditional one.
- [Encoding and decoding](memory/data_encoding.cpp) both call
  [`byte_swap_memory`](memory/byte_swapping.cpp) on a run of 2-, 4- or
  8-byte elements. The format reader uses the same three `byte_swap_value`
  overloads. Their names and signatures are inferred. VC7.1 inlines all six
  uses and emits three unreferenced private copies. The Xbox and compiled
  loops agreed with a byte reversal of each element in 1,152 synthetic
  buffers, including unaligned starts and zero-length runs.
- [`async_read_position_callback`](cseries/async_helpers.cpp) advances the
  task by the actual byte count but records the requested chunk length in
  the read history. A failed seek skips the record. A short or failed read
  after a successful seek still records the full requested range. The XBE
  indexes 128 records of `0x38` bytes at `0x01211170`. The copy buffer
  begins immediately afterwards at `0x01212D70`, with its write offset
  and the next entry index following the 2 MiB of storage. Declaring the
  records separately reproduces the store order in VC7.1. The grouping
  and names are inferred. The x86 comparison covered 166 overlap and
  wrap cases and 768 calls through the read callback with simulated I/O.
- [`bitmap_2d_sharpen`](bitmaps/bitmap_utilities.cpp) wraps the outer
  columns of its three-by-three filter. All three loops clamp the same
  nine signed terms with `PIN`. The unsigned pixel stride follows the
  `sizeof(pixel32)` loop bounds in `OpenCommunityEdition/halo2` at
  `8a48511f`. Naming the stride also preserves the register allocation in
  `bitmap_2d_uncompress_from_mipmap`. A signed stride produces 1,234 bytes
  instead of 1,240. With the unsigned stride all 1,240 bytes and 37
  relocations agree. The pixel results and calls agreed in 692 synthetic
  cases, including small images, wrapped edges and a failed allocation.
- [`sh_eval_cone_light`](math/spherical_harmonics.cpp) places the direction
  in row 2 of the rotation matrix and the two perpendicular vectors in
  rows 0 and 1. Writing through `mat.m` and spelling out the two sine
  evaluations in the normalization reproduces the register reloads in the
  blue channel loop. The Xbox and compiled code agreed on 420 inputs,
  including zero radius and absent green or blue output buffers.
- In [`pre_evaluator_pursuit`](ai/actor_firing_position.cpp) the path direction
  test adds the Z and Y products before X. The order can change whether
  a firing position is rejected. For example, use a hint of
  `(2^-28, sqrt(1/2), sqrt(1/2))`, a path direction of
  `(-0.5, -sqrt(3/8), sqrt(3/8))` and a target ten units away. The last
  two products cancel, leaving a negative dot product. Adding X to Z first
  rounds away the small term. The Xbox and rebuilt x86 routines both reject
  this position. The comparison covered 1,080 synthetic cases, including
  zero, one and two positions and distances on both sides of the cutoff.
- [Animation decompression](animations/animation_compute_orientations.cpp)
  reads a packed `0x18`-byte orientation and writes a `0x20`-byte
  `real_orientation`. The object-space translation correction adds X, Y
  and Z to **X** in turn. The three stores at `0x004E3E7A`, `0x004E3E92`
  and `0x004E3EAA` all write offset `0x10`. The remapped variant and
  the inlined copies agree.
- The six-way jump table in
  [`update_animation_channel_on_graph_change`](animations/animation_manager.cpp)
  starts at `0x003AE5F0`. Action, overlay, suspension and object-overlay
  channels have separate lookups. Death and damage, transitions and
  out-of-range locations share the reset path. In 131 synthetic cases the
  return value, call order and all 32 bytes of channel state agreed. The
  tests supplied the action, overlay and random variation results.
- In [`unit_throw_grenade_release`](units/unit_action_system.cpp), the
  cross product of world up and the aim direction determines the player's
  left vector. A zero-length result selects world up. The basis and grenade
  origin passed to `object_set_position` agreed in 1,008 synthetic cases at
  each of two x87 precision settings, including 267 fallback cases.
- In [`update_human_plane_physics`](units/vehicles.cpp), vertical throttle
  selects the forward or reverse speed limit for the hover calculation.
  With a throttle of `-1` and limits of `2` forward and `3` reverse, the
  desired speed passed to `physics_variable_speed_update_seek` is `-3`.
  The single return expression in
  [`physics_variable_speed_from_fraction`](physics/physics_variables.h)
  follows `OpenCommunityEdition/halo2` at `b1e1ecc2`. It keeps the throttle
  in `xmm0` and the selected speed in `xmm1` through the multiply. A local
  variable for the speed reverses the operands. All 2,726 bytes and 50
  relocations of the plane function agree. The arguments, registers and
  floating-point status agreed in 34,565 isolated cases across five SSE
  modes. Another 3,840 cases exercised crouching and jumping through
  [`physics_variable_speed_update_seek`](physics/physics_variables.cpp)
  and its speed update. The two versions reached the requested speed
  in the same 340 cases and continued moving toward it in the other 3,500.
  In 2,048 complete plane updates, the force and torque passed to
  `havok_vehicle_physics_update` agreed byte for byte. This comparison ran
  the x86 speed, vector, matrix and quaternion routines. It supplied
  synthetic timing, vehicle, tag, velocity and boost inputs and recorded
  the final call without running Havok.
- [Colony growth](effects/colonies.cpp) sums the first and third products
  of the growth direction dot product before the second. In a synthetic
  case the alternative grouping changed the score by one single-precision
  step. `colony_growth_consider_candidate` replaces the current candidate
  only when the weighted score is strictly greater.
- In [`calculate_ground_contact`](physics/character_physics_mode_ground.cpp),
  the second contact plane clips motion to the line where the planes meet.
  The XBE keeps the last cross-product component on the x87 stack and
  multiplies it by its rounded copy. Using two rounded copies can change
  the decision to normalize a nearly zero vector. The two-plane block was
  compared in isolation on 1,104 synthetic inputs at both 53-bit and
  64-bit x87 precision. The branch decisions and projected vectors agreed,
  including a case where the stored length equals `k_real_epsilon` but the
  retained length is smaller. Sharing `collision_dot_velocity` within
  each clipping iteration and binding `magnitude` to the temporary result
  also reproduces the Y, Z, X product order in the landing test. All 2,766
  bytes and 93 relocations agree. Another 2,688 synthetic inputs produced
  the same landing velocity and update decisions. A separate comparison
  ran the full function and eleven callees on 2,164 inputs with zero to
  three clip planes, simulating `datum_get` and the early mover velocity.
  Another 72 cases checked the contact distance limits. For example, use
  an upward normal, a radius of `0.5` and a contact `0.125` below the
  character position. The ordinary distance limit of `0.2` admits the
  contact. The airborne limit of `0.1` excludes it.
- [`c_function_definition::evaluate_color`](math/function_definitions.cpp)
  keeps the address of the size field across `profile_enter`. It reads the
  graph pointer first, then checks the size for a non-null graph. The local
  `volatile` pointer reproduces the stack store and reload in VC7.1. The
  qualifier is a reconstruction choice and applies only to the pointer.
  The two-color path reuses its slot for `color1`. The 760 bytes and 28
  relocations agree. Tests compared the x86 return value, field reads and
  profiling calls in 1,776 cases, including simulated callbacks that cleared
  the pointer or size before the checks.
- [The scripted camera effect](effects/player_effects.cpp) draws the random
  numbers for translation in Z, Y, X order. Y uses the X limit, and X uses
  the Y limit. The `translation_scale` reference keeps the same scale for
  the rotation and translation. Naming the Z and Y results before writing
  X reproduces the order of the stores. All 3,072 bytes and 143 relocations
  agree. Across 832 synthetic inputs in each of twelve x87 precision and
  rounding modes, the seed, rumble scale, rotation arguments and matrices agreed.
  The multiplication order matters: applying the scale before the axis
  limit changed 71 X positions at 24-bit precision with rounding to nearest.
- [Breakable surfaces](physics/breakable_surfaces.cpp) share a simulation
  group for each set of 32 list indices. The first registration calls
  `simulation_action_breakable_surface_group_create`, marks the group
  as created, then reads and increments the count. The local reference
  to the count preserves this memory access order in VC7.1. The XBE and
  compiled object agreed on all 4,096 synthetic cases, including repeated
  registrations and predicted games.
- [`c_environment_surface_shape::getChildShape`](physics/havok_shapes.cpp)
  uses the caller's buffer for an instanced geometry transform. In the
  compiler-generated null branch the XBE stores zero on the stack and
  reloads it into `ebx`. Placing `filter_hits` and the surface constructor
  before the four MOPP queries reproduces that sequence. All 839 bytes,
  35 branch destinations and 56 relocations agree.
  With synthetic key, BSP and construction services,
  all five shape kinds and the inactive-key path agreed in 2,880 cases.
  Another 24 tests stopped at the reference-count comparison after the
  null branch. They checked the result, arithmetic flags and stack slot.
- The [font decoder](text/font_group.cpp) counts pixels when the packer
  passes a null destination and also writes pixels for the
  [font cache](text/font_cache.cpp). The Xbox and compiled x86 code agreed
  on 2,039 synthetic streams in both modes, covering every leading byte,
  colour changes and output up to 4,096 pixels. The run-length and
  single-pixel cases share a fill loop in both binaries.
- In [looping sound playback](sound/game_sound.cpp), `game_sound_update`
  refreshes the controller for a synchronized sound using the attached
  object index or, if there is none, the looping sound index. Returning
  the selected identifier directly from
  `generate_game_looping_sound_controller_identifier` reproduces both its
  standalone body and the stack slots in `update_potentially_audible_looping_sound`.
  The two x86 versions agreed in 7,000 synthetic cases with the dependencies
  simulated, covering start, loop and stop commands and 81 of 88 conditional
  branch outcomes.
- The [DirectSound format initializer](sound/sound_dsound_xbox.cpp) reads
  `nSamplesPerSec` through a reference when computing `nAvgBytesPerSec`.
  For Xbox ADPCM it divides 44,100 samples per second by
  64, dropping the partial block, then multiplies by the block size. A
  mono stream therefore uses 24,804 bytes per second. Tests of the Xbox
  and compiled code compared the writes, output bytes and controller
  pointers for 1,536 inputs, including unaligned output buffers. The
  unused ADPCM extension stays untouched for PCM.
- For instanced geometry, [the transparent sort-plane lookup](render/render_section_visibility.cpp)
  selects the instance by its 11-bit `lightmap_instance_index`. The
  September 15 source instead uses `section_index` at this call.
- [`render_projection_cube_fraction`](render/render_cameras.cpp) can return
  more than one for a box outside the screen on both axes. With unit X and Y
  scales, zero offsets and Z fixed at `-1`, try X from 5 to 6 and Y from
  3 to 4. Clipping leaves intervals of length `-4` and `-2`. The routine
  multiplies them before clamping the area to zero, giving `2.0` after
  division by four. This was one of 1,200 synthetic projection tests.
  No direct game call to this routine has been confirmed.
- The [rasterizer profile descriptions](rasterizer/rasterizer_profile.cpp)
  include 26 older labels after the 34 active names. The table occupies
  60 consecutive pointers up to the stall descriptions in all four XBEs.
  The Debug lookup and reverse lookup both compare against 34. The source
  groups the names in one array using `k_rasterizer_profile_count_old`;
  the original declaration is uncertain. The lookup limit stays at 34.
- In [pixel shader submission](rasterizer/xbox/rasterizer_xbox_shader_submit_new.cpp),
  `pixel_shader_parameters_dirty` tests the changed values and colours
  against the masks of the pass or the selected permutation. Its name is
  inferred. All four uses are inlined. VC7.1 also emits an unreferenced
  private copy in its own section. The linked `build_pixel_shader_constants`
  matches all 2,921 bytes. The isolated x86 comparison covered 216 cases,
  including unaligned masks, new shaders and a switch selecting the second
  permutation. The tests simulated constant building, colour packing, tag
  lookup and Direct3D submission.
- The [render layer names](render/render_layers.h) and
  [bandwidth group names](networking/network_utilities.h) have internal
  linkage. Each of the four XBEs contains 35 copies of the 25 layer pointers
  and 52 copies of the 19 bandwidth pointers. The shader diagnostics at
  `0x00038AD2` and layer selection at `0x0006A088` read different copies of
  the same names. `bandwidth_profiler_render` indexes its own copy at
  `0x0009D66E`. The source shares each definition through the header that
  defines the indices. The first copy of each table is attributed to Xbox
  rasterizer startup or voice, respectively, from the adjacent globals and
  the owners of the pooled strings. The current objects emit 25 layer tables
  and 35 bandwidth tables. The split assigns 20 and 23, respectively, using
  references and the offsets of adjacent definitions. For example, the
  [HUD object](interface/new_hud.cpp) has the layer names, the bandwidth names
  and the default HUD colours in that order in all four XBEs. The other
  unreferenced copies have no confirmed object assignments.
- [`online_respond_to_game_invitation`](networking/online/online_friends_list_xbox.cpp)
  passes one 48-byte record to `XOnlineGameInviteAnswer`. The host identifier
  occupies the first 12 bytes, followed by the gamertag, title, session and
  invitation time. The linked routine reads the title and session relative
  to the same pointer. An isolated x86 comparison checked the record and
  outgoing arguments in 72 synthetic cases across four controllers and three
  responses. Each run stopped before the platform call.
- [`online_sessions_enumerate`](networking/online/online_session_xbox.cpp)
  limits the input rows to the caller's capacity before parsing. Only a
  successful parse advances the output index. With space for two sessions
  and three rows, a failed first row and successful second row produce
  one result. The third row is never parsed. The Xbox and compiled routines
  agreed on the output counts, slots, calls and diagnostics in 1,060
  synthetic cases. The comparison simulated every external call, including
  partial results, failed queries and missing tasks. Binding the task pointer
  to a local reference and initializing both counters at the loop reproduces
  all 1,293 bytes and 108 references, including 49 calls. VC7.1 numbers the
  temporary before seven event initialization guards in this object. Their
  inferred names follow the compiler. The addresses and sizes are unchanged.
- [`transport_startup`](networking/transport/transport.cpp) requests
  8 KiB for each socket's default receive and send buffers. The September
  2004 sources selected 255 KiB for the receive buffer under `DEBUG`.
  The field offsets in the rebuilt object's CodeView records identify the
  two stores in the March 2007 XBE. All 981 bytes and 99 relocations agree.
- [`network_session_membership.h`](networking/session/network_session_membership.h)
  separates the Xbox Live host restriction from the upstream bandwidth
  estimate. The [membership update](networking/messages/network_messages_session_membership.cpp)
  still carries one 32-bit value. The voice repeater and host comparisons use
  the unpacked bandwidth; an offline session keeps the original signed value.
- [`update_authority_active`](simulation/simulation_world.cpp) counts the
  machines tracked by the simulation that are still in the session but
  inactive. It compares their fraction of the session against the join
  threshold. `tracked_machine_mask` refers to the world state through
  the update. `inactive_machine_mask` binds to the complement of the mask
  collected from the views. This temporary affects VC7.1's numbering of
  the local event initialization guards. The map omits those names. The
  supplemental names follow the compiler; 71 operands in 18 functions
  independently identify the same 18 four-byte words in the XBE.
  The complete 1,417-byte update matches, including 115 relocations. In
  1,209 synthetic cases both x86 versions agreed on the mask writes, calls
  and decisions, including 194 pauses and 344 timeouts. The tests used
  the game iterators and simulated the session and view responses.
- [`can_add_squad`](networking/network_team_picker.cpp) allows the minimum and
  maximum big squad sizes to be equal. Both the branch at `0x001A373C` and
  its assertion text at `0x0080A650` use the inclusive upper bound.
- The controller update calls [the suspension dialog code](interface/user_interface_banned_players_file.cpp).
  The lobby and playlist menus also check whether the matchmaking files are
  ready in [`user_interface_online.cpp`](interface/user_interface_online.cpp).
  The two callbacks build their translated messages from individual character
  stores. [The extractor](../../../tools/dialog_text.py) follows those stores
  up to `set_title_and_message`. It also reads the missing-map message tables.
- The [download callbacks](interface/user_interface_banned_players_download.cpp)
  share the decompression routine. Four controller records and one machine
  record keep independent timestamps and ready flags. A transfer normally
  waits six hours after success and five minutes after failure. After a
  successful decompression, an invalid file version produces a player retry;
  the machine callback keeps its normal interval and leaves existing flags
  alone. The XBE and rebuilt object both exhibit this distinction in isolated
  x86 tests with synthetic storage and clocks.
  The Debug suspension tests have separate one-shot settings for each
  controller and for the machine. The help text and implementation disagree
  about the accepted suspension types. Both are preserved.
- [`c_banned_players_file::verify`](interface/banned_players_file.cpp)
  checks the version, record count and strict ascending order of the
  unsigned 64-bit IDs. The July 8, 2005 Symbols build keeps three separate
  results, testing them together on return. This reproduces the March
  2007 Debug body. Both implementations agreed on all 600 synthetic files,
  including duplicates, descending IDs, invalid versions and out-of-range
  counts. The tests checked diagnostics and kept the input read-only.
- The [playlist configuration](game/multiplayer_game_hopper_file.cpp) and
  [message of the day](networking/online/online_message_of_the_day.cpp)
  readers each use five fatal assertions to check the payload pointer,
  total workspace, two buffer boundaries and decoded length. Both files
  require `ASSERTS_ENABLED` at compile time. The
  [storage item](networking/logic/storage/network_storage_item.cpp)
  reserves the download area, 64 KiB of scratch space and a fixed-size
  output record. It passes the validated download to the callback.
  Ordinary size, decompression and write errors return failure. An
  assertion stops execution; the callback has no recovery path if a
  debugger resumes it. In 240 synthetic x86 comparisons, all 80 fatal
  cases reached the exit handler before a write. The tests simulated
  storage, decompression, diagnostics and file access.
- [`handle_downloaded_map`](main/levels.cpp) reads `patch_v3.lvl`. The
  [header](main/level_definitions.h) holds a version and a positive record
  count. Each record has its own CRC and a separate map checksum.
  `levels_initialize` clears a 64-entry table. A second record for the same
  map replaces the old checksum, even at capacity. The [map copier](cache/cache_files_windows.cpp)
  checks the matching downloaded map at the end of a copy. The SDK supplies
  the content signature. `handle_downloaded_map` retains the result of
  `file_open` on an open failure. Each 185,344-byte record takes 181 reads of
  1 KiB. The layout check requires the block size to divide the record
  size exactly so the loop cannot lose a partial block. The Xbox code
  multiplies the record count from the file by the record size without
  checking for overflow, and `verify_downloaded_patch_signature` keeps
  that behaviour.
  In nine x86 tests with simulated file services, a missing, unreadable
  or rejected file never reached the record loop. Rejection after opening
  the file closed it once.
- The four [HUD pickup handlers](interface/hud.cpp) suppress messages in
  multiplayer with at least two active local users. A weapon drop still
  freezes the quantity message. The simulation event handler calls the
  same functions as local pickups.
- Both [multiplayer pickup paths](game/players.cpp) call
  [`unit_can_access_object`](units/units.cpp) at `0x001BC600`. For a biped
  and an item, the game tests the top and bottom of the biped's physics
  pill against the point [above the ground](items/items.cpp). If both
  lines are blocked it clips the two item offsets against the structure,
  then tests four more lines. Any clear line allows access. An isolated
  x86 comparison with synthetic collision results checked the order,
  flags and exact coordinates of every line in 1,384 cases.

## Coverage limits

The reconstructed map supplies 800 units. `headers.cpp` is a tentative path
for `headers.obj`. Including `xtl.h` with the 5849 SDK and VC7.1 produces
all five Direct3D tables at the lengths and values found in the XBE.
The Debug XBE has no confirmed separate `dsp_filter_helpers.obj` contribution.

The XBE contains diagnostic paths for nine `.cpp` files missing from
that inventory. Each has a separate comparison now:

- `cache/cache_file_verification.cpp`
- `game/multiplayer_game_hopper_verification.cpp` and `game/scenarios_online_signatures.cpp`
- `interface/banned_players_file.cpp`, `interface/user_interface_banned_players_download.cpp`
  and `interface/user_interface_banned_players_file.cpp`
- `networking/online/online_cheater.cpp`, `networking/online/online_clan_data_cache.cpp`
  and `networking/tools/network_web_events.cpp`

For example, `ONLINE_XUID_VALID(&entry->xuid)` names `online_clan_data_cache.cpp`
in a range previously attributed to `simulation_game_events.obj`. Calls from
online initialization, update and disposal identify the cache entry points.
The [supplemental symbols](../../../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/symbols.txt)
give that unit its own comparison. Its library assignment follows September 27.
Some method names, qualifiers and archive assignments are inferred.

The tenth additional unit, [test/exclusivity.cpp](test/exclusivity.cpp),
has no known assertion path. The controller test returns at `0x0053ECE7`.
The following seven routines share the `x:\` drive string or four private
diagnostic flags. The final five have callers at script indices 943–947.
The first two check drive visibility and a path prefix. Their names, the
file name and its folder are inferred. No direct caller of those two
entries was found. The help strings for 943 and 944 are reversed in the XBE.

The [script table](hs/hs_function.cpp) preserves all 948 indices. Each
entry points to a descriptor with the script name, argument types and
evaluator. Two pairs of controls ignore verification failures, one for
scenarios and one for matchmaking playlists. Both flags start as `true`
at `0x00A00F88` and `0x00A1AE96`. In this state the
[scenario](cache/cache_file_verification.cpp) and
[playlist](game/multiplayer_game_hopper_verification.cpp) checks still
make their SDK calls but report success. The scenario checks also report
success while signature dumps are enabled. The flag names are inferred
from the script names. The help string for the scenario enable command
says "failure" where the disable command says "failures".

Scripts refer to functions by index. Removing an entry would change
later IDs, including those of the controller and machine download retries.

The content availability getter returns at `0x0019CF75`. After ten bytes
of alignment, the XBE has another return at `0x0019CF80`. IDA lists it as
`nullsub_222` with no references. In the September 15, 17 and 25, 2004
and July 8, 2005 Debug builds, ten bytes of alignment separate the getter
from the narrow-string setter. The March 2007 gap is 26 bytes.

The source reconstructs it as `halo_to_xbox_content_filter`, a conversion
that returns its argument. VC7.1 inlines the calls and keeps the unused
body. **The name and types are inferred.** The function order supports the
role. VC7.1 emits `online_content_search_for_new_content` first in the
[content enumeration code](networking/online/online_content_download_xbox.cpp)
unless it calls a private function defined later in the file. The XBE has
it after the string setters. Of the one-byte forms tried, only a filter conversion
called from that search reproduces the order. A handle conversion in the
enumeration functions emits the same byte but leaves the search first.
Defining `xbox_to_halo_downloaded_content` at the end of the file puts
`downloaded_content_find_first` before `downloaded_content_find_next`, as
in the XBE. Independent March 2007 symbols could confirm the name.

Four negative-test functions each end after eight bytes. The reconstructed
map put five more routines and 40 bytes of alignment in their ranges.
The [splitter](../../../docs/matching.md#tu-15-debug) accounts for all 119
bytes: 32 in the four functions that force failures, 32 in the four
that ignore them, 15 in a string helper and 40 in alignment. The script
evaluators call all eight directly.

The string helper is [`c_static_string<260>::length`](memory/static_arrays.h).
It passes 259 and the string pointer to [`csstrnlen`](cseries/cseries.cpp).
Only the object that uses `append_print` on this specialization emitted
that standalone body and relocation. Both x86 versions returned the same
length and stayed within the 259-byte read limit in 1,044 synthetic cases.

This target is for offline object comparison. Debug diagnostics include
account and machine identifiers, and the original networking code contains
historical service addresses. Keep test inputs synthetic. The comparisons
do not exercise live services or establish that the game links or plays.

### Function coverage

All 26,662 functions in the [progress table](../../../README.md#progress)
match, covering 5,363,444 bytes. This includes 403 function starts restored
by `symbols.txt`. A function absent from the reconstructed map and still
unidentified after splitting cannot contribute to this total.

The delink scan reports 33 unresolved calls. The split verifier checks
54,797 symbols and 339,878 relocations against the linked image, including
6,560 references checked by their location. The independent check of the
compiled functions accounts for 319,964 compiler relocations. Neither
comparison establishes the original names or the full set of linked objects.

The last functions to match were the four that verify scenarios, playlists
and downloaded patches, with the controls that ignore failures. The
September 2004 reports have no counterpart for any of them.

The number of declarations above a function can change its code. Adding
the two scenario controls to the [verification header](cache/cache_file_verification.h)
swapped two loads in `scenario_tags_load`. Combining the four header layout
checks in [`cache_files.cpp`](cache/cache_files.cpp) into two restored them.
Rebuild and compare every file that includes a header after changing it.

Each 100% result refers to the functions counted for that executable.
September 15 Symbols uses `/Od` with assertions. Both Profile targets
use `/O2` without those assertions and fold identical functions. TU 1.5
combines `/O2 /Oy-` with assertions. The absence of a name in a report
alone cannot establish when the code was introduced.

For example, the [plane function](units/vehicles.cpp) takes 5,185 bytes in
Symbols, 2,889 in September 15 Profile, 2,885 in September 27 Profile and
2,726 in TU 1.5 Debug. The [bitmap sharpener](bitmaps/bitmap_utilities.cpp)
takes 2,777 bytes in Symbols and 1,240 in TU 1.5. Both Profile compilers
emit a 1,008-byte copy, but neither Profile report counts it. The separate
September 17 and 25, 2004 and July 8, 2005 Debug executables agree with
the March 2007 instructions in both functions outside relocation fields.

### Names and data boundaries

One [name mapping](../../../config/halo2_xbox_02.09.27.09809_Mar_20_2007_debug/symbol_mappings.json)
corrects the projection type in `render_visibility_get_projection_depth_regions`.
Its caller passes the `visibility_projection` it has just built. Both bodies
match when objdiff pairs the corrected name with the reconstructed `render_projection`
label. A second pairs the local profiling section in `test_child_entry`.
Its scope number differs, but the name string, all 1,560 initialized bytes
after relocation and the entry and exit references agree. The single-file
`match.py` comparison uses these mappings and shows the original names
in the disassembly.

`check_data.py --all-symbols` also checks compiler-generated constants and
guards. For example, the map omits the `separation` assertion string in
[`render_visibility_get_projection_depth_regions`](render/render_visibility_collection.cpp).
The operand at `0x000675A1` points to the eleven bytes at `0x007B20A8`,
including the terminator. Both the compiler's literal and its relocation
agree. A name without a size in `symbols.txt` can identify an operand
without assigning storage to that object. This distinction matters when
several objects use the same string.

The map assigns three assertion strings to `online_menu_player_data.obj`.
Their only references and compiled definitions are in `online_clan_xbox.obj`
or `havok_component.obj`. The neighbouring literals agree with these owners.
The `pooled` entries in `symbols.txt` move the comparisons to those objects.

The September 15 Symbols map and the reconstructed Debug map put the
`c_static_flags` limit of 255 in `render_lights.obj` and the limits of 64
and 128 in `voice_xbox.obj`. The linked values and nearby definitions agree
in both XBEs. [Model node flags](models/model_definitions.h) and
[platform sound status](sound/platform_sound.h) instantiate those types.
The latter include also reproduces the two sound gain constants immediately
before the [voice masks](networking/online/voice_xbox.cpp). All 40 bytes
appear together once in each Debug image. The choice of headers is inferred.
The four bytes at `0x00875170` are the degrees-to-radians factor from
[`observer.h`](camera/observer.h) in [`havok.cpp`](physics/havok.cpp).
This assignment is inferred from the same two adjacent constants in all
four images and the September 15 Symbols field-of-view initializers.
The next word at `0x00875174` has the bit pattern of `FLT_MAX`. It has no
known references or corresponding definition in that object and remains
unassigned.

All 32,466 named data definitions are present in their assigned objects
with the section and linkage recorded in the split.
`check_data.py --all-symbols` checks 12,536,174 of 12,537,168 bytes in their
split ranges. The difference is 994 zero bytes at the ends of 317 ranges.
These tails can include alignment.
Both totals count the eight-byte virtual table of
[`c_physical_memory_allocation`](cache/physical_memory_map.h) twice.
`saved_game_files.obj` and `voice_xbox.obj` each emit a copy and the XBE
shares one at `0x007B9AF8`. The function ranges do not overlap.

The raw objdiff data score is 58.963% (7,392,230 bytes). It counts whole
matching sections. For example, the [fallback font](text/font_fallback.cpp)
array has 276,794 bytes in both versions of the object. VC7.1 leaves two
bytes before `k_fallback_font_character_count`. The linked image has the
same gap, but the split packs the named ranges together. The data checker
confirms all 276,809 named bytes in `.rdata`, while objdiff leaves that
entire section out of the matched count. Neither measure covers unnamed
data outside the split.

The map also assigns the inline `shader_get_pass_implementation` to shader
submission. The surviving 297-byte body at `0x0005E860` falls between render
water helpers and agrees with the [water renderer](render/render_water.cpp)
object. Submission uses a separate [pass definition lookup](shaders/shader_postprocess_definitions.h)
at `0x00033D10`. The `inline` directive keeps the body and its name and
changes the object that compares it.

At `0x001AE9D0`, `c_static_wchar_string<256>::set_char` matches the
25-byte copy in [network_web_events.cpp](networking/tools/network_web_events.cpp).
The UI copy takes 24 bytes. In [havok.cpp](physics/havok.cpp), four
additional starts separate short accessors from their neighbours. Two
`hkArray::getSize` specializations at `0x00314C90` and `0x00314CA0` have
identical code. Their order follows the compiler output and remains uncertain.

The same correction assigns `distance3d` to [render_objects.cpp](render/render_objects.cpp).
Its 51-byte body is among other helpers from that object, and
`object_refresh_lighting` calls it. The weather object emits no standalone
copy. The [weapon damage reader](items/weapons.cpp) and the
[seeker's QoS type selector](networking/logic/logic_matchmaking_seeker.cpp)
also have inferred names and owners. Their compiled bodies reproduce the
Xbox bytes, but the executable has no known direct call to either entry.
