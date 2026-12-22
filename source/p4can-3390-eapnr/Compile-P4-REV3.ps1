[CmdletBinding()]
param(
    [string]$ArduinoCli = 'arduino-cli',
    [string]$OutputRoot = '',
    [switch]$DryRun
)
# Same multilingual build/packaging path, restricted to hardware REV3.X.
& (Join-Path $PSScriptRoot 'Compile-P4-All-Variants.ps1') @PSBoundParameters -Variants @('postv3')
exit $LASTEXITCODE
