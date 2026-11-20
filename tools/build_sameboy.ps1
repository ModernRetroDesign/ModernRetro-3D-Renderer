[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$CpppArchive,
    [Parameter(Mandatory)][string]$LlvmBin,
    [Parameter(Mandatory)][string]$RgbdsBin,
    [Parameter(Mandatory)][string]$MakeExe,
    [string]$GitUsrBin = 'C:\Program Files\Git\usr\bin',
    [string]$Bash = 'C:/PROGRA~1/Git/usr/bin/bash.exe',
    [string]$Destination = (Join-Path $PSScriptRoot '../out/sameboy-v1.0.5')
)

$ErrorActionPreference = 'Stop'

function Resolve-PinnedArchive($Path, $Expected) {
    $archivePath = (Resolve-Path -LiteralPath $Path).Path
    if ((Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash -ne $Expected) {
        throw "Archive SHA-256 mismatch for $archivePath"
    }
    return $archivePath
}

function Invoke-BuildTool($Tool, [string[]]$Arguments) {
    & $Tool @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Tool failed ($LASTEXITCODE)" }
}

$sameboyArchive = Resolve-PinnedArchive $Archive 'fb61a80c829a340069c05435c05fdc861a3ef42f2d51c6f1316af55928189f60'
$headerArchive = Resolve-PinnedArchive $CpppArchive '772027024a09e0cbb831def1c9b3d6835d68f56f5ea465b2817089ef0332fa74'
$clangRoot = (Resolve-Path -LiteralPath $LlvmBin).Path
$rgbdsRoot = (Resolve-Path -LiteralPath $RgbdsBin).Path
$makePath = (Resolve-Path -LiteralPath $MakeExe).Path
$gitRoot = (Resolve-Path -LiteralPath $GitUsrBin).Path
$bashPath = (Resolve-Path -LiteralPath $Bash).Path.Replace('\', '/')
# GNU Make splits an unquoted SHELL path containing spaces. Retain the supplied short path.
if ($bashPath.Contains(' ')) {
    if ($Bash -match ' ') { throw 'Supply a space-free Git Bash path with -Bash.' }
    $bashPath = $Bash.Replace('\', '/')
}
if (!(Get-Command link.exe -ErrorAction SilentlyContinue) -or !$env:INCLUDE -or !$env:LIB) {
    throw 'Run from an x64 Visual Studio Developer PowerShell with SDK headers and libraries.'
}

$destinationPath = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $destinationPath) {
    throw 'Choose an empty build destination that does not yet exist.'
}
$toolsRoot = Join-Path $destinationPath 'build-tools/cppp'
New-Item -ItemType Directory -Path $toolsRoot -Force | Out-Null
Invoke-BuildTool tar.exe @('-xf', $sameboyArchive, '-C', $destinationPath, '--strip-components', '1')
Invoke-BuildTool tar.exe @('-xf', $headerArchive, '-C', $toolsRoot, '--strip-components', '1')

$savedPath = $env:Path
$savedMsystem = $env:MSYSTEM
try {
    $env:Path = "$clangRoot;$rgbdsRoot;$toolsRoot;$gitRoot;$savedPath"
    $env:MSYSTEM = 'MSYS'
    $compiler = Join-Path $clangRoot 'clang.exe'
    $assemblerVersion = & (Join-Path $rgbdsRoot 'rgbasm.exe') --version
    if ($LASTEXITCODE -ne 0 -or $assemblerVersion -ne 'rgbasm v1.0.4') {
        throw 'Use RGBDS v1.0.4 for the verified boot images and demo.'
    }
    $sources = Get-ChildItem -LiteralPath $toolsRoot -Filter '*.c' |
        Where-Object Name -ne 'unixisms.c' | Select-Object -ExpandProperty FullName
    Invoke-BuildTool $compiler (@('-Wno-deprecated-declarations', '-O2', '-o', (Join-Path $toolsRoot 'cppp.exe')) + $sources)
    $common = @('-C', $destinationPath, '-j8', 'CONF=release', 'PLATFORM=windows32', "SHELL=$bashPath")
    Invoke-BuildTool $makePath ($common + @('lib', 'DISABLE_DEBUGGER=1', 'DISABLE_CHEAT_SEARCH=1', 'DISABLE_CHEATS=1', 'DISABLE_REWIND=1'))
    Invoke-BuildTool $makePath ($common + @('build/bin/BootROMs/dmg_boot.bin', 'build/bin/BootROMs/cgb_boot.bin'))
    Write-Output "SameBoy v1.0.5 build root $destinationPath"
} finally {
    $env:Path = $savedPath
    $env:MSYSTEM = $savedMsystem
}
