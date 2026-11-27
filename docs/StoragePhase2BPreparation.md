# Storage Phase 2B preparation — verification only

November 25, 2026 (America/Phoenix). **No cleanup, quarantine or automatic removal
is authorized.** Phase 2A's 129 exclusions remain exclusions. The new exact plan
has zero eligible entries and an empty move list. Its recorded excluded footprint
is 5,369,385,504 allocated bytes (about 5.001 GiB), not approved reclaimable space.
Same-volume quarantine would not itself free that allocation.

## Baseline and existing evidence

The private Phase 1 report measured aggregate storage. Phase 2A recorded candidate
directory identities and 4,310 individual file identities for the exact 129 paths
under headless, m23-verified, m235-verified and ninja-core CMakeFiles target .dir
directories. These recorded observations are now the new Phase 2B baseline.
They **do not prove identity continuity back to Phase 1**. Child-directory IDs and
complete file content hashes were not recorded then; a successful new scan adds
those observations prospectively. Do not reset a mismatching baseline to green.

Private preparation outputs are under
`test-results/storage-cleanup-phase2b-preparation-20261125-01/`:

- BASELINE.private.json: exact 129 directories, 4,310 member identities, original
  root/volume identity and hashes binding 90 report/configuration/inspection inputs.
- APPROVAL_MANIFEST.private.json: every exact path and its recorded identity,
  exclusion reasons, no destination, approved=false and executionAuthorized=false.
- CURRENT_REFERENCE_REVIEW.private.json: hashes and direct/own-build-relative
  references in the 62 previously reviewed configuration/packaging inputs, plus
  publication/recovery ownership review and limits.
- Interactive runs get separate new report folders. Original reports stay intact.

All 62 existing dependency/configuration input hashes match Phase 2A. Current
Release/Debug and SDK graph inspection remains static, without configure, build,
CTest discovery or Ninja execution. Own historical recipes still require their
compiler intermediates when those builds are resumed; their age does not establish
retirement. Current glslang still depends on out/build/verified/_deps. Keep that
tree, SDK imports, pinned sources/archives, notices and FFmpeg corresponding source.

The scan records 511 file/candidate reference pairs (372 literal, 139 relative),
all in 16 Ninja files within the candidates' own historical builds. No literal
candidate reference is found in the inspected current Release/Debug/SDK graphs.
This distinction does not clear variable-based, indirect or historical consumers.

The earlier 5,467-file historical text search is retained, with its limitations:
absence of a literal path does not clear relative references, binary debug/symbol
use, external scripts, variable-based dependencies or recovery requirements.

## Read-only interactive verification

`tools/VerifyStoragePhase2B.ps1` uses ordinary Get-CimInstance Win32_Process,
Get-Acl, Get-FileHash, directory enumeration and read-attributes Windows handles.
`tools/StorageIdentity.cs` calls only CreateFileW with OPEN_EXISTING/read attributes,
GetFileInformationByHandle, GetFileInformationByHandleEx and handle disposal.
It rejects reparse points, hardlink aliases and pending deletion. Handles use
ordinary read/write/delete sharing; opening them is **not an exclusion lock**.
It does not invoke project lease/recovery operations or probe by rename/delete.

The script compiles its small C# inspection helper through ordinary Add-Type;
it does not invoke the project's C++ toolchain or change compiler settings.
If existing execution policy or helper/API restrictions prevent running it, stop
and retain the error. Do not change policy, use an ExecutionPolicy bypass, elevate,
alter permissions, or use a different security context to force it to work.

Use your existing PowerShell development shell, only where project-script
execution is already permitted, from the repository root. Do not switch hosts
to evade a policy rejection. The exact commands, baseline digest and fresh report names are
in the private `INTERACTIVE_COMMANDS.private.md` alongside the plan. No administrator
prompt is required or requested. Start with `-SelfTest` if desired.

The verifier:

1. Binds the repository root/volume, independently recorded baseline hash and
   all input hashes; refuses an existing report destination.
2. Records the ordinary process snapshot and possible build/test/compiler/IDE/
   indexer/application writers without stopping or changing them. Missing fields
   and query errors remain uncertainty; process details stay private.
3. Checks exact candidate membership, sizes, timestamps, IDs and link metadata
   against Phase 2A. Records ACL owner accounts separately from active ownership.
4. Takes two complete file-content/identity/ACL readings, including child
   directories. Any changed, missing, new, unreadable or aliased entry is rejected.
5. With -CompareTo and its independently recorded digest, compares the entire new
   tree to the earlier interactive/diagnostic observation. A new first hash is
   not retrospective content-integrity proof.
6. Records end process state and checks input hashes again. Writes immutable
   observations and an exact all-excluded approval plan. Fatal/interrupted runs
   retain in-progress or incomplete evidence, never approval.

