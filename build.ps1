param(
    [ValidateSet('Win32','x64')]
    [string]$Arch = 'Win32',

    [ValidateSet('Debug','Release')]
    [string]$Config = 'Release',

    [int]$Jobs = 4,
    [switch]$GenerateOnly,
    [switch]$OpenIDE,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$root = $PSScriptRoot
$sln = Join-Path $root 'MITAB.sln'

$vs = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2017\Community"
$msbuild = "$vs\MSBuild\15.0\Bin\MSBuild.exe"

if (!(Test-Path $msbuild)) {
    throw "MSBuild not found: $msbuild"
}

if (!(Test-Path $sln)) {
    throw "Solution not found: $sln"
}

if (!$GenerateOnly) {

    $target = if ($Clean) {
        'Rebuild'
    } else {
        'Build'
    }

    & $msbuild $sln `
        "/t:$target" `
        "/p:Configuration=$Config" `
        "/p:Platform=$Arch" `
        "/m:$Jobs" `
        "/nologo" `
        "/verbosity:minimal"

    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed ($LASTEXITCODE)"
    }

    Write-Host "Build completed: $Arch $Config" `
        -ForegroundColor Green
}

if ($OpenIDE) {
    Invoke-Item $sln
}