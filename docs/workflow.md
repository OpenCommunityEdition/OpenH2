# Workflow measurements

Follow the [W0–W5 plan](phase-1.md#development-workflow-optimisation).
Track two questions separately. How quickly can we get a trustworthy result?
How much work did it take to get that result?

## W0 baseline

These six consecutive storage PRs used the same [workflow at the baseline](https://github.com/OpenCommunityEdition/OpenH2/blob/246aa520546c36b34cd6bfd92cf0eb00885b07c4/.github/workflows/port.yml).
Each row links the final revision's successful `pull_request` run, attempt 1.
All times are seconds. The platform columns overlap.

| PR and run | Head | Windows x86 | Linux x86 | Elapsed | Runner total |
| --- | --- | ---: | ---: | ---: | ---: |
| [199](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52759562920) | `bfece87d` | 697 | 750 | 754 | 1447 |
| [200](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52762759009) | `53a7549a` | 749 | 433 | 751 | 1182 |
| [201](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52765391770) | `60cd9eaf` | 473 | 751 | 754 | 1224 |
| [202](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52768088730) | `9e5787fa` | 535 | 551 | 554 | 1086 |
| [203](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52770706361) | `fdd5f003` | 737 | 395 | 739 | 1132 |
| [204](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52774414541) | `92875132` | 737 | 566 | 740 | 1303 |
| **Median** | | **717** | **558.5** | **745.5** | **1203** |

Read the run and jobs for the same head and attempt. Elapsed time starts at
workflow creation and ends when both platform gates have finished. Include
queueing, setup, uploads and gate jobs. Sum each job's start-to-finish time
once for runner use. Keep the OS breakdown since costs can differ. For a
split platform, time its first job start through its gate's completion.
Report retries, superseded revisions and failures separately, including
their cost. Keep pushes to `main` separate from PR timings.

From the merge of #198 to the merge of #204 took 6,470 seconds. Opening
through merging those six PRs took 4,911 seconds in total. Review and local
checks ran during hosted work. Avoid adding overlapping times or attributing
every second of CI to idle time.

### Where the time went

Mean step durations from the same six runs, rounded to seconds.

| Check | Windows | Linux | Dependency to preserve |
| --- | ---: | ---: | --- |
| TU Debug and Release | 219 | 190 | Compare Release blockers to the same Debug build. Keep both caller suites and link attempts. |
| September link and entry | 104 | 95 | Retain the Windows failure case and both Linux Vulkan paths. |
| September boot survey | 49 | 105 | Supply headers first and keep the original compiler selection. |
| Standalone host and SDL3 | 83 | 48 | The host supplies the runtime for later checks. |
| Instrumented inputs | 64 | 41 | Preserve instrumentation and the target toolchain. |
| Python discovery | 55 | 20 | Retain all discovered tests and deliberate failures. |

### Local control

At `246aa520` the [full local command](#acceptance-measurements) took
**118.67 seconds** once on Windows x86 with Clang 23.1.4, no ISO and fresh
game object directories. Pinned SDL3 dependencies were already built.
Debug compiled 632 of 810 TU units and Release 629. Both isolated suites
passed. The game links still had 1,557 and 1,569 unresolved references
respectively. Use paired repeats for the decision. This single run only
establishes the workload.

## W1 hosted checks

The [workflow](../.github/workflows/port.yml) runs two jobs per platform
on separate clean runners. The host job builds SDL3 for the desktop checks
and September verification. It keeps the Windows boot survey before the
compiler switch. The TU job runs instrumented tests, builds its own pinned
dependencies and compares Debug and Release together. Each job uploads its
own diagnostics. The Windows x86 and Linux x86 gates run even after a failure
and require both corresponding jobs to succeed.

Only the Windows LLVM download is shared between runners. A push to main
can save the archive under its exact version and digest. Both jobs verify
it before extraction and download it again on a miss or checksum mismatch.
No compiled project output crosses jobs. Include repeated checkout, setup,
SDL3 builds and gate time in the runner total.

## W2 local compilation

Use the clean command below for CI and final verification. For repeated
local TU inventories, install [ccache 4.14.4](https://github.com/ccache/ccache/releases/tag/v4.14.4)
on PATH alongside Clang. After the [storage preflight](../AGENTS.md#workflow-measurements-and-storage),
pass a dedicated, trusted directory inside the isolated run. For example,
with the shell variable `run` set to that run's absolute path, use

```sh
python port/build.py game --report-only --check-release --cache-dir "$run"
```

The [cache setup](../port/tools/native_cache.py) uses a local
`openh2-tu-x86` subdirectory. Budget for the 128 MiB cleanup target plus
temporary writes, builds, fixtures and concurrent compiles. Use a separate
directory per checkout and writer. Never import caches or share them
with CI. Keep the toolchain fixed during a build. Remove the disposable
cache with its run after checking paths.

Each configuration hashes Clang and uses its own namespace. Every unit
goes through the preprocessor again so changed includes, generated headers
and changed search order take effect. Fresh temporary paths can cause
misses. Check hits and misses separately for Debug and Release. Only
successful object compilations can be reused. Recheck object format,
link results and caller behaviour every time. An unavailable tool or cache
directory falls back to direct compilation. Omit `--cache-dir` to diagnose
any disagreement with a clean build.

## W3 review and cleanup

Use trusted copies of the [PowerShell collector](../port/tools/pr_evidence.ps1)
and [Python verifier](../port/tools/verify_pr.py). Check the caller, scripts
and build rules before running them. Run from a clean, reviewed checkout.
Use the normal [storage checks](../AGENTS.md#workflow-measurements-and-storage)
and matching prerequisites. Keep authentication in the caller. Its
`$request` script block takes a GitHub API path and optional JSON request
body as a hashtable. It returns the decoded response as one object,
including an empty array for an empty list. Use the existing sign-in
for GET requests and the GraphQL review query. Never log the request
headers, responses or private review evidence.

After publication screening, both line-by-line and independent reviews,
and the required tests, supply the PR number, feature branch, original
base and reviewed head. Set each review variable to the full commit ID
actually approved in that review. In PowerShell 7, with `$tools` pointing
at the trusted tools directory, run

```powershell
$ErrorActionPreference = 'Stop'
& "$tools/pr_evidence.ps1" -Request $request -Number $number -SelfReview $self -IndependentReview $independent |
    python -I -B "$tools/verify_pr.py" $number $branch $base $head
if ($LASTEXITCODE) { throw 'Check the PR evidence' }
```

The collector requests the latest native PR run for the head, its jobs,
reviews and thread status. The verifier checks the snapshot, runs
`ninja progress` and checks all four named totals. Keep the resulting
summary local. Review attestations come from the operator. Check affected
units, diagnostics, runtime results and required hosted approvals separately.
Stop on missing or ambiguous evidence. Resolve the cause and collect again.
Refresh before merging with the expected head and ordinary branch protections.
The verifier has no merge operation.

Only with cleanup permission, after a two-parent merge and a fast-forward
update of `main`, use the confirmed merge SHA and the original PR inputs.

```powershell
& "$tools/pr_evidence.ps1" -Request $request -Number $number -Merged |
    python -I -B "$tools/verify_pr.py" $number $branch $base $head --cleanup $merge
if ($LASTEXITCODE) { throw 'Inspect both branch tips before retrying' }
```

Cleanup requires the project origin, ordered parents and the reviewed tree.
It guards remote deletion with the expected head, confirms remote absence,
then checks the local branch again and deletes only that exact ref. A failure
can leave the local branch in place after remote deletion. Inspect both
sides and preserve any new work. Check the push workflow separately.

## W4 team trial

For a change with separate implementation and test work, agree on the
inputs, outputs and failure cases before assigning files. Keep small
changes with one author. See the [team rules](../CODINGSTANDARDS.md#parallel-work-and-review).

For this trial, one engineer implemented the [timing calculation](../port/tools/workflow_times.py)
and a second independently wrote [synthetic tests](../port/tests/test_workflow_times.py).
The lead checked both files together, ran the tests and compared three
hosted runs with the individual job records. A separate reviewer checks
the entire PR. No contributor approves their own work.

To repeat the comparison for a W1 or later PR, use the authenticated
request function described above. Check the run ID against the PR and
reviewed head. Use the full history of that run, including failed attempts.

```powershell
$project = 'repos/OpenCommunityEdition/OpenH2'
$run = & $request "$project/actions/runs/$id"
$attempts = foreach ($i in 1..$run.run_attempt) {
    & $request "$project/actions/runs/$id/attempts/$i/jobs?per_page=100"
}
@{run = $run; attempts = @($attempts)} | ConvertTo-Json -Depth 30 -Compress |
    python -B "$tools/workflow_times.py"
if ($LASTEXITCODE) { throw 'Inspect the attempts and job records' }
```

All results are in seconds. `elapsed` includes the initial queue and waits
between attempts. `queue` measures time to the platform's first job.
`span` then runs through its final gate. `runner` sums job durations,
including concurrent jobs. `attempts` gives runner use for each attempt.
Partial reruns, missing timestamps and incomplete jobs need separate
investigation. Record superseded commits separately. Timing never replaces
[PR verification](#w3-review-and-cleanup).

## Coverage required at every stage

Use the [original steps](https://github.com/OpenCommunityEdition/OpenH2/blob/246aa520546c36b34cd6bfd92cf0eb00885b07c4/.github/workflows/port.yml)
as the minimum on both PRs and pushes to `main`. Compare commands, options,
inputs and observed results by OS. Retain new checks as they land.

- Keep read-only permissions, pinned actions and inputs, unpersisted checkout
  credentials, compiler order, architecture, timeouts and independent failure
  reporting. Never include private files, SDKs, symbols or credentials.
- Run the x86 probe, September replay and identifier checks, pinned heap
  comparison, host build, boot inventory, memory, file recovery and entry tests.
- Run Python discovery, instrumented inputs and both TU caller suites. Compare
  unit identities, blocked paths, entry references, unresolved names, ABI,
  link errors and expected runtime outcomes. Investigate every difference.
- Retain the separate boot, September and TU diagnostic uploads per OS with
  their existing names and missing-file failures. Run offline DVD, input,
  audio and restart checks and the Linux X11 presentation and resize test.
- Keep [Xbox matching](phase-1.md#matching-dependencies-and-native-builds)
  local. Record all four results on the final revision. Preserve affected
  unit rebuilds and clean milestone verification. Keep matching, native
  build, isolated behaviour and live parity conclusions separate.

## Acceptance measurements

1. **Hosted feedback.** Use the first three or more consecutive qualifying
   final PR heads from W1 onwards with the proposed layout and comparable
   workload. Report all samples, median, range, runner use, queue times,
   failures and retries. Restart the series after a material layout change
   and retain earlier results. Require a median of at most **596.4 seconds**
   (20% faster than W0). Report the change in total runner time against
   1,203 seconds and explain extra setup or duplicate work. The earlier
   4–7 minute estimate is a stretch target.
2. **Local iteration.** On the same host and source, time the full command
   below with a clean build, empty cache and warm cache. Use at least three
   paired clean and warm runs, alternating order. Include a repeat after
   one source edit and exercise shared and generated header changes. Use
   isolated copies for edits. Require a lower median warm elapsed time with
   identical results and show which compilations were reused. Report cold
   overhead, tool versions, hits, misses, peak space and cleanup. Do not
   extrapolate one host's savings to the other.

   ```sh
   python port/build.py game --report-only --check-release
   ```

3. **Correctness.** Compare clean and incremental builds on identical inputs.
   Test compiler, flag, configuration, target and dependency changes, damaged
   or missing cache entries, capacity exhaustion and interrupted runs. Require
   correct invalidation or clean fallback. Never reuse a failed compilation,
   link, test, approval or matching result. Keep the default clean path.
4. **Review and automation.** Record PR creation, review and merge times,
   revisions, accepted behaviours and reruns per package. Exercise a stale
   head, changed base, missing, failed, skipped or cancelled jobs, incomplete
   matching, unresolved reviews and moved branch tips. Each must prevent
   the affected operation. Check the successful path through a real PR.
   Report engineer handoffs, overlap and rework. PR count alone cannot
   measure engineering throughput.
5. **W5 decision.** Review the combined diff and reconcile every original
   check with its new location and final result. Require zero missing cases,
   unexplained differences, privacy violations or storage overruns. Publish
   the measured comparison and limitations. If coverage changes or speed
   does not improve as required, correct the cause and repeat the affected
   measurements. Leave sign-off open until the evidence supports it.

## W5 results

**Keep the split hosted checks and leave local caching opt-in.** The median
time to hosted feedback fell **42.5%**. The median warm local run took
**7.3%** less time. Both met the [W0 criteria](#acceptance-measurements).
We saw higher runner use and no improvement in average end-to-end PR time.

### Hosted feedback

These are all four consecutive final PR revisions from W1 through W4.
Times are seconds. Paired numbers show Windows then Linux. Initial queue
time runs from workflow creation to the platform's first job. The platform
span includes the final gate. All attempts count, including the failed one.

| PR and run | Head | Queue | Platform span | Elapsed | Runner use by OS | Runner total |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| [206](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52793107783) | `16e8cab9` | 4 / 3 | 460 / 458 | 464 | 778 / 700 | 1,478 |
| [207](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52795505980) | `2f2c4a72` | 2 / 2 | 364 / 362 | 366 | 653 / 614 | 1,267 |
| [208](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52798815237) | `b1881780` | 2 / 3 | 1,705 / 1,524 | 1,707 | 1,477 / 2,021 | 3,498 |
| [209](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52804459925) | `0cb4bad5` | 3 / 3 | 362 / 391 | 394 | 704 / 659 | 1,363 |

| Measure | W0 · six PRs | W1–W4 · four PRs |
| --- | ---: | ---: |
| Initial queue range | 2–4 | 2–4 |
| Median elapsed | 745.5 | 429 |
| Elapsed range | 554–754 | 366–1,707 |
| Mean elapsed | 715.3 | 732.8 |
| Median runner use | 1,203 | 1,420.5 |
| Mean runner use | 1,229 | 1,901.5 |
| Total runner use | 7,374 | 7,606 |

Median runner use rose 18.1%. Both clean jobs need checkout and setup,
and TU builds its own SDL3. The push after #206 saved the verified LLVM
archive. The next PR restored it and verified the digest. On #208 the
[Linux host download timed out](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52798815237/attempts/1).
Its gate failed. The two complete attempts used 2,090 and 1,408 runner
seconds. The median of just the first three PRs was 464 seconds, also
below the 596.4 second limit.

Superseded revisions consumed additional runner time outside both final
revision samples. W0 had [a cancellation](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52758674545)
and [a successful run](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52762274909)
using 1,867 and 1,164 seconds. W1–W4 had successful earlier revisions of
[207](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52795202374)
and [208](https://github.com/OpenCommunityEdition/OpenH2/actions/runs/52798437284)
using 1,649 and 1,206 seconds. Pushes to main remain separate.

### Local builds

Windows x86, Clang 23.1.4, ccache 4.14.4, head `2f2c4a72`. Each run used
the full TU report and Release checks with pinned SDL3 already built.
The empty cache took **111.27 s**, 30.7% above the clean median.

| Order | Clean | Warm | Reused Debug / Release objects |
| --- | ---: | ---: | ---: |
| Clean then warm | 85.77 s | 78.89 s | 655 / 652 |
| Warm then clean | 85.11 s | 79.80 s | 655 / 652 |
| Clean then warm after one source edit | 85.11 s | 77.62 s | 654 / 651 |
| **Median** | **85.11 s** | **78.89 s** | |

The isolated edit rebuilt one object in each mode. Counts include 23 port
units. The 178 Debug and 181 Release compilation failures ran again.
Both link inventories and caller results matched the clean runs. At these
medians it took five warm runs to recover the cold overhead. No Linux
cache speed was measured.

A preliminary run stopped at a conservative estimate for temporary saves.
After checking cleanup, we budgeted 1,900 MiB per case. Sampled output
peaked at 1,491.01 MiB for the series. Disposable files were removed.
Separate fixtures checked compiler and target changes, flags, shared and
generated headers, failed compiles, damaged and missing entries, eviction,
interruption and an unusable cache directory.

### Review and coverage

The four PRs took 516, 822, 1,879 and 453 seconds from opening to merge.
The full interval from merging #205 to merging #209 was 4,483 seconds.
That averages 1,121 seconds per package against 1,078 in W0. The workloads
differ in scope. The timing trial alone cannot establish a gain in
engineering throughput.

Review overlapped hosted checks. #207 corrected compiler identification
for aliases. #208 corrected the branch check for a same-commit child ref.
Both fixes received another review and full verification. A live check
rejected an incomplete PR. After both gates passed, the verifier confirmed
the reviewed head and the merged tree before cleanup. In #209 two engineers
delivered separate implementation and test files against one interface.
The lead ran both together without interface rework and checked the
earlier run records during CI. Independent review remained separate.

| Original coverage | Where it ran and what was checked |
| --- | --- |
| Probe, replay, build IDs, heaps, host, boot inventory, memory, Python, files and September entry | Host job on each OS. All 151 original Python test names remained and 19 workflow tests were added. |
| Offline, input, audio, restart and presentation | Host job. Same platform conditions, including X11 resize and Vulkan checks on Linux. |
| Instrumented inputs and TU Debug and Release | TU job. Both link attempts, isolated caller suites and Release blocker comparison retained. |
| Boot, September and TU reports | Six uploads per successful attempt. Unit identities, blockers, entry, objects, toolchain, flags, unresolved names and link errors matched #204. |
| Platform decisions | Each gate rejected all 24 non-success combinations in the local trial. The Linux timeout exercised failure on a hosted runner. |
| Xbox | Four complete local reports on each reviewed head. No changes to matching source, flags, manifests or reference inputs. Require the clean rebuild at sign-off. |

Object matching covers functions. Keep the [known standalone differences](m0-retail.md#standalone-checks)
and data comparisons separate. The TU Debug inventory still has 1,557 unresolved references on Windows
and 901 on Linux. These checks do not establish a playable game or close
[R3](phase-1.md#tu-15-migration), [S3 or S5](phase-1.md#security-throughout-phase-1).