No script result authorizes a move. A successful read is not owner clearance.
No source, build configuration, user save/card/project, original evidence or
existing output is edited. Only a new private report directory is written;
normal OS read/access bookkeeping is outside an application-level frozen snapshot.

## Preparation verification actually executed

PowerShell 7.6.9 in the existing Codex environment passes 16 pure comparison/path
contracts and the real read-only scan. All 129 candidate root identities and
4,310 file identities match the Phase 2A records. Two complete content/metadata/
ACL readings are stable, including 1,182 directories (candidate roots included).
There are no candidate read errors. New hashes and child-directory identities
are recorded for prospective comparison; they do not establish old content history.

Start/end process queries both fail with `Access to a CIM resource was not
available to the client.` No ownership clearance is inferred. Maintenance was
not attested, retirement/recovery/indirect historical dependencies remain
unresolved, and all 129 final manifest entries are EXCLUDED with zero moves.

A separate Windows PowerShell self-test invocation is rejected before script
execution: `running scripts is disabled on this system`, `UnauthorizedAccess`.
That error is retained; no execution-policy change, bypass, elevation or alternate
context retry is attempted. These observations do not verify the user's ordinary
interactive environment. If it also rejects script/API access, stop and report
the limitation rather than forcing execution.

## Maintenance and remaining ownership questions

Before considering quarantine, arrange a maintenance window: finish and close
all builds, tests, debugging/profiling, IDE background/indexing and project/profile/
package/save writers. Pause scheduled work through its ordinary application UI
with the user's knowledge, without security or indexing-policy changes. If that
cannot be arranged or verified, retain the affected paths. Do not kill processes
or disable services as a shortcut. Keep the window in effect through any separately
approved future transaction. -MaintenanceWindowConfirmed records that human
attestation; it neither enforces nor proves it.

Get-Acl's owner is the filesystem security owner, **not the process holding an
open file or a publication/recovery owner**. Win32_Process provides a process
snapshot, not every handle, working directory, memory mapping, deferred writer,
scheduled job or other-session intent. Protected/missing command lines, PID reuse,
indirect relative paths and processes starting between observations remain limits.
Even identical start/end snapshots cannot exclude a short-lived intervening writer.

An ordinary Resource Monitor CPU/Associated Handles search can supplement a
manual review of a particular candidate and project root. Do not close handles or
terminate anything. Missing results do not certify absence; unreadable or ambiguous
owners remain blockers. Restart Manager session APIs are not invoked by this
strict verifier: registration entails session bookkeeping writes and would still
not establish retirement or future writer absence.

ProjectIo.cpp holds project writer leases using no-share writer.lock handles.
The lock file can remain after its owner closes it; filename presence/absence is
not ownership proof. RemasterProject.cpp intentionally preserves interrupted
staging/session/autosave recovery records. FilePublication.cpp commits closed
staging files with no-replace semantics; a pending name is not abandonment proof.
The regression wrapper lock covers wrappers only, not raw builds/tests, IDEs or
storage maintenance. Do not acquire any of these writer leases to inspect them.

A later reviewer must identify the owning workflow, confirm retirement of each
historical build, resolve symbol/recovery/publication references and keep all
required binary/symbol/evidence pairs. Any uncertainty means EXCLUDED. This
preparation does not manufacture a global handle-absence or retirement certificate.

## Exact approval and immediate pre-move checks — future design only

After supported interactive evidence and independent ownership/dependency review,
produce a separate exact manifest naming only individually cleared directories,
their volume/file IDs, complete member identity/content hashes, all review hashes,
an absent same-volume destination and restoration mapping. No wildcards, whole
build directories, implicit extra candidates or change-tolerant matching. Require
explicit approval of that exact manifest hash. The present plan proposes none.

Within the same uninterrupted maintenance window, repeat -FinalRevalidation
against the approved observation hash. Any changed identity/input, new writer,
uncertain owner, unexpected file or unresolved dependency cancels the affected
candidate. **A scan ending earlier is not immediate authorization for later moves.**
A future mover must revalidate the root, ancestors, volume, exact candidate and
all members immediately before EACH operation, coordinate actual writers, and
stop on races/errors. A read-only scan cannot eliminate time-of-check/time-of-use
races or grant exclusive ownership. That mover is not implemented here.

Only after those conditions and explicit approval could a reviewed transaction
create a new same-volume owned batch, journal intent, use a supported atomic
no-replace move, and verify identities/absence afterward. No replacement/copy/
reboot-delay flags, permissions changes, retries to bypass denials or power-loss
durability claims. Restore with the same checks; regenerated source destinations,
both/neither locations or identity mismatches require review, never overwrite.
Deletion remains separate approval after retention and verification.

Stop here. No maintenance window, process list or excluded manifest is cleanup
approval. See [future retention proposal](TestArtifactRetentionProposal.md).

API references: [file identity comparison](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileinformationbyhandle),
[process snapshot fields](https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-process),
[Restart Manager resource registration](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmregisterresources).
