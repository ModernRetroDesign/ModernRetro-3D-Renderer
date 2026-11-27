# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [switch]$PreparedNative,
    [switch]$Plan,
    [string]$BuildDirectory = ('out/ci-debug/' + [Guid]::NewGuid().ToString('N'))
)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$buildRoot = [IO.Path]::GetFullPath((Join-Path $projectRoot $BuildDirectory))
$outputPrefix = [IO.Path]::GetFullPath((Join-Path $projectRoot 'out')) + [IO.Path]::DirectorySeparatorChar
if (-not $buildRoot.StartsWith($outputPrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'CI build output must be inside this checkout/out directory.'
}
if (Test-Path -LiteralPath $buildRoot) { throw 'Choose a fresh CI build directory; previous results are preserved.' }
$nativeKeys = @('MRR_ARES_SDK', 'MRR_ARES_LLVM_DIR', 'MRR_SAMEBOY_ROOT',
    'MRR_SAMEBOY_LLVM_DIR', 'MRR_RGBDS_DIR', 'MRR_N64_ZIG', 'MRR_FFMPEG_ROOT', 'MRR_ARCHIVE_DIR')
$configure = @('-S', $projectRoot, '-B', $buildRoot, '-G', 'Ninja',
    '-DCMAKE_BUILD_TYPE=Debug', '-DMRR_BUILD_APP=ON', '-DBUILD_TESTING=ON')
if ($PreparedNative) {
    foreach ($key in $nativeKeys) {
        $value = [Environment]::GetEnvironmentVariable($key)
        if ([String]::IsNullOrWhiteSpace($value)) { throw "Prepared native runner is missing $key; no fallback to mock qualification." }
        if ($value.Contains("`r") -or $value.Contains("`n") -or -not [IO.Path]::IsPathRooted($value)) {
            throw "Prepared native runner needs an absolute single-line $key path."
        }
        if (-not (Test-Path -LiteralPath $value)) { throw "Prepared native runner has an unavailable $key path." }
        $configure += "-D${key}=$value"
    }
    $configure += '-DMRR_ENABLE_GPU_TEST=ON' # Register/build only; never execute these tests here.
} else {
    foreach ($key in $nativeKeys) { $configure += "-D${key}=" }
    $configure += '-DMRR_ENABLE_GPU_TEST=OFF'
}
if ($Plan) {
    [pscustomobject]@{
        Configuration = 'Debug'; Generator = 'Ninja'; Application = $true
        PreparedNative = [bool]$PreparedNative; BuildOnly = $true
        CompilerProbe = '/MDd /Zi /FS'; BuildDirectory = $BuildDirectory
        RunApplicationTests = $false; UploadArtifacts = $false
    } | ConvertTo-Json
    return
}
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Execution is for a configured GitHub Actions runner; use -Plan for read-only local inspection.' }
if ($PreparedNative) {
    # Mask before printing any child output; never expose private SDK paths in job env YAML.
    foreach ($value in @($projectRoot, $env:USERPROFILE) + @($nativeKeys | ForEach-Object { [Environment]::GetEnvironmentVariable($_) })) {
        if (-not [String]::IsNullOrWhiteSpace($value)) {
            foreach ($form in @($value, $value.Replace('\', '/'), $value.Replace('/', '\')) | Select-Object -Unique) {
                Write-Output "::add-mask::$form"
            }
        }
    }
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer vswhere.exe is required.' }
$installation = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $installation) { throw 'Visual Studio 2022 x64 C++ tools are required.' }
$developerCommand = Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
$developerEnvironment = & $env:ComSpec /d /s /c "`"$developerCommand`" -arch=x64 -host_arch=x64 >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'The standard Visual Studio developer environment failed to initialize.' }
foreach ($line in $developerEnvironment) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}
New-Item -ItemType Directory -Path $buildRoot -ErrorAction Stop | Out-Null
$PSNativeCommandUseErrorActionPreference = $false # Check and preserve each real exit code below.
function Invoke-CiTool([string]$Tool, [string[]]$Arguments, [string]$LogName) {
    & $Tool @Arguments 2>&1 | Tee-Object -FilePath (Join-Path $buildRoot $LogName)
    if ($LASTEXITCODE -ne 0) { throw "$LogName failed with exit code $LASTEXITCODE; original output is retained." }
}
Push-Location $buildRoot
try {
    # Test the same Debug/PDB options that failed in the earlier agent environment.
    [IO.File]::WriteAllText((Join-Path $buildRoot 'probe.cpp'), 'int main() { return 0; }')
    Invoke-CiTool 'cl.exe' @('/nologo', '/EHsc', '/std:c++20', '/MDd', '/Zi', '/FS',
        'probe.cpp', '/Fe:probe.exe', '/Fo:probe.obj', '/Fd:compiler.pdb') 'compiler-probe.log'
    Invoke-CiTool (Join-Path $buildRoot 'probe.exe') @() 'compiler-probe-run.log'
    if (-not (Test-Path -LiteralPath (Join-Path $buildRoot 'compiler.pdb')) -or
        -not (Test-Path -LiteralPath (Join-Path $buildRoot 'probe.pdb'))) { throw 'Debug compiler/linker PDB output is missing.' }
    Invoke-CiTool 'cmake' $configure 'configure.log'
    Invoke-CiTool 'cmake' @('--build', $buildRoot, '--parallel', '2') 'build.log'
    [pscustomobject]@{
        Configuration = 'Debug'; PreparedNative = [bool]$PreparedNative
        CompilerProbePassed = $true; BuildSucceeded = $true
        RegressionTestsExecuted = $false; FullMilestoneQualification = $false
        Commit = (& git -C $projectRoot rev-parse HEAD)
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $buildRoot 'build-result.json') -Encoding utf8
} finally {
    Pop-Location
}
