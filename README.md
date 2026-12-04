# Little Bakery

## 실행

GitHub [Releases](../../releases/latest)에서 제출용 ZIP을 다운로드한다.
Windows x64에서 ZIP 전체를 푼 다음 `DessertTycoon.exe`를 실행한다.
그림과 효과음은 게임에 포함되어 있다.

## 소스 빌드

Visual Studio 2022에서 `11.sln`을 열고 `Release | x64`로 빌드한다.
Visual Studio Installer의 **C++를 사용한 데스크톱 개발**(MSVC v143, Windows SDK)이 필요하다.
PowerShell에서는 `.\build.ps1 -Configuration Release`로 빌드할 수 있다.

단일 파일 버전은 x64 Native Tools Command Prompt에서
`cl /std:c++17 /EHsc /utf-8 /O1 /MT LittleBakery.cpp`로 빌드한다.

## 자동 검사

PowerShell에서 `.\tests\run-tests.ps1`을 실행하면 게임 규칙과 콘솔 시나리오를 검사한다.
