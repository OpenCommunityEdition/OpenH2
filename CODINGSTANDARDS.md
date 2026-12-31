# OpenH2 coding standards

Read [AGENTS.md](AGENTS.md) first. For Phase 1, use the
[implementation plan](docs/phase-1.md) for scope, milestones and acceptance
checks. Apply these standards to the work at hand. Leave unrelated code alone.

## Scope and implementation boundaries

Use the [ownership rules](AGENTS.md#engine-preservation-and-module-ownership)
to decide where a change belongs. Trace the input through the code and
check the actual data, bounds, lifetime and host or client responsibilities.
Compare the result expected by the Xbox game with what the native target
provides. Find the first difference before changing a downstream caller.

For example, if a resource loads on one target and fails on another,
compare the bytes read, the decoded offsets and the lifetime of the loaded
resource. A failure in the renderer may originate in the loader. Check
which operation first produced the wrong value.

### Native data and interfaces

- For [Phase 1 x86 builds](docs/phase-1.md#branches-and-continuous-integration),
  verify four-byte pointers and the executable format (PE32 on Windows,
  ELF32 on Linux). Check the ABI on both targets. Trace argument passing,
  return values and stack cleanup across adapters and callbacks.
- For [Android ARM64](docs/phase-1.md#m8-android-arm64), verify ELF64
  AArch64 and eight-byte host pointers. Preserve the 32-bit Xbox guest
  ABI. Test guest structure offsets and address translation using host
  pointers above 4 GiB. Never narrow a host pointer to a guest address.
- Preserve the original C and C++ interfaces. Check base classes, member
  order, virtual function signatures and dispatch, construction and
  destruction, and calling conventions across each boundary. A class can
  keep its size while a virtual call reaches the wrong implementation.
- Distinguish a file offset, an Xbox address, an engine index and a native
  pointer. Preserve the original representation in stored data. Translate
  it at the boundary that knows the base address, valid extent and lifetime.
- Check the size and offsets of structures that cross a binary boundary
  against the matching build or format. Use compile-time checks where
  practical. Verify alignment, signedness, enum widths and calling
  conventions on each affected target.
- Keep platform handles and any extra storage with the service that owns
  them. Account for partial initialisation, failure, shutdown and restart.
  Do not change a shared engine structure to fit a host handle.
- Trace units and rounding through time and maths code. Check simulation
  ticks independently of rendered frames. Measure any difference before
  changing tolerances or compiler options.

### Menus and game data

Follow the [stock UI checks](docs/phase-1.md#stock-menu-and-loading-screen)
and [M7 sequence](docs/phase-1.md#m7-essential-desktop-enhancements).

- Trace TU screen selection, widget setup and disposal. Keep screen IDs,
  string IDs, event handling and focus order intact in stock mode. Localise
  display overrides without renaming engine symbols. Keep native C++ widget
  definitions and callbacks in their owning port module. Release callbacks
  before destroying their targets or unloading resources.
- Prefer an extension, then a narrow override. Justify replacing a screen
  when neither suffices. Retain its original path and test both paths,
  including back, cancel, failed entry and re-entry. Route actions through
  the owning service. A menu change cannot alter gameplay, matchmaking
  rules, ranking or admission. Follow the [injection rule](AGENTS.md#systemic-fixes-and-map-compatibility).
- Use the same defaults, validation and persistence for native in-game
  settings, `config.toml` and any launcher. Keep desktop settings separate
  from Xbox profiles. Test apply, cancel, reset, restart and failed writes.
  Preserve the last good configuration on failure.
- Validate untrusted map metadata, references, previews and converted
  resources before publishing catalogue entries. Track installation,
  content identity and conversion version through reads and cache lookup.
  Invalidate stale entries on changes. Keep shared resources with their
  source until all users finish. Test cancellation, removal and retry
  without publishing partial state or reusing another source's cache.
- Exercise equivalent copies, same-name variants and conflicting IDs.
  Preserve TU limits and save layouts. Keep extra identity data in the
  port. Verify selection, load, play, checkpoint restore where supported
  and return to menu separately. Reject incompatible saves and peers
  before applying state.

## Evidence and unsupported data

- Use [TU 1.5 Debug](docs/phase-1.md#establish-the-reference) for native
  behaviour. Record the TU caller, executable identity, data source, input
  and first divergent operation. Verify the result against the matching TU
  executable. Label emulator evidence and leave unverified cases open.
- Reserve `symbols`, `profile` and `sep27` for code verification only.
  Preserve the [Profile vs Shipping audit](docs/phase-1.md#m0-profile-vs-shipping-parity-audit)
  as historical evidence. Derive expected results for the port from TU Debug.
- Record the public format reference, inspected map structure or observed
  behaviour supporting a compatibility decision. Put durable evidence in
  the relevant guide, test or concise comment where necessary.
  Do not present an inferred layout or behaviour as confirmed.
- Apply the [native input rules](#native-input-safety) before accepting
  data. Keep confidential evidence local under the [publication rules](AGENTS.md#contributions-and-review).
- Refuse unsupported or unsafe data with an actionable diagnostic. Include
  the map, tag or script context and the reason where available. Do not
  silently discard scripts, substitute resources or change gameplay merely
  to make a map load. An intentional compatibility fallback needs a defined
  rationale, evidence, diagnostics and verification within authorised scope.
- Track each temporary stub with its caller, missing behaviour, limitations
  and the test that will allow its removal. Report unsupported operations
  explicitly. A stub that returns success cannot satisfy a parity check.

## Native input safety

Keep the engine in C++ and follow the [Phase 1 security requirements](docs/phase-1.md#security-throughout-phase-1).
Use the same checks in native Debug and Release. Assertions can diagnose
programmer errors. Required validation and cleanup must run without them.

- Treat files, saves, script resources and messages as untrusted.
  Verify ownership and lengths before reading or allocating.
  Check signed values before conversion and check arithmetic before
  multiplication, addition or alignment. Bound each offset, count and
  index by the containing resource and actual destination capacity.
  Check the length and termination of text. Use fixed format strings.
- Bound both input and output during conversion and decompression.
  Check actual bytes consumed and produced against the format contract.
  Publish state only after required reads and validation succeed. On
  failure, release temporary resources and preserve the last good save.
  Stop when the game cannot recover safely.
- Check sender authority, session state, sizes and rates for every
  network operation, including authenticated peers and local sessions.
  Keep remote developer commands disabled. Preserve authored gameplay
  scripts within the game rules.
- Exercise the real reader with valid inputs, limits, rejected values,
  incomplete reads and a valid retry. Confirm rejection leaves no partial
  state. Check supported data against TU on each affected platform.
- Verify compiler and linker hardening on native release packages.
  Run memory and undefined behaviour sanitizers on supported test builds.
  Record toolchain gaps and the alternative checks used. Preserve the
  original Xbox flags and comparison rules.

### Safe Rust components

For an [isolated pilot](docs/phase-1.md#incremental-use-of-safe-rust), keep
parsing in safe Rust. Forbid unsafe code in the parser crate. Accept a
bounded byte slice and return validated values or an explicit error. Bound
work and allocations. Invalid input must never cause a panic.

- When calling from C++, use a narrow [C interface](https://doc.rust-lang.org/nomicon/ffi.html).
  Document ownership, alignment, lifetime and capacity on both sides.
  Keep any required `unsafe` operations in the adapter and document why
  each is valid. Prevent unwinding across the interface.
- Use fixed-width fields and [C-compatible layout](https://doc.rust-lang.org/reference/type-layout.html#the-c-representation)
  for shared records. Check sizes and offsets in both languages. Decode
  wire bytes explicitly. Never cast them to a native structure, exchange
  engine objects or retain borrowed storage after returning.
- Keep authorisation and state changes in the owning engine service.
  Test both sides together, including failure and retry. Pin the
  toolchain and dependencies, check licences and require reproducible
  builds in the affected native CI jobs before adoption.

## Investigating systemic fixes

Scale the investigation to the defect. Keep durable findings in the
relevant guide, test or concise code comment.

### Establish the behaviour

- Describe the observed failure and expected result. Ground the expected
  result in the engine contract, documented format semantics or behaviour
  observed on a specific build and configuration. Distinguish stock
  behaviour from fixes introduced by extensions.
- Trace the relevant input through loading, conversion and runtime use.
  Inspect authored values, flags, units, ownership and lifetime. Check for
  omitted interpretation, repeated conversion and interactions with existing
  exceptions before adding another correction.
- Separate independent causes even when one map exposes them together.
  For example, check HUD glyph size and digit spacing independently.
  A single screenshot can hide a spacing error that appears with longer
  numbers.
- State why the proposed selector identifies the affected class of inputs.
  Map format alone may not identify an author's historical workaround.
  Texture resolution alone does not establish intended display size.
  If the evidence is insufficient, report the uncertainty.

### Verify the general rule

- Prefer a minimal synthetic reproduction exercising the real implementation.
  For a defect, demonstrate failure before the fix where feasible. Retain
  the reported map as a local runtime regression case when available.
- Verify that equivalent data receives the same correction under unrelated
  map names and checksums. Use valid synthetic fixtures and vary only
  identity fields that do not affect the intended behaviour.
- Include counterexamples that must remain unchanged, boundary and malformed
  inputs where relevant, and interactions with existing conversion rules.
  Check the observable result as well as the selected flags or table entries.
- For a retained exception, test both the intended match and near misses.
  Tests proving that an exception activates do not establish that its
  behaviour is correct or that a general replacement is impossible.
- Verify relevant loads, failed loads, unloads and transitions between maps.
  Renderer changes require actual visual checks alongside automated coverage.
  The platform, networking and regression requirements in AGENTS.md still apply.

### Make remaining exceptions explainable

- Keep exception selection and rationale discoverable in the owning module.
  Expose the selected behaviour and reason through appropriate load or debug
  diagnostics without logging repeatedly in draw or simulation loops.
- Record unresolved root-cause work and the evidence needed to resolve
  it in an existing project document or issue. Use a local record for
  private security work. For temporary exceptions, record what remains
  to be established.
- When replacing an exception, remove obsolete selection logic and update
  its tests and documentation in the same change. Preserve behavioural
  coverage, attribution and useful evidence.

## Readability

### Original engine vocabulary

- When writing C or C++ for the port, read a nearby TU 1.5 Debug implementation and
  trace a caller. Match its declaration order, indentation, braces, section
  headings and comment style. Use the original names and units at the
  game interface. For example, keep [`pitch_in_cents`](versions/02.09.27.09809_TU1.5/source/sound/sound_manager.cpp#L2314-L2323)
  in cents until the audio service converts it to a playback rate.
- Keep original names for functions, macros, constants, types, fields and
  variables. Use the same engine term for the same thing at every call site.
  Rename only to correct a misleading name, resolve a real conflict or
  reflect a necessary change in meaning. Explain any non-obvious rename.
- Reuse original constants where the meaning matches. Keep compile-time
  limits intact. If a port feature needs more storage, manage it in that
  feature without changing the engine's limits.

### References and source provenance

When a name, type or behaviour is uncertain, check nearby callers and
consult the relevant references.

- Use matching program database (PDB) symbols to check original names and
  types where the build records them.
- Publicly available human-authored source code can show how a subsystem
  groups state and how callers use it.
- Publicly available human-authored documentation, such as a format
  specification, can explain what a field represents and which units it uses.

Identify the build, source revision or document section you relied on.
State what remains uncertain. Follow the
[SDK and provenance rules](AGENTS.md#xbox-sdk-game-data-and-dependencies).

### Plain language and simple code

- Write names, comments and diagnostics in the words a programmer working
  on this subsystem would use. Say what the function does or the value
  holds. Distinguish an index from a count and ticks from seconds.
- Name an operation for what its caller asks it to do. Avoid vague labels like
  `context`, `payload` or `manager` when the engine already has a precise
  name. Keep technical terms that carry a specific meaning.
- Keep decisions close to the state they change. Prefer direct conditions,
  early returns and short call paths. Extract a helper for a meaningful
  operation. Avoid chains of wrappers, deep nesting and abstractions for
  hypothetical future uses.
- Keep related fields with the same lifetime together. Use the narrowest
  scope that works. Make it clear who sets, reads and clears shared state.
- Explain constraints in ordinary English. For example, “Saving the
  profile ends the edit.” Skip filler and invented jargon. If a simple
  operation needs a long explanation, simplify the code first.

## Code and comments

- Match the surrounding C or C++ conventions, layout and comment density.
  Check the actual compiler settings for each affected target. Keep plain
  `/* ... */` comments and `/* ---------- name */` sections where used.
  Avoid decorative blocks and Doxygen tags in engine code.
- Explain why a constraint matters. Ask what a future maintainer might
  reasonably change if the comment were removed. If that change would
  break matching, ownership, ordering or gameplay, explain the risk and
  the condition that makes it necessary. Use as much space as it takes.
- Avoid narrating statements, repeating agent instructions or recording
  edit history. Follow the [source rules](AGENTS.md#the-games-sources)
  for `port:` markers. For example, a comment such as
  `/* port: the audio thread reads this buffer until shutdown */`
  explains why freeing it earlier would be unsafe.
- Leave generated files and vendored dependencies alone when making style
  changes. Change the generator and verify its output when generated
  behaviour needs to change.

## Working and review method

- Resolve routine implementation choices within the user's authorised
  scope. Ask about missing requirements or consequential tradeoffs that
  cannot be resolved from the instructions and evidence. Explain why the
  answer matters. Do not repeatedly request approval already given.
- For reproducible bugs and new logic, prefer a regression test that fails
  before the fix and exercises the real implementation. If automation is
  impractical, explain why and record a repeatable alternative check.
  Use document checks for documentation-only edits.
- Choose tests by the failures they catch. A regression that takes several
  map changes or a reconnect to reproduce needs that sequence even when
  the fix is one line. Keep distinct cases for boundaries, lifetimes,
  platforms, wire formats, untrusted input and authority. Share setup and
  document local prerequisites. Keep retail data out of fixtures.
- Use relevant available skills through the tools the environment actually
  provides, reading their instructions when applying them. Do not require
  a particular tool or plugin installation when an equivalent check works.
- Mutation tests can establish that a regression test catches the intended
  fault. Use them selectively in isolated temporary copies. Never leave
  intentional faults in a shared working tree or run them concurrently with
  another person's build or review of that checkout.
- Communicate concise findings, decisions and remaining uncertainty. Use
  lists where helpful, without imposing a checklist on every response.

### Parallel work and review

- Agree one testable outcome, owning files, interfaces and acceptance cases
  before dividing work. Combine closely related success, failure, rollback
  and restart cases. Split unrelated changes or independent risks. Keep the
  combined diff small enough for line-by-line review.
- Obtain approval for the number and roles of subagents before delegation.
  One engineer can implement an isolated module while a second traces TU
  callers or develops regression tests in separate files. Assign each
  writable path to one owner. The lead resolves shared interfaces, reviews
  all changes together and runs integration checks. Coordinate generated
  paths, builds, time measurements and storage across the team.
- Keep the independent reviewer read-only and separate from authors.
  Give them the base and final revision, expected behaviour, failure cases
  and remaining risks. Record their findings separately from the lead's
  self-review. Repeat affected reviews and checks after corrections. A local
  review cannot satisfy a required hosted approval.

### Build and verification changes

Compare the [same workload](docs/workflow.md#acceptance-measurements) before
and after each optimisation. Preserve build inputs, diagnostics, checks and
failure propagation. Validate reusable dependencies against their pins.
Separate cache entries by platform, architecture, toolchain, flags, build
configuration, source and dependencies, including generated inputs. Bound
storage, isolate writers and test invalidation and clean fallback.

Use trusted local tools to collect evidence tied to the reviewed revision.
Reject incomplete, stale or contradictory evidence. Keep the publication
review, human decisions, branch protections and [cleanup checks](AGENTS.md#contributions-and-review)
in force. Publish only screened summaries. Keep CI builds clean and preserve
the [Xbox matching rules](docs/phase-1.md#matching-dependencies-and-native-builds).

## Design, maintainability and final implementation review

### During implementation

Check the design against existing interfaces, state ownership, failure
handling and platform constraints as each part takes shape. Test each
part before building on it. Require an independent reviewer for security
fixes, including changes to input validation. For other changes where a
mistake could corrupt saves or break simulation agreement, seek independent
review where available. Obtain approval before delegating work. Record
any unresolved risk and run the required checks regardless of who
reviewed the change.

### Final pass

Complete this pass for each change and the combined
[milestone review](docs/phase-1.md#code-review-at-every-milestone).

- Read the combined diff from its callers, including declarations, settings,
  build changes, tests and docs. Keep unrelated renames and formatting out.
- Trace callers, callbacks and build configurations before removing dead
  code. Remove redundant wrappers and temporary instrumentation introduced
  by the change. Condense repeated logic and reuse existing functions and
  constants where meaning and ownership agree. Preserve apparently redundant
  constructs in matching code. Even an unused local can affect the Xbox
  compiler's stack layout.
- Check for repeated work, allocations and retained resources, especially
  in rendering, simulation and networking. Measure the same workload before
  and after optimisation. Recheck output, timing and deterministic results.
- Check all supported configurations before dropping a stub or dependency.
  Keep bounds checks, diagnostics, compatibility paths, source credits and
  evidence. Keep separate implementations where isolation requires them.
- Remove duplicate tests only after verifying that the remaining cases
  catch the same failures. Never weaken a test to make it pass.
- Simplify only within scope. A smaller diff is useful when it is still
  correct and easy to read. A sound implementation needs no cosmetic rewrite.

## Verification and reporting

Follow the [build and test rules](AGENTS.md#building-and-testing).
Choose checks that exercise the affected operations and their callers.

For Phase 1 behaviour changes, add or extend a regression case and run the
relevant [automated comparisons](docs/phase-1.md#m0-automated-comparison-tools)
on both desktops and, from M8, Android ARM64. Replay the same inputs
and report the first difference.
If a tool or reference is unavailable, record the blocked check and a
repeatable test. Keep fixture results separate from TU behaviour and retail data verification.

| Change | What to verify |
| --- | --- |
| Feature or setting | Stock defaults, enabling, disabling, save and reload, cleanup and session transitions |
| Map or resource loading | Valid and malformed inputs, shared resources, failure recovery, unloading and loading a different map |
| Scripts and campaign state | Representative execution, limits, checkpoints, restart, progression and return to the menu |
| [Physics and simulation](docs/phase-1.md#native-havok-adapter) | Preserve Havok units, body activation, contacts and callback order. Compare state at the same tick with fixed inputs and seeds, including after checkpoint restore. |
| Network play | Authority, joining, peer agreement, synchronisation, disconnects and protocol compatibility for the affected modes |
| [Ranking and matchmaking](docs/phase-1.md#ranking-and-matchmaking-parity) | Compare TU Debug client decisions and Blam-Network results with identical rules, parties, candidate order and standings. Distinguish local service fixtures from live matches. |
| Rendering and UI | Real output at relevant resolutions, aspect ratios and split-screen layouts. Check focus, navigation, prompts and hit areas with the affected input methods |
| [NV2A to Vulkan](docs/phase-1.md#nv2a-graphics-through-vulkan) | Preserve ordered device state across Direct3D calls and direct push-buffer writes. Compare the first divergent draw, intermediate targets and presented frame. |
| [MCPX audio](docs/phase-1.md#mcpx-audio-through-sdl3) | Verify 3D positioning, light four-channel HRTF, Doppler applied once, effect routing and reverb. Compare channel output before SDL3 conversion and at playback. Flag any missing effect. |
| Platform services | Startup, failure, shutdown, resource recreation and the affected desktop or Android lifecycle events |
| Performance | Comparable gameplay, settings and hardware. Report sustained and average frame rates, time below target and the longest stretch below it |
| Upstream conflict resolution | The behaviour affected by each conflict, including the upstream change and the native port integration |

Record the tested revision, target, build configuration, relevant settings,
maps, modes and outcomes. Distinguish discovery, loading, entry into
gameplay, tested transitions and full campaign completion. Report local
and cross-platform runs separately. Identify skipped checks, failures,
unavailable tools and CI results.

Briefly report the review scope, outcome and unresolved limitations.
Distinguish self-review from independent review.

## Git and upstream contributions

Keep each change focused and independently verifiable. Review the whole
branch against the intended base. Keep unrelated fork changes out of
upstream contributions. Preserve useful local tests and documentation
even when they are outside the scope of a particular contribution.
Revalidate affected builds after resolving conflicts or changing the base.
