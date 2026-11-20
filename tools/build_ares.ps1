[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$AresArchive,
    [Parameter(Mandatory)][string]$Cc65Archive,
    [Parameter(Mandatory)][string]$WlaArchive,
    [Parameter(Mandatory)][string]$LlvmBin,
    [string]$Destination = (Join-Path $PSScriptRoot '../out/ares-v148'),
    [ValidateRange(1,32)][int]$Jobs = 8
)

$ErrorActionPreference = 'Stop'

function Resolve-Archive($Path, $Digest) {
    $absolute = (Resolve-Path -LiteralPath $Path).Path
    if ((Get-FileHash -LiteralPath $absolute -Algorithm SHA256).Hash -ne $Digest) {
        throw "SHA-256 mismatch for $absolute"
    }
    return $absolute
}

function Invoke-Tool($Tool, [string[]]$Arguments) {
    & $Tool @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Tool failed ($LASTEXITCODE)" }
}

$ares = Resolve-Archive $AresArchive '6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99'
$cc65 = Resolve-Archive $Cc65Archive '157b8051aed7f534e5093471e734e7a95e509c577324099c3c81324ed9d0de77'
$wla = Resolve-Archive $WlaArchive '38296a96bc20be873d17e0e88be0c5b20a15ef2ec4da5279600e56af30ad925a'
$clang = Join-Path (Resolve-Path -LiteralPath $LlvmBin).Path 'clang-cl.exe'
if (!$env:INCLUDE -or !$env:LIB) { throw 'Run from an x64 Visual Studio Developer PowerShell.' }
if ((& $clang --version | Select-Object -First 1) -notmatch 'clang version 20\.1\.8\b') {
    throw 'Use LLVM Clang 20.1.8.'
}
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$destinationPath = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $destinationPath) { throw 'Choose a new build destination.' }
$aresRoot = Join-Path $destinationPath 'ares'
$cc65Root = Join-Path $destinationPath 'cc65'
$wlaRoot = Join-Path $destinationPath 'wla-dx'
$wlaBuild = Join-Path $destinationPath 'wla-build'
$sdk = Join-Path $destinationPath 'sdk'
New-Item -ItemType Directory -Path $aresRoot, $cc65Root, $wlaRoot -Force | Out-Null
Invoke-Tool tar.exe @('-xf', $ares, '-C', $aresRoot, '--strip-components', '1')
Invoke-Tool tar.exe @('-xf', $cc65, '-C', $cc65Root, '--strip-components', '1')
Invoke-Tool tar.exe @('-xf', $wla, '-C', $wlaRoot, '--strip-components', '1')
Invoke-Tool cmake @('-S', (Join-Path $root 'cmake/AresNative'), '-B', $sdk, '-G', 'Ninja',
    '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_C_COMPILER=$clang", "-DCMAKE_CXX_COMPILER=$clang",
    "-DARES_SOURCE=$aresRoot", "-DCC65_SOURCE=$cc65Root", "-DMRR_SOURCE=$root")
Invoke-Tool cmake @('--build', $sdk, '--parallel', "$Jobs")
Invoke-Tool cmake @('-S', $wlaRoot, '-B', $wlaBuild, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
    "-DCMAKE_C_COMPILER=$clang")
Invoke-Tool cmake @('--build', $wlaBuild, '--target', 'wla-z80', 'wla-68000', 'wlalink', '--parallel', "$Jobs")
foreach ($tool in 'wla-z80.exe','wla-68000.exe','wlalink.exe') {
    Copy-Item -LiteralPath (Join-Path $wlaBuild "binaries/$tool") -Destination $sdk
}
Copy-Item -LiteralPath (Join-Path $aresRoot 'LICENSE') -Destination (Join-Path $sdk 'LICENSE.Ares')
Copy-Item -LiteralPath (Join-Path $aresRoot 'thirdparty/ymfm/LICENSE') -Destination (Join-Path $sdk 'LICENSE.ymfm')
Invoke-Tool python @((Join-Path $root 'tools/package_n64_notices.py'), '--ares', $aresRoot,
    '--out', (Join-Path $sdk 'LICENSE.N64'))
Write-Output "Configure ModernRetro3dRenderer with -DMRR_ARES_SDK=$sdk"
