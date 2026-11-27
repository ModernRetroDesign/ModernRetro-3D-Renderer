# SPDX-License-Identifier: MIT
# Desktop diagnostic wrapper. Never changes/deletes/moves existing project data.
# Compatible syntax for Windows PowerShell 5.1; ordinary permissions/policy only.
[CmdletBinding()]
param([string]$OutputDirectory, [switch]$MaintenanceWindowConfirmed, [switch]$SelfTest)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Desktop-Hash([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Desktop-Json([string]$Path) { Get-Content -LiteralPath $Path -Raw -Encoding UTF8 | ConvertFrom-Json }
function Desktop-Write([string]$Path,$Value) {
    $stream=[IO.File]::Open($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try {
        $bytes=[Text.UTF8Encoding]::new($false).GetBytes(($Value | ConvertTo-Json -Depth 45))
        $stream.Write($bytes,0,$bytes.Length)
    } finally { $stream.Dispose() }
}
function Desktop-NewText([string]$Path,[string]$Value) {
    $stream=[IO.File]::Open($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $bytes=[Text.UTF8Encoding]::new($false).GetBytes($Value); $stream.Write($bytes,0,$bytes.Length) }
    finally { $stream.Dispose() }
}
function Desktop-IdentityEqual($A,$B) {
    foreach ($n in @('volumeSerial','fileId','links','attributes','logicalBytes','allocatedBytes',
                      'lastWriteFiletime','deletePending','directory')) {
        if ([string]$A.$n -cne [string]$B.$n) { return $false }
    }; return $true
}
function Desktop-PathCheck([string]$Path) {
    $at=[IO.Path]::GetFullPath($Path)
    while ($at) {
        if (Test-Path -LiteralPath $at) {
            $entry=Get-Item -LiteralPath $at -Force
            if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse path refused: $at" }
        }
        $parent=[IO.Directory]::GetParent($at)
        if ($null -eq $parent) { break }; $at=$parent.FullName
    }
}
function Desktop-SumFiles($Members) {
    [long]$bytes=0;[long]$allocated=0;[int]$files=0
    foreach ($m in $Members) { if (-not $m.identity.directory) {
        $files++; $bytes += [long]$m.identity.logicalBytes; $allocated += [long]$m.identity.allocatedBytes
    }}
    [pscustomobject]@{files=$files;logicalBytes=$bytes;allocatedBytes=$allocated}
}
function Desktop-MatchReference([string]$Text,[string]$File,$Candidate,[string]$Root,[switch]$Normalized) {
    $normal=if($Normalized){$Text}else{$Text.Replace('\','/').ToLowerInvariant()}
    $rel=$Candidate.relativePath.ToLowerInvariant()
    $absolute=($Root.Replace('\','/').TrimEnd('/')+'/'+$rel).ToLowerInvariant()
    if ($normal.Contains($rel) -or $normal.Contains($absolute)) { return 'LITERAL_REFERENCE' }
    $build=($rel.Split('/')[0..2] -join '/')
    if ($File.Replace('\','/').ToLowerInvariant().StartsWith($build+'/') -and
        $normal.Contains('cmakefiles/'+($rel -split '/cmakefiles/')[1])) { return 'OWN_BUILD_RELATIVE_RECIPE' }
    return $null
}
function Desktop-OwnershipStatus($Query) {
    if ($Query.status -eq 'RESOURCE_USERS_OBSERVED') { return 'OBSERVED_USERS_OF_REGISTERED_BUILD_FILES' }
    if ($Query.status -eq 'NO_REGISTERED_RESOURCE_USERS_REPORTED') { return 'INCONCLUSIVE_NOT_COMPLETE_HANDLE_ENUMERATION' }
    return 'INCONCLUSIVE_QUERY_UNAVAILABLE_OR_INCOMPLETE'
}
function Desktop-References([string]$Root,[string]$Report,$Data,$Verification) {
    $paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $recorded=@{}
    foreach ($i in $Data.inputs) { $recorded[$i.path.Replace('\','/')]=$i.sha256 }
    foreach ($i in $Data.inputs) { $null=$paths.Add((Join-Path $Root $i.path)) }
    # Discover current build graphs without invoking CMake/CTest/Ninja or traversing _deps.
    $discoveryErrors=[Collections.Generic.List[string]]::new()
    foreach ($build in Get-ChildItem -LiteralPath (Join-Path $Root 'out/build') -Directory -Force) {
        try {
            Desktop-PathCheck $build.FullName
            foreach ($file in Get-ChildItem -LiteralPath $build.FullName -File -Force) {
                if ($file.Name -eq 'CMakeCache.txt' -or $file.Extension -eq '.ninja' -or $file.Name -eq 'CTestTestfile.cmake') { $null=$paths.Add($file.FullName) }
            }
            $cm=Join-Path $build.FullName 'CMakeFiles'
            if (Test-Path -LiteralPath $cm) {
                Desktop-PathCheck $cm
                foreach ($file in Get-ChildItem -LiteralPath $cm -File -Filter '*.ninja') { $null=$paths.Add($file.FullName) }
            }
        } catch { $discoveryErrors.Add($_.Exception.ToString()) }
    }
    # Bounded live historical/recovery-reference scan. This excludes the audit's own
    # administrative inventories, whose candidate lists are not consumer dependencies.
    $skip=@((Join-Path $Root 'test-results/storage-audit-20261125-01'),
            (Join-Path $Root 'test-results/storage-cleanup-phase2a-20261125-01'),
            (Join-Path $Root 'test-results/storage-cleanup-phase2b-preparation-20261125-01'),$Report)
    $todo=[Collections.Generic.Stack[string]]::new();$todo.Push((Join-Path $Root 'test-results'))
    $allowed=@('.json','.md','.txt','.log','.xml','.csv','.cmd','.bat','.ps1','.cmake','.ninja','.py')
    while ($todo.Count) {
        $dir=$todo.Pop(); if ($skip -icontains $dir) { continue }
        try {
            Desktop-PathCheck $dir
            foreach ($item in Get-ChildItem -LiteralPath $dir -Force) {
                if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse reference entry: $($item.FullName)" }
                if ($item.PSIsContainer) { $todo.Push($item.FullName) }
                elseif ($allowed -icontains $item.Extension) { $null=$paths.Add($item.FullName) }
            }
            if ($paths.Count -gt 50000) { $discoveryErrors.Add('REFERENCE_DISCOVERY_50000_FILE_BOUND');break }
        } catch { $discoveryErrors.Add($_.Exception.ToString()) }
    }
    $rows=[Collections.Generic.List[object]]::new(); $skipped=[Collections.Generic.List[object]]::new()
    [long]$bytes=0;[int]$read=0
    foreach ($path in ($paths | Sort-Object)) {
        try {
            Desktop-PathCheck $path; $info=Get-Item -LiteralPath $path -Force
            if ($info.Length -gt 8MB -or $bytes+$info.Length -gt 1GB) {
                $skipped.Add([pscustomobject]@{path=$path;reason='8MIB_FILE_OR_1GIB_TOTAL_BOUND'});continue
            }
            $identity=[MrrStorageReview.Native]::Read($path)
            $text=[IO.File]::ReadAllText($path);$hash=Desktop-Hash $path
            if (-not (Desktop-IdentityEqual $identity ([MrrStorageReview.Native]::Read($path)))) { throw "Reference changed during read: $path" }
            $rel=$path.Substring($Root.Length+1).Replace('\','/');$hits=[Collections.Generic.List[object]]::new()
            # Administrative evidence is hash-bound as an input, but is not a consumer.
            $administrative=$false
            foreach ($s in $skip) { if ($path.StartsWith($s+'\',[StringComparison]::OrdinalIgnoreCase)) { $administrative=$true } }
            $normalizedText=$text.Replace('\','/').ToLowerInvariant()
            if (-not $administrative) { foreach ($c in $Data.candidates) {
                $match=Desktop-MatchReference $normalizedText $rel $c $Root -Normalized
                if ($match) { $hits.Add([pscustomobject]@{candidate=$c.relativePath;kind=$match}) }
            }}
            $rows.Add([pscustomobject]@{path=$rel;identity=$identity;sha256=$hash;
                recordedInputHash=$(if($recorded.ContainsKey($rel)){$recorded[$rel]}else{$null});
                recordedInputMatches=$(if($recorded.ContainsKey($rel)){$recorded[$rel] -ceq $hash}else{$null});
                candidateReferences=$hits.ToArray();administrative=$administrative})
            $bytes+=$info.Length;$read++
        } catch { $skipped.Add([pscustomobject]@{path=$path;reason=$_.Exception.ToString()}) }
    }
    [pscustomobject]@{filesRead=$read;bytesRead=$bytes;files=$rows.ToArray();skippedOrUnreadable=$skipped.ToArray();
        discoveryErrors=$discoveryErrors.ToArray();
        status='BOUNDED_STATIC_REFERENCE_REVIEW_NOT_DEPENDENCY_CLEARANCE';
        limits='Literal/own-build-relative references only. No binary/debug/variable/external/private-project closure or retirement proof. New configs and changed input hashes remain blockers.'}
}

if ($SelfTest) {
    & (Join-Path $PSScriptRoot 'VerifyStoragePhase2B.ps1') -SelfTest
    $candidate=[pscustomobject]@{relativePath='out/build/headless/CMakeFiles/a.dir'}
    if ((Desktop-MatchReference 'E:/repo/out/build/headless/CMakeFiles/a.dir' 'src/x.cpp' $candidate 'E:\repo') -ne 'LITERAL_REFERENCE') { throw 'Literal reference lost' }
    if ((Desktop-MatchReference 'CMakeFiles/a.dir/x.obj' 'out/build/headless/build.ninja' $candidate 'E:\repo') -ne 'OWN_BUILD_RELATIVE_RECIPE') { throw 'Relative recipe lost' }
    if (Desktop-MatchReference 'CMakeFiles/a.dir/x.obj' 'out/build/other/build.ninja' $candidate 'E:\repo') { throw 'Cross-build relative ownership invented' }
    if ((Desktop-MatchReference 'out/build/headless/cmakefiles/a.dir' 'src/x.cpp' $candidate 'E:\repo' -Normalized) -ne 'LITERAL_REFERENCE') { throw 'Normalized reference lost' }
    if ((Desktop-OwnershipStatus ([pscustomobject]@{status='NO_REGISTERED_RESOURCE_USERS_REPORTED'})) -notmatch '^INCONCLUSIVE') { throw 'Empty query cleared ownership' }
    if ((Desktop-OwnershipStatus ([pscustomobject]@{status='UNAVAILABLE'})) -notmatch '^INCONCLUSIVE') { throw 'Unavailable query cleared ownership' }
    if ((Desktop-OwnershipStatus ([pscustomobject]@{status='RESOURCE_USERS_OBSERVED'})) -notmatch '^OBSERVED') { throw 'Observed resource users lost' }
    $sum=Desktop-SumFiles @([pscustomobject]@{identity=[pscustomobject]@{directory=$false;logicalBytes='3';allocatedBytes='4096'}})
    if ($sum.files -ne 1 -or $sum.logicalBytes -ne 3 -or $sum.allocatedBytes -ne 4096) { throw 'Allocation/count accounting differs' }
    Write-Output '8 desktop contracts passed; no process or Restart Manager query executed.'
    return
}
$root=[IO.Path]::GetFullPath((Split-Path $PSScriptRoot -Parent)).TrimEnd('\')
$baseFolder=Join-Path $root 'test-results/storage-cleanup-phase2b-preparation-20261125-01'
$baseline=Join-Path $baseFolder 'BASELINE.private.json'
$baselineHash='eec0fa985ef0443c98a2bc85f04fd6b54e85063a67808a6a6b94bfc92a518270'
Desktop-PathCheck $baseline
if ((Desktop-Hash $baseline) -cne $baselineHash) { throw 'Phase2A-derived exact baseline changed' }
$data=Desktop-Json $baseline
if ($data.candidates.Count -ne 129 -or [IO.Path]::GetFullPath($data.root).TrimEnd('\') -ine $root) { throw 'Wrong 129-candidate root/scope' }
foreach ($old in @('VerifyStoragePhase2B.ps1','StorageIdentity.cs')) {
    $pin=@($data.inputs | Where-Object path -eq ('tools/'+$old))
    if ($pin.Count -ne 1 -or (Desktop-Hash (Join-Path $PSScriptRoot $old)) -cne $pin[0].sha256) { throw 'Original identity verifier changed' }
}
if ((Desktop-Hash (Join-Path $PSScriptRoot 'StorageOpenFiles.cs')) -cne '23ad63de1182ae6911ef78bbf0e64824e9ffdb4b09cb055bf964c32ddc5cd820') { throw 'Desktop diagnostic helper changed' }
if (-not $OutputDirectory) {
    $OutputDirectory=Join-Path $root ('test-results/storage-desktop-verification-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[Guid]::NewGuid().ToString('N'))
}
$out=[IO.Path]::GetFullPath($OutputDirectory)
if (-not $out.StartsWith((Join-Path $root 'test-results')+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'New report must be beneath repository test-results' }
Desktop-PathCheck $out
if (Test-Path -LiteralPath $out) { throw 'Existing report path refused; never overwrite' }
if (-not (Test-Path -LiteralPath (Split-Path $out -Parent) -PathType Container)) { throw 'Report parent must already exist' }
$null=New-Item -ItemType Directory -Path $out
Desktop-Write (Join-Path $out 'in-progress.private.json') @{approved=$false;executionAuthorized=$false;status='IN_PROGRESS';scriptSha256=(Desktop-Hash $PSCommandPath)}
try {
    Write-Output 'Checking exact Phase2A identities and two-pass content/ACL stability...'
    $identityDir=Join-Path $out 'identity-checks'
    & (Join-Path $PSScriptRoot 'VerifyStoragePhase2B.ps1') -Baseline $baseline -BaselineSha256 $baselineHash -OutputDirectory $identityDir -MaintenanceWindowConfirmed:$MaintenanceWindowConfirmed
    $observed=Desktop-Json (Join-Path $identityDir 'observations.private.json')
    $observedHash=Desktop-Hash (Join-Path $identityDir 'observations.private.json')
    $start=Desktop-Json (Join-Path $identityDir 'processes-start.private.json')
    $end=Desktop-Json (Join-Path $identityDir 'processes-end.private.json')
    if (-not ('MrrStorageDesktop.OpenFiles' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'StorageOpenFiles.cs') }
    Write-Output 'Querying registered candidate-file users without shutting down or restarting anything...'
    $queries=[Collections.Generic.List[object]]::new()
    foreach ($build in @('headless','m23-verified','m235-verified','ninja-core')) {
        $group=@($observed.candidates | Where-Object { $_.relativePath.StartsWith('out/build/'+$build+'/') })
        $filePaths=[Collections.Generic.List[string]]::new();$query=$null
        try {
            foreach ($row in $group) {
                if (-not $row.phase2aIdentityMatches -or -not $row.twoPassStable -or $row.error) { throw 'Identity/scan uncertain; skip resource registration for this group' }
                foreach ($m in $row.members) {
                    $path=if ($m.path) { Join-Path $row.originalPath $m.path } else { $row.originalPath }
                    Desktop-PathCheck $path
                    if (-not (Desktop-IdentityEqual $m.identity ([MrrStorageReview.Native]::Read($path)))) { throw "Identity drift before resource query: $path" }
                    if (-not $m.identity.directory) { $filePaths.Add($path) }
                }
            }
            $query=[MrrStorageDesktop.OpenFiles]::Query($filePaths.ToArray())
        } catch {
            $query=[pscustomobject]@{status='UNAVAILABLE';operation='Diagnostic query or preflight';error=$_.Exception.ToString();users=@();completeHandleEnumeration=$false}
        }
        $entry=[pscustomobject]@{buildRoot=('out/build/'+$build);candidateCount=$group.Count;registeredFileCount=$filePaths.Count;
            observedUtc=[DateTime]::UtcNow.ToString('o');query=$query;ownershipStatus=(Desktop-OwnershipStatus $query);
            attribution='Any reported process uses at least one registered file in this build group; individual candidate ownership is not established.'}
        $queries.Add($entry);Desktop-Write (Join-Path $out ('open-files-'+$build+'.private.json')) $entry
    }
    Write-Output 'Rechecking live build/packaging and bounded historical/recovery references...'
    $verification=Desktop-Json (Join-Path $root 'test-results/storage-cleanup-phase2a-20261125-01/verification.private.json')
    $references=Desktop-References $root $out $data $verification
    Desktop-Write (Join-Path $out 'references.private.json') $references
    foreach ($i in $data.inputs) {
        if ((Desktop-Hash (Join-Path $root $i.path)) -cne $i.sha256) { throw "Recorded input drift after inspection: $($i.path)" }
    }
    if ((Desktop-Hash $baseline) -cne $baselineHash) { throw 'Baseline drift after inspection' }
    $manifestRows=[Collections.Generic.List[object]]::new()
    foreach ($row in $observed.candidates) {
        $sums=Desktop-SumFiles $row.members
        $original=@($data.candidates | Where-Object relativePath -eq $row.relativePath)[0]
        $currentRoot=@($row.members | Where-Object path -eq '')
        $own=@($queries | Where-Object { $row.relativePath.StartsWith($_.buildRoot+'/') })[0]
        $hits=@($references.files | ForEach-Object { $file=$_; foreach ($hit in $file.candidateReferences) {
            if ($hit.candidate -eq $row.relativePath) { [pscustomobject]@{file=$file.path;kind=$hit.kind} }
        }})
        $blockers=@($row.reasons)+@('OPEN_HANDLE_COVERAGE_NOT_EXHAUSTIVE','BUILD_RETIREMENT_OWNER_REVIEW_REQUIRED',
            'PUBLICATION_RECOVERY_OWNER_REVIEW_REQUIRED','INDIRECT_HISTORICAL_DEPENDENCIES_UNRESOLVED',
            'IMMEDIATE_PREMOVE_REVALIDATION_AND_SEPARATE_EXACT_APPROVAL_REQUIRED')
        if (@($own.query.users).Count) { $blockers+='OBSERVED_RESOURCE_USERS_REQUIRE_RESOLUTION' }
        if ($hits.Count) { $blockers+='RECORDED_REFERENCES_REQUIRE_REVIEW' }
        $manifestRows.Add([pscustomobject]@{originalPath=$row.originalPath;relativePath=$row.relativePath;
            classification='EXCLUDED';approvalEligible=$false;approved=$false;executionAuthorized=$false;proposedDestination=$null;
            recordedDirectoryIdentity=$original.directoryIdentity;recordedFileCount=$original.files.Count;
            recordedChildDirectoryCount=$original.childDirectoryCount;
            observedDirectoryIdentity=$(if($currentRoot.Count -eq 1){$currentRoot[0].identity}else{$null});
            completeMemberEvidence='identity-checks/observations.private.json';completeMemberEvidenceSha256=$observedHash;
            phase2aIdentityCheck=$(if($row.phase2aIdentityMatches){'PASS'}else{'FAIL_OR_INCOMPLETE'});
            twoPassStabilityCheck=$(if($row.twoPassStable){'PASS'}else{'FAIL_OR_INCOMPLETE'});
            measuredFiles=$sums.files;measuredLogicalBytes=$sums.logicalBytes;measuredAllocatedBytes=$sums.allocatedBytes;
            processSnapshotCheck=$(if($start.ok -and $end.ok){'OBSERVED_NOT_OWNERSHIP_CLEARANCE'}else{'INCONCLUSIVE_QUERY_UNAVAILABLE'});
            openFileOwnershipCheck=$own.ownershipStatus;resourceQueryReport=('open-files-'+($own.buildRoot.Split('/')[-1])+'.private.json');
            references=$hits;referenceCheck='STATIC_REVIEW_ONLY_INDIRECT_DEPENDENCIES_UNRESOLVED';
            blockers=@($blockers | Select-Object -Unique);identityReadError=$row.error})
    }
    Desktop-Write (Join-Path $out 'APPROVAL_MANIFEST.private.json') @{format='mrr-storage-desktop-verification-v1';
        baselineSha256=$baselineHash;approved=$false;executionAuthorized=$false;safeToAuthorizeQuarantine=$false;
        completeMemberEvidence='identity-checks/observations.private.json';completeMemberEvidenceSha256=$observedHash;
        candidateCount=$manifestRows.Count;eligibleCount=0;proposedMoves=@();maintenanceWindowAttested=[bool]$MaintenanceWindowConfirmed;
        candidates=$manifestRows.ToArray();note='Reported users are evidence; empty/error queries never prove no handles. No cleanup implemented.'}
    $lines=[Collections.Generic.List[string]]::new()
    $lines.Add('# Desktop storage verification — no cleanup')
    $lines.Add('');$lines.Add('Baseline: exact Phase2A-derived 129 directories. No moves authorized. New private reports only.')
    $lines.Add(('Identity matches: '+@($observed.candidates | Where-Object phase2aIdentityMatches).Count+'/129. Two-pass stability: '+@($observed.candidates | Where-Object twoPassStable).Count+'/129.'))
    $lines.Add(('Process snapshots: start='+$start.ok+', end='+$end.ok+'. ACL owners are security accounts, not active handle ownership.'))
    $lines.Add(('Live reference files read: '+$references.filesRead+'; skipped/unreadable='+@($references.skippedOrUnreadable).Count+'; discovery errors='+@($references.discoveryErrors).Count+'.'))
    $lines.Add('Restart Manager is a supported diagnostic resource-user query, not an exhaustive file/directory-handle inventory. Windows keeps temporary session bookkeeping; no project resources or security settings are changed. No shutdown/restart APIs are called.')
    $lines.Add('Publication/recovery and historical build retirement still require independent review. Process snapshots cannot exclude intervening/future writers, missing fields, external scripts or other-user intent. All 129 remain excluded; zero eligible moves.')
    $lines.Add('');$lines.Add('| Candidate | Identity | Stable | Files | Allocated bytes | Resource-user check |')
    $lines.Add('| --- | --- | --- | ---: | ---: | --- |')
    foreach ($r in $manifestRows) { $lines.Add('| '+$r.relativePath+' | '+$r.phase2aIdentityCheck+' | '+$r.twoPassStabilityCheck+' | '+$r.measuredFiles+' | '+$r.measuredAllocatedBytes+' | '+$r.openFileOwnershipCheck+' |') }
    Desktop-NewText (Join-Path $out 'REPORT.private.md') ($lines -join [Environment]::NewLine)
    Write-Output ('Desktop verification complete: '+$out)
    Write-Output 'Review REPORT.private.md and APPROVAL_MANIFEST.private.json. No cleanup/quarantine performed or approved.'
} catch {
    Desktop-Write (Join-Path $out 'incomplete.private.json') @{status='INCOMPLETE_REJECT_ALL';approved=$false;executionAuthorized=$false;error=$_.Exception.ToString()}
    throw
}
