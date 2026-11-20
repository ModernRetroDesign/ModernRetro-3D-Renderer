[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [switch]$RequireNative,
    [switch]$Gpu,
    [switch]$SkipBuild
)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$buildRoot=(Resolve-Path -LiteralPath $BuildDirectory).Path
if(-not $SkipBuild){
    cmake --build $buildRoot --config $Configuration --parallel 1
    if($LASTEXITCODE){throw "Compatibility build failed ($LASTEXITCODE)"}
}
$testArguments=@('--test-dir',$buildRoot,'-C',$Configuration,'--output-on-failure','-R','compatibility|emulator_scope')
if(-not $Gpu){$testArguments+=@('-LE','gpu')}
ctest @testArguments
if($LASTEXITCODE){throw "Compatibility CTest failed ($LASTEXITCODE)"}
$runner=Join-Path $buildRoot "$Configuration/mrr_compatibility_runner.exe"
if(-not(Test-Path -LiteralPath $runner)){
    if($RequireNative){throw 'Required native runner unavailable; a core test pass is not native coverage'}
    Write-Output 'Native compatibility unavailable: this lane verified the app-free compatibility core only.'
    exit 0
}
$contentRoot=Join-Path (Split-Path -Parent $runner) 'assets/homebrew'
$outputRoot=Join-Path $buildRoot "compatibility-ci/$Configuration/$([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())"
& $runner --suite (Join-Path $projectRoot 'compatibility/public-all.json') --profiles (Join-Path $projectRoot 'profiles') --content-root $contentRoot --output $outputRoot
if($LASTEXITCODE){throw "Native public suite failed or blocked ($LASTEXITCODE); inspect $outputRoot"}
$summary=Get-Content -Raw -LiteralPath (Join-Path $outputRoot 'suite-summary.json') | ConvertFrom-Json
if($summary.passed -ne 8 -or $summary.failed -or $summary.skipped -or $summary.blocked -or $summary.cancelled){throw 'Native lane did not execute all eight original fixture scenarios successfully'}
Write-Output "Eight real-emulator scenarios passed; metadata reports: $outputRoot"
