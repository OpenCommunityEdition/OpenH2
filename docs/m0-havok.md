# M0 Havok review

**M2.12 · Selected — integration pending.** Use
[Kirklandsig's Havok reconstruction](#reproduce-the-inventory).
Keep [TU 1.5](../versions/02.09.27.09809_TU1.5/source/physics) in charge of game physics
and connect it to the reconstruction through the [shared native adapter](phase-1.md#native-havok-adapter).
Keep [Step 8 physics excluded](m0-step8.md#remaining-physics-dependencies).

| [M2.12 decision](phase-1.md#m0-havok-review) | Status | Integration work |
| --- | --- | --- |
| Provenance | Inventory recorded, file checks pending | Trace [mixed files](#where-ownership-crosses-files), embedded implementations, prior names, indirect calls and generated inputs for the functions being imported. |
| Licensing | Upstream GPL-3.0-or-later | Use the [repository licence](#history-and-licence-limits) for Kirk's contributions. Preserve attribution and notices. Check each dependency's terms and resolve any separate ownership questions before import. |
| TU 1.5 compatibility | Pending. The sep27 findings below provide comparison cases. | Map fields, virtual calls, callbacks and object ownership. Test the same adapter on Windows and Linux x86 against TU Debug. Use the older cases below for code verification. |

## Integration order

Review the dependencies of the first real world step together. Follow
each call, direct field, virtual dispatch and callback to the required
files, generated inputs and startup data. Use the existing inventory to
prioritise that work. An implementation can depend on a later group.
Include that dependency in the same review before using it.

| Order | Group | Evidence before accepting the behaviour |
| --- | --- | --- |
| 1 | Base types, allocation and startup | Verify alignment, ownership, initial values, bounded reads and clean recovery on missing input. |
| 2 | World creation | Compare [settings](#world-creation-and-settings), all 47 collision exclusion calls in order and filter results. |
| 3 | Bodies and motion | Check original transforms, velocities, fixed and detached bodies, sleeping activation and active islands. |
| 4 | First simulation step | Trace duration and reciprocal from TU 1.5 through collision, contacts and integration once per tick. Compare floating-point state and body results. |
| 5 | Constraints, materials and queries | Compare impulses, material responses, ray casts and collector order. |
| 6 | Characters and vehicles | Compare controller and vehicle actions tick by tick, including changing contacts. |
| 7 | Callbacks, teardown and replay | Verify identity and ordering throughout, including disposal, repeated worlds and checkpoint restoration. |

For each group, check [history and rights](#history-and-licence-limits)
and [interface coverage](#dispatch-and-object-lifetime) across its dependencies.
Record the pinned revision, checksums, owners, notices and remaining gaps.
Keep one authoritative simulation state. Run the same cases through actual
TU 1.5 callers on both desktops and compare with the TU Debug executable.

## Reproduce the inventory

Reviewed OpenH2 `29811a9` and [Kirk's pinned revision](https://github.com/kirklandsig/halo2-decompiled/tree/75c48a9959e816cf8410e22a317778d2ecd3c321)
`75c48a9959e816cf8410e22a317778d2ecd3c321`, Git tree
`d6d807be519f5a36b12a963c8ff2b79379f5ebaf`. Use a full local Git repository
containing that commit. The [review tool](../port/tools/review_havok.py)
reads Git objects without checking out, building or running upstream code.
It needs Python and Git. The JSON goes to standard output. Keep the report
local. The example uses a sibling repository.

```sh
python port/tools/review_havok.py ../halo2-decompiled
python -m unittest discover -s port/tests -p test_review_havok.py -v
```

Start with `status` and `sources`, then check `boundary_calls` by caller
and target address. For each path, `files` records the Git blob ID, row
owners, literal includes, external includes, `GAME_BUILD` lines, previous
paths and non-merge commits. Follow exact renames across the
[bulk move](https://github.com/kirklandsig/halo2-decompiled/commit/dd413661b8474f2b67a7392fd8fa8b1bed253759). Inspect splits,
edited renames, reused paths and merge resolutions manually. This is a
list of leads. A path history cannot establish authorship of every line.

| Pinned evidence | What it shows |
| --- | --- |
| [Function inventory](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/config/functions.csv) and [owner ranges](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/config/owners.json) | All 1,436 `third:havok` rows are marked matched across 713 sources. Their addresses agree with all six explicit ranges. No Havok row has a name or object entry. Matching is upstream's result. |
| Include walk | 713 root sources, 407 headers, one extra game source and [one startup loader](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/startup.c) give 1,122 paths. The walk found 829 paths with previous names and 905 distinct non-merge commits. It follows literal includes in both conditional branches. Compiler-injected files, macro includes, generated tables and linked objects need a separate build audit. |
| Calls crossing the owner boundary | Of 851 recorded pairs, 695 enter Havok (246 game, 277 exception handling, 120 other library, 52 XDK) and 156 leave it (86 game, 32 other library, 38 XDK). These are address pairs. They exclude indirect dispatch and do not count runtime calls. |
| Native branches | 43 paths mention `GAME_BUILD`. Compare the [solver's forced rounding](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_iterative_constraint_solver.cpp#L268-L278) and [blank welded contact](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_weld_entry_append.cpp#L19-L31) with TU Debug. Zeroing the entry can affect contact sorting. Review [compiler transformations](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/README.md#L474-L486) and [linker exceptions](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/link/names_known.tsv#L10-L17) before building either target. |

### Where ownership crosses files

- [Joint factories](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_joint_description_factories.cpp) contain
  `0x313320` labelled `other:library`. [Motion accessors](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_motion_accessors.cpp)
  contain `0x319740` labelled `xdk:xonlines`. Both files also contain
  `third:havok` rows. Resolve the outliers independently before selecting
  either translation unit. A label alone cannot establish the origin of
  the implementation.
- [The SIMD scalar header](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/include/havok_simd_scalar.h#L7-L13) includes
  `src/havok_simd_scalar.cpp` directly. Its constructor at `0x1C58F0`
  belongs to the game inventory. Preserve one game implementation and
  verify the value and vector alignment at the call site.
- The [contact speed limiter](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_contact_speed_limiter.cpp#L224-L249)
  calls [a game velocity helper](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_body_motion_control.cpp#L5-L12).
  Preserve the callback into the game. For each remaining crossing, record
  the target, receiver, arguments, lifetime, return convention and TU 1.5
  owner. Include virtual and deleting destructor calls.

### History and licence limits

[Upstream policy](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/CONTRIBUTING.md#L29-L33) excludes Havok SDK material.
[Upstream's disclosure](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/PROVENANCE.md#L63-L143) describes earlier use
of atlas, linker-map and debug-build names, removal and renaming, residual
classification uncertainty and continuing review of Halo CE names.
[Eleven Havok renames](https://github.com/kirklandsig/halo2-decompiled/commit/26fe83d1cf583a8efd219d37258b22175f21197b)
and the [later owner reclassification](https://github.com/kirklandsig/halo2-decompiled/commit/0b649da3345edefb6bd7466763e93c978fe61aee)
explain why the current ranges can agree while independent provenance
remains open. The rules and CSV come from the same project.

| Sample lineage | Review consequence |
| --- | --- |
| [World sequence](https://github.com/kirklandsig/halo2-decompiled/commit/62d124e5e) and [simulation passes](https://github.com/kirklandsig/halo2-decompiled/commit/ab675c331) | Follow the earlier files through later naming and layout edits. Keep the [game's world construction caller](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_creation.cpp#L130-L151) separate from [library construction](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_construction.cpp). |
| [Body helper regrouping](https://github.com/kirklandsig/halo2-decompiled/commit/40b452197) and [initial component work](https://github.com/kirklandsig/halo2-decompiled/commit/504fc8054) | Check the earlier function bodies and callers. A file's creation commit can be a move. |
| [Startup reader](https://github.com/kirklandsig/halo2-decompiled/commit/da2a1b6c5) and [native contact change](https://github.com/kirklandsig/halo2-decompiled/commit/6cf885244) | Review native additions separately from matched functions. Track platform headers, compiler support, initialisers and runtime services in the build manifest. |

The later [snapshot at a7035e9ca](https://github.com/kirklandsig/halo2-decompiled/commit/a7035e9cafbe1923fdb558d15ea33b53021b8c01)
changes three paths in this list, `include/globals.h`, `include/input_gamepads.h`
and `include/havok_components.h`. The last gives virtual slot 0x0D a
typed inertia method. Recheck dispatch before any revision change.

- [Kirk's licence scope](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LEGAL.md#L74-L97) covers contributions the
  authors can license under GPL-3.0-or-later. The [licence change](https://github.com/kirklandsig/halo2-decompiled/commit/4b60c43908fa75812712d4356cddc11f1126a4e2)
  supersedes CC0 for later versions. Earlier releases cannot supply rights
  to later work or third-party game and middleware material. The
  [section 7 permission](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/README.md#L728-L740) concerns XDK linking only.
  Keep SDK material and derivatives out of the port. A search for licence
  and copyright notices in the 1,122 paths found no file-level grant
  resolving third-party rights.
- Choose GPLv3 for a cleared upstream subset. [GPLv3 §13](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LICENSE#L552-L561)
  and [OpenH2's AGPLv3 §13](../LICENSE#L540-L559) allow the combination
  while each part keeps its licence. Preserve attribution, copyright,
  licence texts, applicable permissions and dated change notices. For
  distribution, provide corresponding source and build scripts for the
  shipped revision under the [source and binary terms](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/LICENSE#L195-L270).
  Prominently offer remote users of the modified combined program free
  network access to its corresponding source, including the GPL portion.
- Before import, record per-file origin, revision, checksum, purpose,
  applicable rights and notices. Keep approved upstream files unchanged
  and isolate adaptation under `port/`. Obtain a rights review where
  ownership remains uncertain. This engineering review grants no clearance.

## sep27 and the supplied retail executable

Use the [disc inventory and exact executable hash](m0-retail.md#disc-inventory).
The observations below used the local `default.xbe`, Capstone 5.0.9 and
Unicorn 2.1.4 in 32-bit x86 mode. Addresses are retail virtual addresses.
The Git inventory command above is independent of these local checks.

### World creation and settings

Compared [sep27 setup](../versions/02.09.27.09809/source/physics/havok.cpp#L731-L866),
[Kirk's game caller](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_creation.cpp#L130-L246) and
retail `0x1C2D40`. Follow the loaded constants through the section table.
These are initial values. A later write can change them.

| Setting | Result |
| --- | --- |
| Gravity and bounds | Both sources start at zero gravity and expand each BSP face by 64. Retail loads 64 at `0x45DC90`. The game owns the bounds and later gravity. |
| Solver | sep27 selects `SOLVER_TYPE_8ITERS_MEDIUM`. Retail stores 8 at `0x1C2EC3` and reads scales 0.6 and 1.0 at `0x44AE8C` and `0x45DBC0`, as in Kirk's caller. Verify all derived solver fields after construction. |
| Contact settings | [sep27 defaults](../versions/02.09.27.09809/source/physics/havok.cpp#L322-L340) agree with retail tolerance 0.0328 and penetration depth −0.00984 at `0x47F05C` and `0x47F074`. Both callers scale drift and weld distances by 0.328 and use 0.995 for the angular threshold. Backstepping, sweep and inactive-agent cleanup flags all start enabled. |
| Broad phase | Reserve 1,024 nodes and 2,048 endpoints on each of three axes. Check node and endpoint strides before exposing the arrays. Set the fixed body's component index to `NONE`. A missing property can return zero. |
| Group filter | Resolve [sep27's group enum](../versions/02.09.27.09809/source/physics/havok_constants.h#L7-L25) and compare each ordered pair to Kirk and the two immediate arguments pushed in reverse order before each retail call to `0x2DF990`. **47 of 47 agree**, including (10, 11) and (11, 10). That gives 46 unordered pairs. Check both directions, self-exclusions and the custom shape and phantom callbacks. |

### Dispatch and object lifetime

The following groups cover all 27 distinct method names called directly
through `g_havok_world->` in sep27. They identify candidate operations
and open mappings. Calls through other pointers, inlined accessors,
subclasses and function tables still need the same checks. Keep one
authoritative simulation state per body.

| sep27 caller or member | Candidate and remaining check |
| --- | --- |
| `getBroadPhase`, `getCollisionDispatcher`, `getCollisionInput`, `getFixedRigidBody` | [World layout](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/include/havok_world.h#L114-L176) and [fixed-body accessor](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_body_access.cpp). Retail allocates 0x260 bytes. The [partial hkWorld](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/include/havok_components.h#L210-L220) shows only a prefix. Check each offset, alignment and backing allocation. Never allocate the full world from that prefix. |
| `setPairwiseBackstepFilter`, `getPairwiseBackstepFilter`, `enableBackstepping`, `disableBackstepping`, `setCollisionFilter`, `getCollisionFilter` | [Pair filter](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_pair_filter_replacement.cpp) and [collision filter](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_set_collision_filter.cpp). Preserve the game listener subobject, avoid a refresh on initial install and drop the creator's reference after the world retains the filter. Check getters and disabled behaviour. |
| [addEntity, removeEntity, addConstraint, removeConstraint](../versions/02.09.27.09809/source/physics/havok.cpp#L1220-L1282) | Trace [entity insert](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_entity_insertion.cpp), [remove](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_entity_removal.cpp), [constraint insert](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_constraint_insertion.cpp) and [remove](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_listener_registration.cpp#L59). Check island membership, return values, deferred removal and reference counts. |
| `getActiveSimulationIslands`, `getInactiveSimulationIslands`, `getFixedIsland`, `getMergetList`, `deactivateIsland` | Verify the [three lists and fixed island](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/include/havok_world.h#L114-L124) against [island transitions](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_island_transitions.cpp). Confirm the pending list corresponds to the game's merge list before clearing it. Test list mutation during iteration. |
| `addPhantom`, `removePhantom`, `castRay` | [Query volumes](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_query_volumes.cpp) and [bounded rays](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_bounded_ray_cast.cpp) are leads. The full world ray entry is unresolved. Check AABB overlap ordering, shape keys, closest hit, miss and collector lifetime. |
| `addIslandActivationListener`, `removeIslandActivationListener`, `getReferenceCount`, `removeReference` | Follow [world release](../versions/02.09.27.09809/source/physics/havok.cpp#L870-L888) and [destruction](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_destruction.cpp). Unregister cleanup before releasing the world, clear its pointer, then release the border listener. Repeat after failed load and map change. |
| `simulate` | Preserve the two call sites and the [step sequence](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_step_sequence.cpp#L19-L26) below. Keep FPU setup in the caller. |

[sep27 listeners](../versions/02.09.27.09809/source/physics/havok_listeners.h#L35-L122) use multiple inheritance.
Trace entity activation and deactivation, contact addition, removal and
processing, pair backstep, phantom overlap and world deletion. Compare
[world notifications](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_world_contact_events.cpp) with the
game's listener queues. Verify adjusted receiver pointers, virtual slots,
callback order, ownership during re-entry and no calls after disposal.
Keep the [12-byte material assertion](../versions/02.09.27.09809/source/physics/havok_material.h#L52) and validate
16-byte SIMD alignment separately.

### What the retail calls establish

A linear instruction scan over the inventory's 1,436 Havok ranges
compared unique direct calls and immediate jumps to other listed entries.
1,435 target sets agreed. The extra jump at `0x317273` goes to
`0x317FE0`, consistent with the [island destructor adjustment](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_simulation_island_cleanup.cpp#L7-L14).
Nine ranges stopped decoding before the recorded end. 569 contained
an indirect call. Linear scans can encounter data and miss reachable code.
These counts measure the scan's limits, not function equivalence.

**World step.** [Normal update](../versions/02.09.27.09809/source/physics/havok.cpp#L1392-L1424) takes the game
tick duration. [Object teardown](../versions/02.09.27.09809/source/physics/havok.cpp#L637-L679) uses 0.01 seconds
after the deletion passes. Retail callers `0x1C3D30` and `0x1C2B10`
each call `0x311100` once. In isolated emulation, the wrapper passed the
same world and timing pointer to collision `0x30FCB0` then integration
`0x30FEF0`. Both calls were intercepted. Verify seconds and reciprocal,
[exception masks and precision reset](../versions/02.09.27.09809/source/physics/havok.cpp#L2417-L2428), contact
order and post-step cleanup on both targets. Compare the first differing
tick after checkpoint restore.

**Linear velocity.** The [sep27 caller](../versions/02.09.27.09809/source/physics/havok_component.cpp#L1218-L1229)
rejects fixed bodies. The corresponding [retail component setter](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_components.cpp#L813-L826)
is `0x1D0DD0`. The related `0x1D8E40` helper used by the limiter lacks
the outer fixed-body guard. Both are game rows. Calling the helper alone
would lose that distinction.

| Synthetic body at index 1 | Observed order in the retail component setter |
| --- | --- |
| Fixed | Return with no state query or velocity write |
| Detached | Query state, then request velocity write |
| Active island | Query state, then request velocity write |
| Sleeping island | Query state, request activation, then request velocity write |

To repeat the isolated check, map only the verified routine ranges and
synthetic memory in the emulator. Supply the index in ECX, velocity pointer
in EAX and component on the stack. Use component +0x70 for the body array,
stride 0x60 and pointer at record +0x40. Set fixed at body +0x40,
motion at +0x3C and island at +0x44. Run the actual [state query](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/src/havok_body_simulation_state.cpp)
at `0x30BC40` with the island activity byte at +0x29. Check the hidden
one-byte result through its output pointer. Intercept activation at
`0x30BC60` and the motion call at vtable byte offset +0x50. For input
(1.5, −2, 0.25), all three writes passed a 16-byte-aligned vector with
fourth lane zero. Check stack balance on return. These observations cover
dispatch only. Actual waking, resulting velocities and subsequent contacts
remain untested.

### Startup data and remaining gates

The [native loader](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/startup.c#L228-L277) reads six fixed
spans and one pointer to terminated text. All seven reads fit the supplied
retail image's virtual and file-backed section ranges. The text terminates
inside its section. Two fixed spans overlap by 40 bytes. Preserve the
independent lengths and destinations. Keep all extracted material local.
The check establishes availability only. It grants no reuse rights.

1. Review the [startup dependency](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/port/library/README.md#physics-start-up)
   and its permitted use. Require the original validation path, complete
   reads before publishing state, clear errors on missing or truncated
   input and clean recovery. Reaching a menu cannot establish level startup.
2. Resolve the [51 blocked game units](m0-step8.md#windows-x86-compile-survey)
   against an approved interface list. Check constructors, allocation and
   release, direct fields, adjusted callbacks, shape and constraint
   storage, vehicle actions, character controllers and query collectors.
   Record every unresolved mapping before enabling integration.
3. As each group is integrated, run isolated tests and the [physics comparison](m0-comparisons.md)
   through actual TU 1.5 callers on both desktops. Compare fixed, sleeping,
   detached and active bodies, contact and removal order, transforms,
   impulses and checkpoint replay. The [Xbox matching results](m0-retail.md#fresh-xbox-object-matching)
   cover the game's Havok callers and wrappers. A native Havok build, full
   solver run and hardware comparison remain unverified.
