# Local diagnostics and privacy

The application is local-only. It has no reporting server, account, telemetry
service, uploader, update checker or runtime network service. Reports are
written only by an explicit local export and are never transmitted by the
application. Users may share exported files themselves using separate tools.
The application policy is described below.

Fresh preferences enable the minimal local session-marker journal by default.
This is local start/normal-exit bookkeeping, not automatic report export or an
upload. Users may disable it in Settings; existing records remain preserved.

The diagnostic model accepts a compiled version/build identity, project dependency
pins, platform category, numeric selected-GPU/Vulkan information, initialized
validation/HDR flags, and enumerated stage/error/session outcomes. It accepts no
free-form logs, arbitrary documents or file attachment paths. Reported pins are
project pins, not a claim that every optional core is linked or tested.
The current `buildSha256` is the compiled renderer/UI input identity generated
from CMake's explicit renderer-source list; it is not a hash of the whole
application executable. Final archive/binary hashes remain a separate required
release-qualification step.

ROM/disc data, firmware, RAM, save states, battery saves, cards, screenshots,
captured geometry, recordings, account tokens, usernames, personal paths and
arbitrary application logs are excluded. Unknown categories fail validation even
when integrity hashes are recalculated. Synthetic negative fixtures exercise fake
paths, tokens, BIOS/ROM/card/capture/recording markers and email addresses. This is
an allowlist/schema boundary, not perfect redaction of arbitrary binary data.

Choose **Review diagnostic report**, prepare a fresh preview, inspect its exact
JSON contents, enable the consent checkbox, enter a new local destination, then
write the reviewed report. Export commits the exact reviewed snapshot, not newly
collected data. Its SHA-256 and summary hash are revalidated. The consent resets
after success or creation of a fresh preview. Cancel does not write an export.

Each JSON bundle is at most 16 KiB. Publication uses an exclusively created
same-volume staging directory, a fully written/closed and integrity-checked file,
and the shared atomic no-replace publisher. An existing destination or racing
writer is never replaced. Ordinary cleanup removes only the owned staging file
and empty staging directory. An interrupted process can leave its bounded staging
directory; it is not automatically removed. Publication errors must not be
interpreted as permission to replace a final report. Physical power-loss durability
is not claimed.

Windows export accepts ordinary local fixed/removable/RAM-drive destinations.
UNC/device namespaces and remote/unavailable drive types are rejected before
publication. The final filename uses the existing portable ASCII path rules;
use a safe existing local folder and a name such as `report.json`. POSIX remote
mount behavior is not qualified. Third-party folder synchronization is outside
the application's control; no application upload service is provided.

With local diagnostics enabled, one exclusive journal lease records immutable
session-start and explicit normal-exit markers. At most 32 sessions/64 marker
files plus the lease are accepted, with at most 64 KiB of logical file contents.
Filesystem allocation and directory metadata use additional space. Collection
stops at capacity; previous evidence is retained. Unknown entries, aliases,
invalid markers or concurrent ownership cause safe failure, not automatic cleanup.
Exports are separate user-owned files and are not silently rotated or deleted.

A start without a corresponding clean marker means the prior session did not
confirm normal completion. The UI can show, inspect/export or dismiss that notice.
It does not identify a crash's cause, establish an emulator defect, capture a native
dump or replace project recovery. Disabling local collection preserves existing
records. Deletion/retention is manual and must occur only when the owning app is
closed; this milestone enables no automatic removal policy.

The owned child-process test exits deliberately after a completed start marker,
then verifies unclean detection in a new process and preserves that marker across
later clean exits. No emulator, game, native debugger or interrupted M27.5 scenario
is involved. The current export omits detailed OS versions, arbitrary runtime logs
and broad performance attachments; it is a small diagnostic summary, not a full
crash-reporting or support-ticket system.

No prior marker history is reported as `no-previous`; it is not reported as a
confirmed clean session. Disabled/unavailable collection is separate. Known
settings/reload/journal/export/recording errors are enumerated in the current typed snapshot
and retained when renderer metadata refreshes. This does not provide a persistent
free-form error log or diagnose the cause of a prior crash.

Recording start failures and observed failed recording sessions contribute only
the fixed `recording-failed` category and `recording` stage. File paths, recorder
messages and arbitrary exception text stay out of the diagnostic snapshot. A later
metadata refresh or successful activity does not erase the last known error.

## Local-only application policy

ModernRetro3dRenderer is local-only by design. There is no online, offline or
cloud mode, no mandatory internet access and no network authentication.

**Game Mode** runs an original game from local files through its supported
emulator backend while ModernRetro3dRenderer handles presentation.
**Captured Scene Editor**, hosted by the **Captured Scene Viewer**, opens captured
presentation data for inspection and editing without running the original game.
Both workflows use local resources. Scene Capture, Captured Photo Mode and
Captured Scene Rendering are presentation features, not connectivity modes.

There are no online accounts, multiplayer networking, cloud services, telemetry
or analytics uploads, automatic update checks, crash-report uploads, remote
asset downloads or hidden application background requests. The application never
transmits diagnostic reports. Screenshots, recordings, projects and exported
reports are written locally. Use local storage; remote filesystems and OS cloud
hydration are outside the tested local-storage configuration.

Development-time dependency downloads are separate from the installed runtime.
The movie decoder retains its pinned network-disabled build and file-only input
whitelist; an SDK exposing other protocols is rejected before opening media.
The unchanged ares DLL retains two upstream Winsock cleanup imports through a
dormant debugger object. The application does not expose or start that server;
these imports alone do not demonstrate a listener or connection attempt.

The terminology update preserves CLI options, serialized project identifiers,
formats, old reports and private data. N64 and retail/disc PS1 production save
states remain disabled and PS1 disc qualification restrictions remain unchanged.

The source/catalog policy checks and real local workflow tests provide scoped
verification. An actual disconnected-environment launch and supported runtime
connection observations must be recorded separately; source searches or a single
connection-table snapshot cannot prove the absence of every short-lived request.
