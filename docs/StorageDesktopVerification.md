# Manual Windows desktop storage verification

Preparation only. No quarantine or cleanup is implemented or authorized.

The desktop entry point is `tools/VerifyStorageDesktop.ps1`. It reuses the
unchanged Phase 2A-derived baseline already prepared for exactly 129 target
compiler-output directories and 4,310 files. It calls the existing unchanged
identity verifier, adds supported Windows resource-user diagnostics, and makes a
fresh bounded reference inventory. It does not broaden the candidate list.

## Exact command

In your normal Windows PowerShell terminal:

```powershell
Set-Location '<path-to-your-checkout>'
& .\tools\VerifyStorageDesktop.ps1
```

There are no required parameters or build/toolchain setup steps. The script
creates a new uniquely named private folder under repository test-results and
prints its full path. It refuses an existing output destination. No administrator
shell is requested. If the existing execution policy or API access rejects the
script, stop and preserve the error. Do not use execution-policy bypass flags,
elevation, permission changes or alternate hosts/security contexts to force it.

Before considering quarantine, establish a maintenance window with no builds,
tests, IDE indexing or project/profile/package/save writers, and prevent them from
restarting. Once actually established, this optional command records the human
attestation; it does not enforce or prove that condition:

```powershell
& .\tools\VerifyStorageDesktop.ps1 -MaintenanceWindowConfirmed
```

Running without this switch is a valid observational check of a busy desktop;
it cannot clear maintenance or authorize cleanup. Close ordinary application
workflows normally. Do not terminate processes or disable services as a probe.

## Checks and outputs

- **Exact scope and identity:** uses BASELINE.private.json in the existing
  storage-cleanup-phase2b-preparation-20261125-01 evidence folder, bound to its
  recorded SHA-256. Its 129 directory IDs and 4,310 member IDs originate from
  Phase 2A, not a new silently accepted filesystem enumeration. No substitutions
  or extra candidates. Original root/volume identity, membership, directory/file
  counts, link metadata, allocated/logical sizes and timestamps must match.
- **Content stability and account owners:** two read/hash/metadata/ACL passes
  preserve the earlier identity checks. New content hashes and child-directory
  IDs are prospective observations; Phase 1 lacked them, so historical Phase 1
  identity continuity cannot be recovered. ACL owners are security accounts,
  not a claim about applications currently holding files.
- **Processes:** ordinary Get-CimInstance Win32_Process captures PID, creation
  time, available command line/executable and possible compiler/CMake/Ninja/
  CTest/MSBuild/IDE/indexer/renderer writers at the identity-scan boundaries.
  Missing data and errors remain recorded and inconclusive. No process control.
- **Relevant file users:** tools/StorageOpenFiles.cs uses Restart Manager
  RmStartSession/RmRegisterResources/RmGetList/RmEndSession only. It registers
  the exact candidate files grouped by the four scoped historical builds,
  after identity rechecks; directories are not registered. It records reported
  PID/start-time identities, application/service names, errors and session-end
  results. A positive group result establishes use of at least one file in that
  group, not ownership of every candidate in it. Uncertain identity skips the
  group query. There are no shutdown/restart APIs, denial retries, downloads or
  privileged handle-enumeration techniques.
- **Current references:** hashes all original inspection/configuration inputs,
  discovers current top-level build cache/Ninja/CTest graph files, and searches
  known packaging/publication source inputs and current historical/recovery
  text reports for literal and own-build-relative candidate references. It
  performs no CMake/Ninja/build/CTest command. It records new/unreviewed inputs,
  source identities, matches, read errors and limits instead of inferring
  absence from the old audit. Existing audit administration lists are explicitly
  excluded as dependency consumers while their hashes remain checked.

The reference scan is bounded to 50,000 discovered relevant text files, 8 MiB per
file and 1 GiB total content. Skipped/unreadable/truncated data is listed. Static
matches cannot resolve variables, binary/symbol references, arbitrary external
scripts, private project dependencies, publication/recovery ownership or build
retirement. No absence-of-reference clearance is inferred.

Review the new folder:

| Output | Meaning |
| --- | --- |
| REPORT.private.md | Summary and every candidate's identity/stability/count/allocation/resource-user check |
| APPROVAL_MANIFEST.private.json | Exact 129 paths, passed and inconclusive checks, blockers; approved=false, executionAuthorized=false and no moves |
| open-files-*.private.json | Four scoped Restart Manager query results and explicit coverage/attribution limits |
| references.private.json | Live reference inventory, hashes, matches, skips, errors and bounds |
| identity-checks/ | Complete native identity/content/ACL observations and start/end process snapshots from the unchanged verifier |
| incomplete.private.json | If present, reject the run; no approval. A lone in-progress marker also means incomplete |

Reports are private: command lines, account names and local paths may be
sensitive. No files are uploaded. Return the report folder for review rather
than sending commercial media or save contents.

## Interpretation and restrictions

[RmGetList](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmgetlist)
reports users of registered resources. An empty result is **not an exhaustive
handle enumeration or proof that none exist**. Directory handles, memory mappings,
other-session/protected data, future/intervening writers and application-level
publication/recovery intent remain uncertain. Query errors never become zero owners.

[Resource registration](https://learn.microsoft.com/en-us/windows/win32/api/restartmanager/nf-restartmanager-rmregisterresources)
uses Windows-managed temporary session bookkeeping, including registry operations.
The verifier is read-only with respect to existing project/user data; it does not
change Windows configuration/security policies or invoke Restart Manager shutdown
or restart. Add-Type may use ordinary temporary compiler files to load its small
diagnostic helpers; no project compiler configuration or emulator build is used.

Every uncertain or changed candidate is EXCLUDED. Even matching identities and
an empty resource-user query cannot establish retirement, recovery ownership or
absence of indirect historical consumers. Thus this observational script grants
no automatic owner clearance and always leaves cleanup unauthorized. A future
proposal needs independent per-candidate review, a separately approved exact
manifest, an uninterrupted maintenance window and immediate per-operation
identity/dependency/writer revalidation. No scan reserves paths or removes races.

All earlier audit reports, scripts, profiles, user saves/assets, emulator sources,
build configurations, dependency versions, state/disc restrictions and existing
failure evidence remain unchanged. No regression suite or project build is run
for this read-only preparation. Logic/syntax/helper-layout checks are separate
from the user's actual desktop observations; interactive execution remains to be
performed by the user. See the retained [Phase 2B preparation](StoragePhase2BPreparation.md)
for the original baseline and recovery/retirement constraints.
