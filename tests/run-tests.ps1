$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
& (Join-Path $root 'build.ps1')
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
& (Join-Path $vsPath 'MSBuild\Current\Bin\MSBuild.exe') (Join-Path $PSScriptRoot 'game_tests.vcxproj') /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo
if ($LASTEXITCODE -ne 0) { throw '테스트 빌드 실패' }
& (Join-Path $PSScriptRoot 'x64\Debug\game_tests.exe')
if ($LASTEXITCODE -ne 0) { throw '도메인 테스트 실패' }
& (Join-Path $PSScriptRoot 'console-scenarios.ps1') -Exe (Join-Path $root 'x64\Debug\DessertTycoon.exe')
