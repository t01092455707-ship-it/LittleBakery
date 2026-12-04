# Optional checks that Visual Studio runs after a build when build\verify-on-build.txt contains "on".
# Writes PNG previews and a log to build\ so the result can be inspected without a terminal.
param([Parameter(Mandatory = $true)][string]$Exe)
$root = Split-Path $PSScriptRoot -Parent
$build = Join-Path $root 'build'
$flag = Join-Path $build 'verify-on-build.txt'
if (!(Test-Path -LiteralPath $flag) -or ((Get-Content -LiteralPath $flag -Raw).Trim() -ne 'on')) { exit 0 }
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$log = Join-Path $build 'verify-log.txt'
New-Item -ItemType Directory -Force -Path $build | Out-Null
"[$(Get-Date -Format 's')] $Exe" | Set-Content -Encoding UTF8 $log
function Note([string]$text) { $text | Add-Content -Encoding UTF8 $log }
try {
    & $Exe --research-export (Join-Path $build 'recipe-book-preview.png'); Note "recipe page export: $LASTEXITCODE"
    & $Exe --research-export (Join-Path $build 'recipe-book-index.png') --index; Note "recipe index export: $LASTEXITCODE"
    & $Exe --intro-export (Join-Path $build 'intro-frames'); Note "intro export: $LASTEXITCODE"
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $msbuild = Join-Path $vsPath 'MSBuild\Current\Bin\MSBuild.exe'
    $testBuild = & $msbuild (Join-Path $PSScriptRoot 'game_tests.vcxproj') /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo 2>&1
    Note ($testBuild | Out-String)
    if ($LASTEXITCODE -ne 0) { throw '테스트 빌드 실패' }
    Note ((& (Join-Path $PSScriptRoot 'x64\Debug\game_tests.exe') 2>&1) | Out-String)
    if ($LASTEXITCODE -ne 0) { throw '도메인 테스트 실패' }
    Note ((& (Join-Path $PSScriptRoot 'console-scenarios.ps1') -Exe $Exe 2>&1) | Out-String)
    Note 'VERIFY OK'
} catch {
    Note "VERIFY FAILED: $($_.Exception.Message)"
}
exit 0
