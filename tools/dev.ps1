[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [switch]$Ninja,
    [switch]$CoreOnly,
    [switch]$GpuTest,
    [string]$ArchiveDirectory,
    [string]$SameBoyRoot,
    [string]$SameBoyLlvmDir,
    [string]$RgbdsDir,
    [string]$AresSdk,
    [string]$AresLlvmDir
)

$ErrorActionPreference = 'Stop'
if ($CoreOnly -and $GpuTest) { throw '-GpuTest requires the graphical application.' }
if ($ArchiveDirectory) { $ArchiveDirectory = (Resolve-Path -LiteralPath $ArchiveDirectory).Path }

$preset = if ($Ninja) { 'ninja' } else { 'windows' }
if ($CoreOnly) { $preset += '-core' }
$gpu = if ($GpuTest) { 'ON' } else { 'OFF' }
$arguments = @('--preset', $preset, '-D', "MRR_ENABLE_GPU_TEST=$gpu")
if ($ArchiveDirectory) { $arguments += @('-D', "MRR_ARCHIVE_DIR=$ArchiveDirectory") }
if ($SameBoyRoot) { $arguments += @('-D', "MRR_SAMEBOY_ROOT=$((Resolve-Path -LiteralPath $SameBoyRoot).Path)") }
if ($SameBoyLlvmDir) { $arguments += @('-D', "MRR_SAMEBOY_LLVM_DIR=$((Resolve-Path -LiteralPath $SameBoyLlvmDir).Path)") }
if ($RgbdsDir) { $arguments += @('-D', "MRR_RGBDS_DIR=$((Resolve-Path -LiteralPath $RgbdsDir).Path)") }
if ($AresSdk) { $arguments += @('-D', "MRR_ARES_SDK=$((Resolve-Path -LiteralPath $AresSdk).Path)") }
if ($AresLlvmDir) { $arguments += @('-D', "MRR_ARES_LLVM_DIR=$((Resolve-Path -LiteralPath $AresLlvmDir).Path)") }

Push-Location (Join-Path $PSScriptRoot '..')
try {
    cmake @arguments
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed ($LASTEXITCODE)." }
    cmake --build "out/build/$preset" --config $Configuration --parallel
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)." }
    ctest --test-dir "out/build/$preset" -C $Configuration --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Tests failed ($LASTEXITCODE)." }
} finally {
    Pop-Location
}
