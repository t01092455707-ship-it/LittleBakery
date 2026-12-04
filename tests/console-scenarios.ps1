# Console gameplay scenarios. Called by run-tests.ps1 and verify-after-build.ps1.
param([Parameter(Mandatory = $true)][string]$Exe)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
# Visual Studio build events run under code page 65001; keep piped input free of a BOM.
[Console]::InputEncoding = [System.Text.UTF8Encoding]::new($false)
function Run-Game([string]$InputText, [switch]$FromTitle) {
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $Exe
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardInput = $true
    $info.RedirectStandardOutput = $true
    $info.StandardOutputEncoding = [System.Text.UTF8Encoding]::new($false)
    $process = [System.Diagnostics.Process]::Start($info)
    $outputTask = $process.StandardOutput.ReadToEndAsync()
    # Existing scenarios exercise gameplay; enter it through the new title first.
    if (!$FromTitle) { $process.StandardInput.Write("1`n2`n") }
    $process.StandardInput.Write($InputText)
    $process.StandardInput.Close()
    if (!$process.WaitForExit(10000)) { $process.Kill(); throw '입력 테스트 시간 초과' }
    $result = $outputTask.GetAwaiter().GetResult()
    if ($process.ExitCode -ne 0) { throw '게임 비정상 종료' }
    $process.Dispose()
    return $result
}
function Expect([string]$Output, [string]$Expected) {
    if (!$Output.Contains($Expected)) {
        [System.IO.File]::WriteAllText((Join-Path $root 'build\scenario-failure.txt'), $Output, [System.Text.UTF8Encoding]::new($true))
        throw "출력 누락: $Expected"
    }
}
$demo = Run-Game ([System.IO.File]::ReadAllText((Join-Path $PSScriptRoot 'demo-input.txt')) + "`n")
Expect $demo '납품 완료'
Expect $demo '총매출 11,800원'
Expect $demo '지금 가진 돈  25,700원'
Expect $demo '총 판매 10개'
Expect $demo '장식 완성'
$buildDirectory = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
[System.IO.File]::WriteAllText((Join-Path $buildDirectory 'demo-transcript.txt'), $demo, [System.Text.UTF8Encoding]::new($true))
$invalid = Run-Game "abc`n99999999999999999`n-1`n9`n2`n2`n5`n2`n0`n1`n0 0 0 99`n1`n0`n5`n3`n1`n0`n3`n1`n0`n"
Expect $invalid '사이의 정수'
Expect $invalid '재료가 모자라거나'
Expect $invalid '꾸밀 케이크가 없어요'
Expect $invalid '돈이 부족해서'
Expect $invalid '납품 실패'
Expect $invalid '점 (-3)'
$cancel = Run-Game "1`n2 1 1 0`n1`n2`n2`n1`n5`n2`n1`n1`n1`n0`n0`n0`n0`n"
Expect $cancel '취소했어요. 재료는 쓰지 않았어요.'
Expect $cancel '진열대 1개'
$campaignInput = ((1..19 | ForEach-Object { "3`n1`n1`n" }) -join '') + "3`n1`n`n"
$campaign = Run-Game $campaignInput
Expect $campaign '동네 빵집 엔딩'
Expect $campaign '최종 자금     91,800원'
$eof = Run-Game "1`n"
Expect $eof '입력이 끝나 게임을 종료'
Write-Host 'PASS: interactive demo, invalid input, cancellation, 20-day ending, EOF'
$quick = Run-Game "5`n5`n2`n1`n0`n"
Expect $quick '이번 준비 비용: 4,200원'
Expect $quick '납품 완료'
Expect $quick '지금 가진 돈  27,100원'
$quickCancel = Run-Game "5`n5`n2`n0`n0`n0`n0`n"
Expect $quickCancel '가진 돈   20,000원'
if ($quickCancel.Contains('총매출')) { throw '취소한 자동 준비가 영업됨' }
$homeScreenOutput = Run-Game "0`n" -FromTitle
Expect $homeScreenOutput '[1]  플레이'
Expect $homeScreenOutput '[2]  설정'
Expect $homeScreenOutput '[0]  나가기'
Expect $homeScreenOutput '또 만나요'
if ($homeScreenOutput.Contains('1일째')) { throw '타이틀 나가기에서 게임이 시작됨' }
if (($homeScreenOutput -split "`n").Count -gt 34) { throw '첫 화면이 너무 김' }
Write-Host 'PASS: auto preparation, cancellation, compact home screen'
$basketEdit = Run-Game "1`n20 12`n-1 0 0 0`n100 0 0 0`n0 0 0 0`n1 2 3 4 extra`n20 12 6 4`n2`n2 1 1 0`n1`n0`n"
Expect $basketEdit '수량 4개를 각각'
Expect $basketEdit '구매 완료! 500원을 냈어요.'
Expect $basketEdit '가진 돈   19,500원'
$suggested = Run-Game "1`n`n1`n0`n"
Expect $suggested '구매 완료! 3,400원을 냈어요.'
Expect $suggested '✓ 재료 있어요'
$basketCancel = Run-Game "1`n20 12 6 4`n0`n0`n"
Expect $basketCancel '구매를 취소'
Expect $basketCancel '가진 돈   20,000원'
Write-Host 'PASS: basket checkout, suggested basket, editing, invalid quantities, cancellation'
$researchPlay = Run-Game "1`n3 1 2 2`n1`n4`n6`n3 1 2 2`n1`n0`n2`n6`n3`n1`n0`n"
Expect $researchPlay '딸기 타르트 해금 성공'
Expect $researchPlay '타르트 위에 딸기'
Expect $researchPlay '재료가 모자라거나'
Expect $researchPlay '총매출 3,600원'
$researchFailure = Run-Game "4`n3`n2 1 1 1`n1`n3`n9 9 9 9`n1`n3`n2 1 1 1`n0`n0`n0`n"
Expect $researchFailure '재료가 부족'
Expect $researchFailure '레시피와 배합이 달라요'
Expect $researchFailure '가진 돈   20,000원'
Write-Host 'PASS: recipe research, unlock, prototype sale, shortage, wrong mix, cancellation'
$settings = Run-Game "2`n1`n2`n0`n1`n0`n0`n" -FromTitle
Expect $settings '도움말 표시       꺼짐'
Expect $settings '화면 정리         꺼짐'
Expect $settings '1일째 / 20일'
if ($settings.Contains('지금 여기')) { throw '도움말 끄기 설정이 적용되지 않음' }
if ($settings.Contains('점장 모카')) { throw '도움말을 꺼도 안내 화면이 나옴' }
Expect $settings '타이틀로 돌아갑니다'
$restore = Run-Game "2`n1`n2`n3`n0`n1`n2`n0`n0`n" -FromTitle
Expect $restore '도움말 표시       켜짐'
Expect $restore '화면 정리         켜짐'
Expect $restore '지금 여기'
Expect $restore '연습 하루'
$titleInvalid = Run-Game "abc`n3`n0`n" -FromTitle
Expect $titleInvalid '0~2 사이의 정수'
$restart = Run-Game "1`n2`n5`n5`n2`n1`n0`n1`n2`n0`n0`n" -FromTitle
Expect $restart '지금 가진 돈  27,100원'
if (([regex]::Matches($restart, '가진 돈   20,000원')).Count -lt 2) { throw '새 게임이 초기화되지 않음' }
$titleEof = Run-Game '' -FromTitle
Expect $titleEof '입력이 끝나 게임을 종료'
$tutorial = Run-Game ("1`n1`n3`n" + ("`n" * 10) + "0`n0`n") -FromTitle
Expect $tutorial '튜토리얼 · 연습 영업'
Expect $tutorial '튜토리얼에서는 지금 [1]'
Expect $tutorial '튜토리얼 완료'
Expect $tutorial '본 게임 시작'
Expect $tutorial 'LITTLE BAKERY   1일째 / 20일'
Write-Host 'PASS: title menu, real settings, tutorial practice day, reset, invalid input, restart, title EOF'
$animationSetting = Run-Game "2`n4`n0`n0`n" -FromTitle
Expect $animationSetting '타이틀 움직임      꺼짐'
if ($animationSetting.Contains([char]27)) { throw '파일 출력에 애니메이션 제어 문자가 포함됨' }
Write-Host 'PASS: Little Bakery title, motion setting, clean redirected output'
