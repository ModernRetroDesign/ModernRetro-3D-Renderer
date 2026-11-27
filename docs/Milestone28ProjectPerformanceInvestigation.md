# Milestone 28 project-performance investigation — current suites pass; historical trigger unconfirmed

November 25, 2026. Scope A: project-owned metadata validation, original synthetic
project benchmark, read-only process accounting and regression evidence. No
emulator, serializer, compiler flag, security setting, process priority, test
workload or acceptance timeout changes. M27.5 stays stopped and existing N64/
retail-disc PS1 state and disc restrictions remain unchanged.

## Observed failure

The startup-corrected complete Release suite passes **154/154**, zero skips,
752.95 seconds. The corresponding complete Debug suite executes **154 tests:
153 pass, one timeout, zero skips**, 1755.29 seconds. All eleven M28 and all
available GPU tests pass; no VUID/SYNC hazard diagnostics occur in JUnit output.

Only `remaster_project_performance` fails, at **179.99 seconds** against its
unchanged **180-second** CTest limit. Its output contains no exception or compiler/
publication error. Previous complete Debug runs passed this workload in 158.239
and 148.061 seconds; the current Release case passes in 99.5816 seconds. Passing
recording tests do not establish overall regression stability.

The exact benchmark link command excludes `mrr_renderer_tools`, which contains
the recording implementation. Benchmark source is unchanged. This rules out a
direct execution of the recording correction; it does not establish the exact
cause of the elapsed-time variation. The killed fixture contains the project,
save-as and package, without a finalized import or registry. This narrows the
persisted progress but is not an exact interrupted-call trace.

## Controlled isolated observation

The same existing Debug executable, input arguments, working directory and
ordinary launch environment run alone after the full suite terminates. Queries
use only the own child-process handle; no memory-content inspection, debugger,
priority change or protection change. Timing and I/O accounting use documented
[GetProcessTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes)
and [GetProcessIoCounters](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getprocessiocounters).
The diagnostic can observe completion beyond 180 seconds, but its acceptance
result remains **failure** in that event; the CTest limit is never raised.

Before optimization the run passes in **157.3997 seconds**, exit zero, with
56.8125 user CPU seconds and 36.6875 kernel CPU seconds. It records 286,476 reads,
3,703 writes and 5,240,565 other I/O operations. These accounting categories do
not identify individual slow calls. The gap between wall and accumulated CPU time
does not distinguish storage waits from scheduling or other waits.

Measured expensive phases include twelve retention checkpoints (29.598 seconds),
installation (22.752), clean import (22.622), independent save-as (19.962), initial
import (18.016), and enabled-view staging (12.760). The exact timeout trigger
remains **UNCONFIRMED**. The workload is the unchanged 200 components / 208 files,
eight original 2-MiB payloads, twelve retention checkpoints, eight recovery
generations and 1,000 cached conflict queries through production transaction APIs.

## Confirmed redundant validation work and narrow optimization

A separate private Release diagnostic counts ordinary C++ allocations visible
to its own allocator replacement. Across 10,000 calls per function:

| Validation | Before allocations | After allocations |
|---|---:|---:|
| Relative path | 480,000 | 20,000 |
| Identifier | 230,000 | 110,000 |
| Semantic version | 620,000 | 170,000 |
| Total | 1,330,000 | 300,000 |

`ProjectIo.cpp` previously constructed a reserved-name tree for every segment
and recompiled each fixed regex on every call. The change uses an immutable
22-name array and reuses the same const regexes. Every input still undergoes the
same full validation. No input verdict, file integrity result or mutable filesystem
identity is cached. All filesystem/path/alias/ownership/size/hash checks, durable
writes, transaction semantics and original limits remain intact.

Original-library decisions, returned paths and exact errors match the changed
library for **134** directed cases, including all reserved bases, uppercase and
extension variants, bounds, embedded NUL, non-ASCII and malformed versions. A new
public regression passes **130 assertions**, including eight concurrent workers
with independent valid and rejected inputs. Release and fresh ordinary interactive
Debug builds pass this case. Seven affected Release project/publication/package/
notice workflows pass **7/7**, zero skips, 26.25 seconds. Both full builds succeed;
the Debug build is performed by the user in the working Native Tools prompt,
with source/binary identities retained and no warnings/C1902.

## Post-change result and qualification limit

The same isolated Debug workload passes in **168.9256 seconds**, with 46.90625
user CPU seconds and 35.859375 kernel CPU seconds. Read/write counts remain
286,476 / 3,703; other I/O operations are 5,240,544. User CPU falls by **9.90625
seconds**, but wall time rises by **11.52587 seconds** in this uncontrolled pair.
This supports reduced CPU work and allocation overhead; it does **not** prove
improved end-to-end latency or resolution of the intermittent timeout.

The new complete Release suite passes **154/154**, zero skips, **753.56 seconds**.
The new complete Debug suite passes **154/154**, zero skips, **1508.18 seconds**.
Its project-performance case passes at **141.76 seconds** against the unchanged
180-second limit. Current full-suite success is established; the earlier timeout
trigger and universal stability are not. The limit and all assertions stay.

## Preserved evidence and files

Private artifacts under
`test-results/m28-hdr-av-20261125-01/project-validation-diagnostic/` include the
failed owned fixture ZIP, exact link command and binary/source hashes, both
isolated process sample/report sets, before/after allocation diagnostics, the
134-case corpus and matching outputs, and pre-change source/library checkpoints.
The complete failed Debug XML/log/CTest history and all earlier successful and
failed runs remain separately retained. Nothing is deleted or uploaded.

Production changes: `src/project/ProjectIo.cpp` only. Correctness/concurrency
coverage: `tests/RemasterProject.cpp`. No third-party dependency, license, API,
emulator integration or hardware-emulation change is made.
