# SPDX-License-Identifier: MIT
# Read-only inspection of existing data; creates ONLY a new private report directory.
# No cleanup, quarantine, build/configure, process control, permission or policy changes.
[CmdletBinding()]
param(
    [string]$Baseline,
    [string]$BaselineSha256,
    [string]$OutputDirectory,
    [string]$CompareTo,
    [string]$CompareToSha256,
    [switch]$MaintenanceWindowConfirmed,
    [switch]$FinalRevalidation,
    [switch]$SelfTest
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Read-Json([string]$Path) {
    Get-Content -LiteralPath $Path -Raw -Encoding UTF8 | ConvertFrom-Json
}
function Hash([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}
function Full-Path([string]$Path) {
    [IO.Path]::GetFullPath($Path).TrimEnd('\')
}
function Assert-Contained([string]$Root, [string]$Path) {
    $r = Full-Path $Root; $p = Full-Path $Path
    if (-not $p.StartsWith($r + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Path is not a child of the exact root: $p"
    }
}
function Assert-NoAliases([string]$Path) {
    $at = Full-Path $Path
    while ($at) {
        if (Test-Path -LiteralPath $at) { $null = [MrrStorageReview.Native]::Read($at) }
        $parent = [IO.Directory]::GetParent($at)
        if ($null -eq $parent) { break }; $at = $parent.FullName
    }
}
function Identity-Matches($A, $B, [switch]$AnchorOnly) {
    $fields = @('volumeSerial','fileId')
    if (-not $AnchorOnly) {
        $fields += @('links','attributes','logicalBytes','allocatedBytes',
                     'lastWriteFiletime','deletePending','directory')
    }
    foreach ($field in $fields) {
        if ([string]$A.$field -cne [string]$B.$field) { return $false }
    }
    return $true
}
function Write-NewJson([string]$Path, $Value) {
    $stream = [IO.File]::Open($Path, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write,
                            [IO.FileShare]::None)
    try {
        $bytes = [Text.UTF8Encoding]::new($false).GetBytes(($Value | ConvertTo-Json -Depth 40))
        $stream.Write($bytes, 0, $bytes.Length)
    } finally { $stream.Dispose() }
}
function Snapshot-Tree([string]$Path) {
    Assert-NoAliases $Path
    $answer = [Collections.Generic.List[object]]::new()
    $todo = [Collections.Generic.Stack[string]]::new(); $todo.Push($Path)
    while ($todo.Count) {
        $entry = $todo.Pop(); $before = [MrrStorageReview.Native]::Read($entry)
        $owner = (Get-Acl -LiteralPath $entry).Owner
        if ([string]::IsNullOrWhiteSpace($owner)) { throw "ACL owner unavailable: $entry" }
        $sum = $null
        if ($before.directory) {
            foreach ($child in [IO.Directory]::EnumerateFileSystemEntries($entry)) { $todo.Push($child) }
        } else { $sum = Hash $entry }
        $after = [MrrStorageReview.Native]::Read($entry)
        if (-not (Identity-Matches $before $after)) { throw "Changed while reading: $entry" }
        $rel = $entry.Substring($Path.Length).TrimStart('\').Replace('\','/')
        $answer.Add([pscustomobject]@{path=$rel; identity=$before; sha256=$sum; aclOwner=$owner})
    }
    @($answer | Sort-Object path)
}
function Compare-Trees($Expected, $Observed, [switch]$Content) {
    $left = @{}; $right = @{}
    foreach ($e in $Expected) { if ($left.ContainsKey($e.path)) { return $false }; $left[$e.path] = $e }
    foreach ($e in $Observed) { if ($right.ContainsKey($e.path)) { return $false }; $right[$e.path] = $e }
    if ($left.Count -ne $right.Count) { return $false }
    foreach ($key in $left.Keys) {
        if (-not $right.ContainsKey($key)) { return $false }
        if (-not (Identity-Matches $left[$key].identity $right[$key].identity)) { return $false }
        if ($Content -and ($left[$key].sha256 -cne $right[$key].sha256 -or
                          $left[$key].aclOwner -cne $right[$key].aclOwner)) { return $false }
    }
    return $true
}
function Process-Snapshot([string]$Root) {
    try {
        $all = @(Get-CimInstance -ClassName Win32_Process -ErrorAction Stop |
            Select-Object ProcessId, ParentProcessId, Name, CreationDate, ExecutablePath, CommandLine)
        $writers = @($all | Where-Object {
            $_.ProcessId -ne $PID -and ($_.Name -match
            '^(cl|link|mspdbsrv|mspdbcmf|cvtres|rc|ninja|cmake|ctest|MSBuild|devenv|Code|clangd|ccls|VCTIP|ServiceHub.*|SearchIndexer|SearchProtocolHost|SearchFilterHost|mrr_.*|ModernRetro3dRenderer)\.exe$' -or
            ($_.CommandLine -and $_.CommandLine.IndexOf($Root,[StringComparison]::OrdinalIgnoreCase) -ge 0))
        })
        [pscustomobject]@{ok=$true; observedUtc=[DateTime]::UtcNow.ToString('o');
            processes=$all; possibleWriters=$writers; error=$null;
            limitation='Snapshot only; missing fields, directories/handles, other users, indirect paths and future writers are not cleared.'}
    } catch {
        [pscustomobject]@{ok=$false; observedUtc=[DateTime]::UtcNow.ToString('o');
            processes=@(); possibleWriters=@(); error=$_.Exception.ToString();
            limitation='Query failed. No escalation or alternate security context attempted.'}
    }
}

if ($SelfTest) {
    # Pure comparison/path contracts; no existing filesystem access or mutation.
    $a = [pscustomobject]@{volumeSerial='1';fileId='9007199254740993';links=1;
        attributes=32;logicalBytes='3';allocatedBytes='4096';lastWriteFiletime='134397043362928077';
        deletePending=$false;directory=$false}
    $b = $a.PSObject.Copy()
    if (-not (Identity-Matches $a $b)) { throw 'Equal identity rejected' }
    foreach ($field in @('volumeSerial','fileId','links','attributes','logicalBytes','allocatedBytes',
                         'lastWriteFiletime','deletePending','directory')) {
        $changed = $a.PSObject.Copy(); $changed.$field = 'CHANGED'
        if (Identity-Matches $a $changed) { throw "Changed $field accepted" }
    }
    $one = @([pscustomobject]@{path='f';identity=$a;sha256='abc';aclOwner='owner'})
    if (-not (Compare-Trees $one $one -Content)) { throw 'Equal tree rejected' }
    if (Compare-Trees $one @() -Content) { throw 'Missing member accepted' }
    if (Compare-Trees $one ($one+$one) -Content) { throw 'Duplicate member accepted' }
    $different = @([pscustomobject]@{path='f';identity=$a;sha256='other';aclOwner='owner'})
    if (Compare-Trees $one $different -Content) { throw 'Changed content accepted' }
    $different[0].sha256='abc'; $different[0].aclOwner='other'
    if (Compare-Trees $one $different -Content) { throw 'Changed ACL owner accepted' }
    $rejected=$false
    try { Assert-Contained 'E:\repo' 'E:\repo-other\file' } catch { $rejected=$true }
    if (-not $rejected) { throw 'Sibling path accepted' }
    Write-Output '16 read-only comparison/path contracts passed; no ownership certification.'
    return
}

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) { throw 'Windows required' }
if (-not $Baseline -or $BaselineSha256 -notmatch '^[a-fA-F0-9]{64}$' -or -not $OutputDirectory) {
    throw 'Supply -Baseline, its independently recorded -BaselineSha256, and a NEW -OutputDirectory'
}
if ($FinalRevalidation -and (-not $CompareTo -or -not $MaintenanceWindowConfirmed)) {
    throw 'Final revalidation requires prior observations and confirmed maintenance window; still authorizes no move'
}
if ($CompareTo -and $CompareToSha256 -notmatch '^[a-fA-F0-9]{64}$') {
    throw 'Prior observations require their independently recorded -CompareToSha256'
}
if (-not ('MrrStorageReview.Native' -as [type])) {
    Add-Type -Path (Join-Path $PSScriptRoot 'StorageIdentity.cs')
}
$root = Full-Path (Split-Path $PSScriptRoot -Parent)
Assert-NoAliases $root; Assert-NoAliases $Baseline
if ((Hash $Baseline) -cne $BaselineSha256.ToLowerInvariant()) { throw 'Baseline hash differs' }
$data = Read-Json $Baseline
if ((Full-Path $data.root) -ine $root -or $data.format -ne 'mrr-storage-phase2b-baseline-v1') { throw 'Wrong baseline root/format' }
if (-not (Identity-Matches $data.rootIdentity ([MrrStorageReview.Native]::Read($root)) -AnchorOnly)) { throw 'Root/volume identity differs' }
$report = Full-Path $OutputDirectory
Assert-Contained (Join-Path $root 'test-results') $report; Assert-NoAliases $report
if (Test-Path -LiteralPath $report) { throw 'Report path exists; never reuse or overwrite a report' }
if (-not (Test-Path -LiteralPath (Split-Path $report -Parent) -PathType Container)) { throw 'Report parent must exist' }
$null = New-Item -ItemType Directory -Path $report
Write-NewJson (Join-Path $report 'in-progress.private.json') @{format='mrr-storage-review-in-progress';approved=$false;executionAuthorized=$false}
try {
    foreach ($input in $data.inputs) {
        $path=Join-Path $root $input.path; Assert-Contained $root $path; Assert-NoAliases $path
        if ((Hash $path) -cne $input.sha256) { throw "Recorded input changed: $($input.path)" }
    }
    $prior = $null
    if ($CompareTo) {
        Assert-Contained (Join-Path $root 'test-results') $CompareTo; Assert-NoAliases $CompareTo
        if ((Hash $CompareTo) -cne $CompareToSha256.ToLowerInvariant()) { throw 'Prior observation hash differs' }
        $prior=Read-Json $CompareTo
        if ($prior.baselineSha256 -cne $BaselineSha256.ToLowerInvariant() -or $prior.root -ine $root) { throw 'Prior report identity differs' }
    }
    $start=Process-Snapshot $root
    Write-NewJson (Join-Path $report 'processes-start.private.json') $start
    $rows=[Collections.Generic.List[object]]::new(); $seen=@{}
    foreach ($candidate in $data.candidates) {
        $reasons=[Collections.Generic.List[string]]::new()
        # No automatic owner/retirement clearance from a process list or ACL owner.
        $reasons.Add('PUBLICATION_RECOVERY_AND_RETIREMENT_OWNER_REVIEW_REQUIRED')
        $reasons.Add('INDIRECT_HISTORICAL_DEPENDENCIES_UNRESOLVED')
        if (-not $MaintenanceWindowConfirmed) { $reasons.Add('MAINTENANCE_WINDOW_NOT_CONFIRMED') }
        if (-not $start.ok) { $reasons.Add('PROCESS_QUERY_UNAVAILABLE') }
        if (@($start.possibleWriters).Count) { $reasons.Add('POSSIBLE_WRITER_OR_INDEXER_PRESENT') }
        $tree=@(); $identityOK=$false; $stable=$false; $priorOK=$false; $error=$null
        try {
            $rel=$candidate.relativePath
            if ($rel -notmatch '^out/build/(headless|m23-verified|m235-verified|ninja-core)/CMakeFiles/[^/\\]+\.dir$') { throw 'Candidate outside exact compiler-output scope' }
            if ($seen.ContainsKey($rel)) { throw 'Duplicate candidate' }; $seen[$rel]=$true
            $path=Full-Path (Join-Path $root $rel); Assert-Contained $root $path
            $tree=@(Snapshot-Tree $path)
            $rootEntry=@($tree | Where-Object path -eq '')
            if ($rootEntry.Count -ne 1) { throw 'Missing candidate root' }
            $identityOK=Identity-Matches $candidate.directoryIdentity $rootEntry[0].identity
            $files=@($tree | Where-Object { -not $_.identity.directory })
            $expected=@($candidate.files | ForEach-Object { [pscustomobject]@{path=$_.path;identity=$_} })
            $identityOK=$identityOK -and (Compare-Trees $expected $files)
            $dirs=@($tree | Where-Object { $_.identity.directory -and $_.path -ne '' })
            $identityOK=$identityOK -and ($dirs.Count -eq $candidate.childDirectoryCount)
            if (-not $identityOK) { $reasons.Add('PHASE2A_RECORDED_IDENTITY_OR_MEMBERSHIP_CHANGED') }
            # Second complete hash/metadata/ACL pass detects observable in-scan changes.
            $again=@(Snapshot-Tree $path); $stable=Compare-Trees $tree $again -Content
            if (-not $stable) { $reasons.Add('CHANGED_DURING_VERIFICATION') }
            if ($prior) {
                $priorRow=@($prior.candidates | Where-Object relativePath -eq $rel)
                $priorOK=$priorRow.Count -eq 1 -and (Compare-Trees $priorRow[0].members $tree -Content)
                if (-not $priorOK) { $reasons.Add('PRIOR_INTERACTIVE_BASELINE_CHANGED') }
            } else { $reasons.Add('NO_PRIOR_CONTENT_AND_CHILD_DIRECTORY_IDENTITY_BASELINE') }
        } catch { $error=$_.Exception.ToString(); $reasons.Add('READ_OR_SAFETY_CHECK_FAILED') }
        $rows.Add([pscustomobject]@{relativePath=$candidate.relativePath;originalPath=(Join-Path $root $candidate.relativePath);
            classification='EXCLUDED';approvalEligible=$false;approved=$false;executionAuthorized=$false;
            proposedDestination=$null;reasons=$reasons.ToArray();phase2aIdentityMatches=$identityOK;
            twoPassStable=$stable;priorInteractiveMatches=$priorOK;members=$tree;error=$error})
    }
    if ($seen.Count -ne 129 -or $data.candidates.Count -ne 129) { throw 'Exact 129-candidate scope required' }
    $finish=Process-Snapshot $root
    Write-NewJson (Join-Path $report 'processes-end.private.json') $finish
    foreach ($input in $data.inputs) {
        if ((Hash (Join-Path $root $input.path)) -cne $input.sha256) { throw "Input drift during scan: $($input.path)" }
    }
    if ((Hash $Baseline) -cne $BaselineSha256.ToLowerInvariant()) { throw 'Baseline drift during scan' }
    if ($CompareTo -and (Hash $CompareTo) -cne $CompareToSha256.ToLowerInvariant()) { throw 'Prior observations drift during scan' }
    foreach ($row in $rows) {
        if (-not $finish.ok) { $row.reasons+= 'END_PROCESS_QUERY_UNAVAILABLE' }
        if (@($finish.possibleWriters).Count) { $row.reasons+= 'END_POSSIBLE_WRITER_OR_INDEXER_PRESENT' }
    }
    Write-NewJson (Join-Path $report 'observations.private.json') @{
        format='mrr-storage-phase2b-observations-v1';root=$root;
        baselineSha256=$BaselineSha256.ToLowerInvariant();observedUtc=[DateTime]::UtcNow.ToString('o');
        maintenanceWindowAttested=[bool]$MaintenanceWindowConfirmed;finalRevalidationRequested=[bool]$FinalRevalidation;
        processQueryStartOK=$start.ok;processQueryEndOK=$finish.ok;candidates=$rows.ToArray();
        note='First content/child-directory baseline is new, not historical proof. Two read passes are not an atomic snapshot or future ownership guarantee.'
    }
    $approvalRows=@($rows | Select-Object relativePath,originalPath,classification,approvalEligible,approved,
        executionAuthorized,proposedDestination,reasons,phase2aIdentityMatches,twoPassStable,priorInteractiveMatches,error)
    Write-NewJson (Join-Path $report 'APPROVAL_MANIFEST.private.json') @{
        format='mrr-storage-phase2b-exact-approval-plan-v1';approved=$false;executionAuthorized=$false;
        safeToAuthorizeQuarantine=$false;baselineSha256=$BaselineSha256.ToLowerInvariant();
        candidateCount=$rows.Count;eligibleCount=0;proposedMoves=@();candidates=$approvalRows;
        stop='No cleanup code. Independent owner/dependency review, exact approval and immediate same-window revalidation still required.'
    }
    Write-Output "Verification recorded: $report; 129 examined, zero approved/moves. Review errors and exclusions."
} catch {
    Write-NewJson (Join-Path $report 'incomplete.private.json') @{
        approved=$false;executionAuthorized=$false;status='INCOMPLETE_REJECT_ALL';error=$_.Exception.ToString()
    }
    throw
}
