# Future generated-test artifact retention — proposal, disabled

November 25, 2026 (America/Phoenix). This is a design for **future** generated
artifacts, not a classification or deletion authorization for existing data.
There is no automatic remover. Enabling one requires a separately reviewed
implementation and explicit approval of its roots, rules, budgets and dry-run
exact manifest. The private configurable example accompanies Phase 2B preparation.

## Preserve first

| Artifact class | Proposed retention | Budget behavior |
| --- | --- | --- |
| Every unique failure, timeout, crash, missing/skip/incomplete required result | Indefinite: original logs/JUnit, actual failed inputs/output/media, source/dependency/binary identity, reproduction and privacy context | Protected; never evict to satisfy a budget |
| Current accepted Release and Debug qualifications | Indefinite until explicitly superseded and reviewed; keep their complete required evidence, not just counts | Protect accepted and current failed runs simultaneously |
| Source/dependency/compiler/configuration identities and required artifacts | Retain with every surviving result; exact pinned sources, source archives, SDK notices and required binary/symbol pairs remain protected | A hash alone cannot replace an artifact needed for reproduction |
| Private game/firmware/media, saves/cards, authored assets/projects and installed packages | Outside automatic test retention; protect even when stored under a test-like name | Never treat as scratch or count it as disposable budget |
| Successful, proven reproducible owned scratch | Candidate after 14 days, retaining at least the latest five per test/configuration/input identity | Example 20 GiB soft budget, oldest eligible first in a future approved plan |
| Successful disposable rendered video/images/temporary project copies | Candidate after 7 days, retaining at least the latest three per test/configuration/input identity | Example 10 GiB soft budget; only complete successful owned runs with no accepted/failure/asset dependencies |
| Run indexes, outcomes, durations, hashes, commands and disposition journals | Indefinite compact metadata; retain links to preserved original failures and accepted evidence | Warn on growth; do not silently discard provenance |
| Unknown, interrupted or actively written output | Protected pending review | Never expire because of age or filename |

"Unique failure" must consider configuration, source/dependency/executed-artifact
identities, scenario/inputs/timing, assertion, observed outputs and content hashes.
An identical error string is insufficient. Preserve every occurrence's result
and retain distinct output/media. A passing rerun never unprotects a failure.
Do not deduplicate existing failures or infer that two native failures are the
same from matching RAM or screenshots. Content-addressed reuse for future
provably identical immutable success inputs may be designed separately with
reference accounting; no hardlinks or existing-data deduplication are proposed.

The last accepted Release/Debug checkpoint remains protected when the newest
complete run fails. Current workflow runs are Release 144/154 and Debug 146/154;
their failed cases stay protected alongside the earlier accepted 154/154 gates.
Do not relabel latest as accepted or discard old failures after a new milestone.

## Bounded discretionary storage

Proposed initial configurable soft limits: 20 GiB ordinary scratch, 10 GiB success
media and 80 GiB aggregate generated-test storage. Warn at 75% and request a
capacity decision at 90%. Limits overlap; do not add them as independent usage.
Age is a minimum eligibility condition, not permission or a guarantee of removal.
Newest-count floors, identity/reproduction checks and all protected references
take precedence. Measure actual allocation with alias-aware accounting.

Protected evidence can exceed any configured budget. Therefore **the total cannot
be hard-bounded while preserving every unique failure**. Bound discretionary
scratch instead. At pressure, stop scheduling new optional expensive campaigns
until the user chooses capacity/budgets or explicitly approves an eligible plan.
Required qualification blocked by space must be reported BLOCKED/INCOMPLETE,
never passed, silently skipped, or run without its required capture/assertions.
Do not truncate recordings, weaken comparison data or alter workload limits.

Budgets/expiry are configurable proposals, not measured optimal values. Choose
them after observing representative future run sizes and the user's available
space. No setting changes Windows behavior, emulator semantics or test deadlines.

## Eligibility and safe future execution

Future runs should declare a repository-owned unique run root, creator and input
identities, terminal outcome, artifact roles, required references, total sizes
and privacy classification. Successful scratch is reproducible only when the
complete original fixture, command, dependencies and environment context are
available and regeneration is verified; commercial data remains local. Native
state is not cached/reused as a regeneration shortcut. Keep independent fresh-
process acceptance. Unknown role or unavailable regeneration means protected.

A future planner, default dry-run, must discover active writers and reference
closure, protect project/publication/recovery state, reject alias/reparse paths,
and list exact paths/IDs/hashes/bytes plus why each is eligible. No recursive
glob-based cleanup of out, q, Debug, _deps, test-results or old build directories.
Existing Phase 2A candidates and historical runs are not automatically enrolled.

Before any approved removal implementation: independently test no-replace
quarantine/restoration, source/destination identity changes, active writers,
interruption, error preservation, expired but referenced artifacts, reused
names, private/authored data and every protected class. Preserve historical test
assertions. Coordinate the maintenance window and revalidate immediately per
operation. Quarantine first, retain for a proposed 30-day review period, and
require separate explicit deletion approval. The review period never converts
an unapproved path into an approved deletion.

No automatic removal is enabled, no timer/task is installed and no old artifact
is moved or removed by this proposal. Approving a budget is not approving paths.
