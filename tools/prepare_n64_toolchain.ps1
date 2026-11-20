[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ZigArchive,
    [string]$Destination=(Join-Path $PSScriptRoot '../out/tools/zig-0.14.1')
)
$ErrorActionPreference='Stop'
$archive=(Resolve-Path -LiteralPath $ZigArchive).Path
if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne '554f5378228923ffd558eac35e21af020c73789d87afeabf4bfd16f2e6feed2c'){
    throw 'Use the official zig-x86_64-windows-0.14.1.zip; SHA-256 differs.'
}
if(Test-Path -LiteralPath $Destination){throw 'Choose a new compiler destination.'}
Expand-Archive -LiteralPath $archive -DestinationPath $Destination
$compiler=Join-Path $Destination 'zig-x86_64-windows-0.14.1/zig.exe'
if((& $compiler version) -ne '0.14.1'){throw 'Compiler version verification failed.'}
Write-Output "Configure with -DMRR_N64_ZIG=$([IO.Path]::GetFullPath($compiler))"
