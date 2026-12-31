# Notes for OpenH2 agents

OpenH2 uses the matching Halo 2 Xbox decompilation. Phase 1 targets
32-bit x86 Windows and Linux first, then Android ARM64 in M8.
Preserve the 32-bit Xbox guest ABI and all Xbox matching builds.

## Before each assignment

Read this file, then [CODINGSTANDARDS.md](CODINGSTANDARDS.md). For every
Phase 1 assignment, also read the [implementation plan](docs/phase-1.md).
Identify the [milestone](docs/phase-1.md#implementation-order), affected
builds and subsystem, dependencies and required checks. Check the working
tree, branch and relevant project instructions before editing. Preserve
unrelated work.

Use the actual OpenH2 checkout to establish the source revision, layout,
build options and available checks. As each target comes online, document
its verified commands and prerequisites. Do not assume another port's
toolchain, file structure, supported data formats or network protocol.

## Phase 1 scope and references

- Use March 20, 2007 TU 1.5 Debug (`tu15_debug`) as the sole game source
  and behavioural authority on every platform. Verify expected results
  against its matching `halo2debug.xbe`. Keep native implementations under
  [`port/`](docs/phase-1.md#native-port-layout), outside matching source trees.
- Reserve September 15 `symbols` and `profile` and September 27 `sep27`
  for code verification only. Keep the existing sep27 checks separate
  from TU builds and parity results. Never mix revisions in the game target.
- Use the [original retail ISO](docs/phase-1.md#establish-the-reference)
  for game data. Keep the disc unchanged. The Shipping executable identifies
  the disc and supports historical comparisons. Where results differ, follow
  TU Debug. Record missing TU evidence in the [R3 audit](docs/phase-1.md#tu-15-migration).
- Preserve the [full launch feature set](docs/phase-1.md#day-one-player-experience).
  Support native mouse and keyboard alongside controllers.
- Finish every M0–M6 parity check and the [release rehearsal](docs/phase-1.md#m6-release-rehearsal)
  on both desktops before starting [desktop enhancements](docs/phase-1.md#m7-essential-desktop-enhancements).
  Verify MCC alone in M7.1, Vista alone in M7.2 and simultaneous sources
  and compatible custom maps in M7.3. Add UI extensions and desktop options
  only in M7.4. Keep the retail ISO path independent throughout.
- Start [Android ARM64](docs/phase-1.md#m8-android-arm64) only after M7
  passes. Keep 32-bit guest addresses separate from 64-bit host pointers.
  Require all [seven installation combinations](docs/phase-1.md#installation-matrix)
  on each of the three platforms before publication.

## Native security

- Keep the TU 1.5 Debug engine in C++. Apply the [Phase 1 security requirements](docs/phase-1.md#security-throughout-phase-1)
  to every native target. Preserve Xbox matching and valid gameplay.
- Consider [safe Rust](docs/phase-1.md#incremental-use-of-safe-rust)
  only for isolated new components, starting with network message parsers.
  Follow the [interface rules](CODINGSTANDARDS.md#safe-rust-components).
  Keep validation fixes independent of language adoption.
- Treat files, saved data, peers and services as untrusted. Follow the
  [native input rules](CODINGSTANDARDS.md#native-input-safety) in Debug
  and Release. Keep remote developer commands disabled in both.
- Keep original security reports, private case records, sensitive fixtures
  and traces local. Never put them in Git, issues, PRs, CI or packages.
  Record the evidence and next test locally when public documentation
  would disclose private details.

## Decompilation preservation

For object matching, use the Xbox revision and configuration of the
object under test. The [project layout](docs/project.md) describes how source
files map to original objects and what the comparison covers.

| Xbox revision | Matching targets | Source tree |
| --- | --- | --- |
| `02.09.15.09656` | `symbols` and `profile` | `versions/02.09.15.09656/source` |
| `02.09.27.09809` | `sep27` | `versions/02.09.27.09809/source` |
| `02.09.27.09809_TU1.5` | `tu15_debug` | `versions/02.09.27.09809_TU1.5/source` |

- Check both September 15 configurations when changing their shared
  source. Check September 27 and TU 1.5 separately when affected. Use the
  [pinned reconstructed map](docs/setup.md#xbox-tu-15-debug) for TU 1.5.
  Preserve differences between revisions. Evidence from another build can
  explain a discrepancy but does not justify importing its behaviour.
- When a port hook is necessary, keep it out of the Xbox compilation path and
  verify that the affected objects still match. Preserve compiler flags,
  object lists and symbol mappings. Never mask a regression by excluding
  a function or weakening a comparison.
- Require [fresh local Xbox object matching](docs/phase-1.md#matching-dependencies-and-native-builds)
  before and after changes that can affect Xbox output, including header
  and build changes. Follow the [matching guide](docs/matching.md) for each
  affected unit and compare all four totals from `ninja progress`. If the full
  build is blocked, run all supported unit checks and report the gaps.

After setup, check the corresponding math unit in each configuration.

```sh
python tools/match.py -v symbols math/integer_math.cpp
python tools/match.py -v profile math/integer_math.cpp
python tools/match.py -v sep27 math/integer_math.cpp
python tools/match.py -v tu15_debug math/integer_math.cpp
```

## Engine preservation and module ownership

Preserve the Xbox engine's behaviour, names, data layouts and compile-time
limits. Before editing, read a nearby implementation and trace a caller.
Check the actual input and state at the first point where the result
differs from what the game expects.

| What needs to change | Where it belongs |
| --- | --- |
| A discrepancy in a decompiled operation | The original subsystem, with evidence from the corresponding Xbox build |
| An Xbox service the game calls | The port implementation of that service |
| A Windows, Linux or Android implementation detail | The affected platform's implementation |
| Behaviour shared by native targets | The shared port code, after checking its callers |
| A data format conversion | The reader or converter that knows the format |
| An optional feature | The module that owns the feature and its state |

### The game's sources

- Change the decompiled sources as little as possible. Mark each departure
  from the original with a `port:` comment, including added declarations,
  includes and blocks inside functions. Explain the reason in the style of
  the surrounding code. Keep port declarations in the appropriate header.
- Preserve original types, signatures, constants, function and variable
  names, scripts and load paths. Do not rename, hide or repurpose them to
  accommodate a port feature. Follow the [readability rules](CODINGSTANDARDS.md#readability).
- Preserve original gameplay, including bugs on valid inputs. Reject
  unsafe operations under the [native security rules](#native-security).
  Confirm intentional gameplay changes with the user before implementing
  them. Fix port regressions against TU 1.5 Debug. Verify that a visual
  correction leaves gameplay unchanged.
- Before calling a defect an original Xbox bug, record the build, input,
  reproduction steps and hardware or emulator used. Seek a reproduction
  on original hardware or corroborating evidence from the matching build.
  If the only evidence comes from an emulator, say so and leave the cause
  open.

### Feature isolation and settings

- Keep decisions, storage, limits, validation and conversions together.
  Extend an existing module first. Add only the settings, registration,
  menu entries and build changes the feature needs.
- Optional changes to the game's appearance or behaviour default to stock
  or off unless explicitly agreed otherwise. Document the default, scope
  and how to change it. Check both disabled and enabled behaviour.
- Initialise state on entry. Clear it on failed loads, unloading, disabling
  the feature, session changes and shutdown as appropriate. Use the request
  being processed to identify the owner during discovery and cleanup.
  There may be no active map at either point.
- Keep the Xbox data path independent of any additional format. If support
  for another format is requested, isolate its interpretation and extra
  storage in its own module. Check transitions in both directions.

### Menus and game data

- Preserve the [TU menu and loading screen](docs/phase-1.md#stock-menu-and-loading-screen)
  across sources. Keep a permanent stock UI regression run with all UI
  extensions off. Never disable safety checks or change online authority
  to reproduce the original presentation.
- Follow the [UI and catalogue rules](CODINGSTANDARDS.md#menus-and-game-data).
  Extend the original widgets in native C++. Document and test each
  extension, override or replacement separately. Use one settings service
  backed by `config.toml` for in-game options and any optional launcher.
- Keep player installations read-only. Resolve menu resources from the
  selected primary installation and each map's dependencies from its own
  installation. Keep conversion and caches isolated. Never bundle game data
  or let another installation conceal a missing required resource.

### Changes to shared code

These rules cover decompiled game code and shared port code. Establish
which callers rely on the current behaviour, what must stay the same and
how to check it.

- For a feature, add a call or declaration only when existing interfaces
  cannot do the job. Keep the implementation in the feature module. Avoid
  copying a whole engine routine to save one necessary call.
- A shared fix needs evidence that the common operation itself is wrong
  for supported inputs. Correct it in place. If the cause is uncertain,
  resolve it before changing shared behaviour.
- Explain why each shared change is necessary, which callers it affects
  and what you checked. Existing port calls, deduplication and line counts
  do not justify widening the change.

## Systemic fixes and map compatibility

- **Tag injection requires explicit approval from the development team.**
  Treat runtime injection as a last resort. Before requesting approval,
  show why normal loading, native definitions and resource conversion
  cannot handle the case. Document scope, risks, cleanup and regression
  tests. Approval never permits modifying a player's game files.
- Check whether the engine is interpreting authored data correctly.
  If a shader has the wrong authored flag and the engine honours it,
  report the content issue. If the port misreads the flag, fix the reader
  for every affected shader. Keep authoring decisions out of engine code.
- Before describing an asset as unmodified, compare its checksum with a
  trusted reference for the same build, region and language. Record
  missing references or differences. A mismatch alone does not establish
  corruption. Use checksums for verification only.
- Fix the cause for every input that meets the same conditions. Establish
  whether the problem comes from the engine, a conversion, malformed or
  unsupported data, or reliance on historical behaviour. Follow the
  [investigation and test guidance](CODINGSTANDARDS.md#investigating-systemic-fixes).
- Never patch individual maps or select fixes by name, checksum, tag path,
  texture name or asset fingerprint. Use validated format information,
  authored flags, structure and usage. Check for false matches. Do not
  substitute an unexplained size threshold or pixel heuristic.
- Allow an exception for a class of content only when evidence explains
  why the ordinary rules cannot safely determine the correct behaviour.
  Keep it in the responsible module. Record the evidence, activation,
  cleanup, regression coverage and conditions for removal. Verify the
  purpose of existing exceptions before replacing them.
- Preserve original maps, shared resources and authoring workflows.
  Do not rewrite a player's files or splice assets to repurpose them.
  Correct interpretation of supported data must not depend on enabling
  an accessibility or cosmetic setting. Do not silently alter content or
  expand format support to make a test pass.

## Native platforms

Keep operating system calls, window and device management, file access
and platform lifecycle handling behind the appropriate port interfaces.
Check the actual build definitions before adding platform guards.

- Preserve Xbox data layouts across host architectures. Check widths,
  packing, alignment, offsets and calling conventions at each boundary.
  Keep host pointers and handles out of fixed-width game data.
- Preserve simulation timing, arithmetic and ordering where gameplay,
  checkpoints or network agreement depend on them. Verify that changing
  the render rate leaves simulation results intact.
- Keep Android lifecycle and storage handling in the Android port. Check
  pause, resume and resource recreation when the affected code owns
  resources that may be lost. Check desktop focus and device changes
  where relevant.

### Networking

- Trace how each side assigns authority, handles commands and synchronises
  state. Validate message sizes, indices, rates and sender authority before
  acting on network input.
- Compare both readers and writers before changing a field or reusing a
  bit. A packet can keep its size and still change meaning. For optional
  additions, verify that older peers can ignore them or negotiate support
  first, and that newer peers handle their absence.
- If peers can no longer interpret each other's messages or must agree on
  a new simulation rule, update the protocol version and admission checks.
  Explain the compatibility decision and any fallback.
- Test an older host with a newer client and the reverse. For compatible
  pairs, verify joining and playing. For incompatible pairs, verify a
  clear rejection before play. Record builds, modes and untested cases.

## Xbox SDK, game data and dependencies

- The Xbox matching workflow uses locally supplied Xbox, Havok and Rockall
  dependencies as described in [SDK setup](docs/setup.md). Keep those
  files local. Never commit or redistribute SDK headers, libraries or tools.
- Implement native interfaces independently. Do not use proprietary SDK
  headers or their derivatives as references for native implementations.
  Record the [source of names and layouts](CODINGSTANDARDS.md#references-and-source-provenance).
- Keep retail game files, extracted assets, symbols and local test data
  out of version control and release packages. Do not embed them in code
  or test fixtures. Record the origin, permissions and credits for any
  redistributable replacement art or fonts.
- Check the project's licence and dependency terms before incorporating
  third-party code. Preserve notices and attribution. Keep vendored sources
  unchanged and record the upstream, version or revision, licence,
  checksum and purpose.

## Building and testing

Report three results separately. Xbox matching compares individual
functions in compiled objects. A native build checks that the target
compiles and links. Runtime checks establish which behaviours were
observed on that target.

Use the build definitions, tests and CI workflows present in the checkout.
Restore local build options after experiments. Build and test each
affected target. For Phase 1, run asset-free checks on Windows x86 and
Linux x86 in [CI from day one](docs/phase-1.md#branches-and-continuous-integration).
Add Android ARM64 CI and device checks in M8.
Keep retail files, proprietary SDKs, private captures and credentials
out of CI. Report unavailable targets and missing prerequisites.

Exercise the real implementation. Follow the
[verification guidance](CODINGSTANDARDS.md#verification-and-reporting)
for runtime checks. Use isolated, asset-free fixtures where practical.
Keep runs that require the user's game data local.

### Test isolation and cleanup

- Give each automated instance isolated data and save folders. Use hidden
  windows or a virtual display for unattended runs. Stop only processes
  you started.
- Keep fixtures bounded. After each run, including failures, retain useful
  evidence and remove your own disposable caches, test builds, duplicate
  packages and fixtures. Check disk usage and report large retained outputs.
- Verify resolved paths before deletion. Do not follow links or junctions
  into original data. Preserve maps, saves, profiles, active builds,
  toolchains, worktrees and other ongoing work. An ignored folder or a
  folder named `build` can contain valuable files.

## Documentation for code readers

Update affected guides when behaviour, named functions or the reading
order changes. For substantial work, explain the visible result, entry
point, state ownership, lifetime and limits with a concrete example.
Use relative links and verified names. Distinguish original behaviour,
port changes, inference and observed results. Check links, symbols and
commands against the checkout. Documentation-only changes need document
checks without game builds.

### Workflow measurements and storage

Follow the [workflow plan](docs/phase-1.md#development-workflow-optimisation)
and [measurement protocol](docs/workflow.md). On local and persistent hosts,
keep combined benchmark outputs across projects below 5 GiB. Leave at least
50 GiB free on C: where present and on every output volume. Apply stricter
host rules. Include caches, staged files, saves, captures and temporary builds.

- Check for interrupted runs. Use a fresh isolated run directory under the
  host's benchmark root or register a dedicated absolute output directory
  first. Account for simultaneous work and avoid overlapping batches.
- Before every benchmark, replay, profiling run, performance test or capture
  case and retry, estimate positive peak growth and require the host storage
  check to pass. Include one-off scripts. New local launchers must enforce
  the same preflight. Keep host-specific paths out of the repository.
- Monitor growth and stop before a limit. Clean up in a finally block on
  success, failure and interruption using the path checks above. Repeat the
  storage check with zero growth. Report free space, retained size and why.
  Keep existing disposable hosted CI checks independent of local disk policy.

## Engineering team

Use the [team rules](CODINGSTANDARDS.md#parallel-work-and-review) with
explicit approval. The lead owns scope, integration, private evidence,
publication and final verification. Use up to two engineers for independent
work and a separate read-only reviewer. Keep small changes solo when
delegation adds overhead. Preserve every required independent review.

While CI runs, trace the next authorised callers, prepare tests and inspect
dependencies without changing the revision under review. Start the next
feature branch from updated `main`. Report meaningful changes and blockers
without repeating unchanged status. Workflow automation cannot grant review,
merge or cleanup permission.

## Contributions and review

- Push completed OpenH2 changes and open PRs automatically, including
  security fixes. Use the repository's existing GitHub sign-in. Review
  every outgoing commit, diff, test and expected CI output for private
  material before pushing. Treat the first public push as disclosure.
- Give security fixes short, accurate titles and summaries. Report the
  effect, checks and remaining limitations in general terms. Keep detailed
  findings and reproduction steps local. Apply this rule to commits,
  review guides and release notes too.
- After opening a PR, flag the required final line-by-line review against
  this file and [CODINGSTANDARDS.md](CODINGSTANDARDS.md). Fix findings
  and repeat affected checks on the final revision. Security fixes also
  require independent review before merge. Opening a PR does not grant
  permission to merge. Never bypass branch protections.
- Create feature branches from the latest `main` and target `main` with
  pull requests. Require code review, complete Xbox matching and passing
  Windows and Linux x86 CI on the latest revision before merging. Require
  Android CI from M8 as well. After each merge, update `main` and verify
  the feature branch tip before removing it locally and on the project
  remote. Preserve new work and `main`.
- Keep commits focused. Use a short sentence for the subject and explain
  why the change was needed and what was checked in the body. Preserve
  authorship and use `git cherry-pick -x` when taking a commit from a fork.
- Give each pull request one purpose. Split substantial work into changes
  that reviewers can test independently. Use a sentence for the title.
  Open with the effect, explain the cause and include results, risks and
  skipped checks. Include before and after captures for visual changes.
- For a large or unfamiliar change, provide a short reviewer's guide.
  Give a reading order, identify changes to decompiled source and why
  they were needed, list what must remain true and explain how to run
  the tests and reproduce the result. Verify file and function names.
- Write release notes for players. Describe what changed and when they
  will notice it. Start fixes with “Fixed” and name the symptom. Use
  measured comparisons for performance claims. Keep implementation
  details in review notes and label experimental features in guides.
- During upstream merges, preserve upstream history and OpenH2 integration.
  Verify each conflict resolution. Do not rewrite published history
  without authorisation.

## Final review

Review the design before substantial work and each change as it lands.
Read the combined diff, including tests and documentation, against the
intended base. Complete the [simplification pass](CODINGSTANDARDS.md#final-pass).
Repeat this review at [each milestone from M0 through M8](docs/phase-1.md#code-review-at-every-milestone).

Check that every change belongs in its module, that the original names,
limits and unrelated behaviour remain intact, and that regression tests
exercise the fault. Run the affected checks on the final result. Recheck
paths changed after validation. Report results, gaps and cleanup honestly.

Record blocked dependencies and unverified [parity cases](docs/phase-1.md#parity-review)
with an owner and next test. Continue independent work. Keep builds internal
until the [public release checks](docs/phase-1.md#public-release-decision)
pass on Windows, Linux and Android.
