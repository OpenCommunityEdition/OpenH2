# Notes for OpenH2 agents

OpenH2 is the native port of the Halo 2 Xbox decompilation to Windows,
Linux and Android. The Xbox game is the reference for engine behaviour.
Keep the decompiled game recognisable and the platform work separate.

## Before each assignment

Read this file and [CODINGSTANDARDS.md](CODINGSTANDARDS.md). Briefly
confirm which preservation and isolation rules apply to the task before
implementation. Check the working tree, branch and relevant project
instructions. Preserve unrelated work.

Use the actual OpenH2 checkout to establish the source revision, layout,
build options and available checks. As each target comes online, document
its verified commands and prerequisites. Do not assume another port's
toolchain, file structure, supported data formats or network protocol.

Handle routine integration within the agreed scope directly. Ask only
when the evidence and instructions leave a consequential decision open.
Explain why it matters and continue any independent work. Do not request
approval twice for the same work.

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
- Preserve original gameplay, including original bugs. Confirm intentional
  gameplay changes with the user before implementing them. Fix port
  regressions against the Xbox reference. Verify that a visual correction
  leaves gameplay unchanged.
- Identify the reference build and distinguish original hardware results
  from emulator observations, decompilation gaps and port regressions.
  Report uncertainty where the evidence does not settle the difference.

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

Trace how the game assigns authority and synchronises state before
changing either side. Validate message sizes, indices, rates and sender
authority before acting on network input. Review changes to wire data
and simulation agreements for version compatibility. Update the protocol
version for incompatible changes and explain why. Test both peers,
including rejection of incompatible data where applicable.

## Xbox SDK, game data and dependencies

- Never read or copy proprietary Xbox SDK headers or material derived
  from them. Implement the required interfaces independently using
  permitted evidence. Record the [source of names and layouts](CODINGSTANDARDS.md#references-and-source-provenance).
- Keep retail game files, extracted assets, symbols and local test data
  out of version control and release packages. Do not embed them in code
  or test fixtures. Record the origin, permissions and credits for any
  redistributable replacement art or fonts.
- Check the project's licence and dependency terms before incorporating
  third-party code. Preserve notices and attribution. Keep vendored sources
  unchanged and record the upstream, version or revision, licence,
  checksum and purpose.

## Building and testing

Use the build definitions, tests and CI workflows present in the checkout.
Restore local build options after experiments. Build and test each
affected target. Shared engine and platform changes concern Windows,
Linux and Android. Report unavailable targets and missing prerequisites
explicitly. A successful build establishes compilation only.

Exercise the real implementation. Follow the
[verification guidance](CODINGSTANDARDS.md#verification-and-reporting)
for runtime checks. Use isolated, asset-free fixtures where practical.
Keep runs that require the user's game data local.

### Test isolation and cleanup

- Run at most two game instances concurrently during automated tests.
  Use isolated data and save folders, hidden windows or a virtual display.
  Stop only processes you started.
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

## Git and collaboration

- Use descriptive branch names without a `codex/` prefix. Work directly
  unless the user requests a separate worktree. Obtain explicit approval
  before delegating, stating how many agents would help and why.
- Keep commits focused. Use a short sentence for the subject and explain
  why the change was needed and what was checked in the body. Preserve
  authorship and use `git cherry-pick -x` when taking a commit from a fork.
- The user handles pull requests. Write or update a PR description only
  when explicitly requested. Lead with the effect, explain the cause and
  include results, risks and skipped checks. Include before and after
  captures for visual changes.
- For requested upstream merges, preserve upstream history and OpenH2
  integration, including these two project guides unless explicitly
  asked to change them. Verify each conflict resolution. Do not rewrite
  published history without authorisation.

## Final review

Review the design before substantial work and each meaningful phase as
it lands. Read the combined diff, including tests and documentation,
against the intended base. Complete the
[simplification pass](CODINGSTANDARDS.md#final-pass).

Check that every change belongs in its module, that the original names,
limits and unrelated behaviour remain intact, and that regression tests
exercise the fault. Run the affected checks on the final result. Recheck
paths changed after validation. Report results, gaps and cleanup honestly.
