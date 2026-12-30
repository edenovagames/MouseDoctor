<div align="center">

<img src="docs/images/icon.png" width="104" alt="마우스닥터 아이콘">

# 마우스닥터

### 그 마우스, 아직 버리지 마세요.

거꾸로 튀는 스크롤, 두 번 눌리는 클릭, 중간에 놓치는 드래그.<br>
마우스닥터가 프로그램으로 바로잡아 드립니다. 무료입니다.

<a href="https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe"><img src="docs/images/download.ko.svg" width="330" alt="Windows용 마우스닥터 다운로드"></a>

[![버전](https://img.shields.io/github/v/release/EdenovaGames/MouseDoctor?style=flat-square&label=버전&color=1fd98a&labelColor=14201b)](https://github.com/EdenovaGames/MouseDoctor/releases/latest)
![Windows 10, 11](https://img.shields.io/badge/Windows-10%20%7C%2011-1fd98a?style=flat-square&labelColor=14201b)
[![라이선스](https://img.shields.io/badge/라이선스-GPL--3.0-1fd98a?style=flat-square&labelColor=14201b)](LICENSE)
[![Discord](https://img.shields.io/badge/Discord-참여하기-1fd98a?style=flat-square&labelColor=14201b)](https://discord.gg/y9m83Y4SRe)

[English](README.md) · **한국어**

<br>

<img src="docs/images/demo.ko.gif" width="800" alt="같은 스크롤을 나란히 보여 준다. 낡은 휠에서는 화면이 자꾸 위로 튀고, 마우스닥터를 켜면 아래로 고르게 내려간다.">

<sub>화면 속 페이지는 설명용 그림입니다. 움직임은 똑같은 고장 신호를 받은 마우스닥터가 실제로 내보낸 값입니다.</sub>

</div>

## 어떤 증상인가요?

| 이런 일이 생기면 | 이렇게 고칩니다 | 처음 |
|:--|:--|:-:|
| 🔃 아래로 굴렸는데 화면이 **위로 튄다** | **휠 튐 보정**이 잘못된 신호를 걸러 냅니다. 강도는 약·보통·강 | 켜짐 |
| ⏩ 한 칸 굴렸는데 **두 칸 움직인다** | 같은 **휠 튐 보정**이 두 번 읽힌 칸을 걸러 냅니다 | 켜짐 |
| 🖱️ 한 번 눌렀는데 **두 번 눌린다** | **더블 클릭 방지**. 기준 시간은 자동이거나 직접 정합니다(0.006~0.120초) | 켜짐 |
| ✋ 끌던 것이 **중간에 떨어진다** | **드래그 끊김 방지**가 짧은 끊김을 이어 줍니다 | 꺼짐 |
| 🎯 포인터가 **떨리거나 순간 튄다** | **포인터 떨림 보정** | 꺼짐 |
| 🐢 스크롤이 **너무 느리거나 빠르다** | **스크롤 속도**를 25~400%로 조절합니다 | 100% |
| 🚫 옆 버튼이나 휠 버튼이 **고장 났다** | **버튼 역할 바꾸기**로 다른 버튼에 맡깁니다 | 그대로 |

## 휠이 고쳐지는 모습을 직접 보세요

<div align="center">
<img src="docs/images/wheel.ko.gif" width="800" alt="앱의 실시간 그래프. 잘못된 휠 신호는 빨간색, 보정된 스크롤은 초록색">
</div>

**빨간색**은 마우스닥터가 걸러 낸 신호, **초록색**은 실제로 움직이는 스크롤입니다. 휠을 굴리는 동안 바로바로 그려집니다.

강도는 세 가지입니다. **보통**으로 시작해 보고, 그래도 튀면 **강**으로 바꾸세요.

| 강도 | 막아 낸 튐 | 방향을 바꿀 때 | 이럴 때 |
|:--|:-:|:-:|:--|
| 약 | 약 50% | 0.09초 | 가끔만 튀고, 방향을 자주 바꾼다 |
| **보통** (처음) | 약 80% | 0.17초 | 대부분의 튀는 휠 |
| 강 | 약 90% | 0.28초 | 많이 닳아 자주 튄다 |

<sub>실제로 닳은 휠 하나의 신호 5,602칸으로 잰 값입니다. 마우스마다 다를 수 있습니다.</sub>

**휠 상태는 스스로 배웁니다.** 처음에는 튀는 휠로 보고 시작합니다. 튀지 않는 휠이면 방향을 40번쯤 바꾼 뒤부터 대개 첫 칸에 바로 따라갑니다. 마우스를 여러 대 쓰면 마우스마다 따로 배우고 보정합니다.

## 뭐가 문제인지 모르겠다면, 마우스 진단

<div align="center">
<img src="docs/images/diagnosis.ko.gif" width="800" alt="증상을 고르고, 휠과 버튼을 재고, 내 마우스에 맞는 설정을 받는 과정">
</div>

겪는 문제를 고르고 안내대로 굴리고 누르면 됩니다. 내 마우스에 맞는 설정을 찾아 적용하고, 버튼 하나로 모두 되돌릴 수 있습니다.

## 내 취향대로

<div align="center">
<img src="docs/images/tour.ko.gif" width="800" alt="홈 화면, 스크롤 속도와 가속, 버튼 역할 바꾸기">
</div>

홈에서 모든 보정을 한눈에 봅니다. 스크롤 속도와 버튼 역할도 바꿀 수 있습니다. 라이트·다크 테마와 언어(한국어, 영어)는 **설정**에서 고릅니다.

## 1분이면 설치됩니다

1. **[설치 파일을 받아](https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe)** 실행합니다. 관리자 권한은 필요 없습니다.
2. <kbd>설치</kbd>를 누르고, 끝나면 <kbd>완료</kbd>를 누릅니다.
3. 짧은 안내를 넘기면 마우스 진단이 열립니다.

> [!IMPORTANT]
> 아직 코드 서명이 없어 **"Windows의 PC 보호"** 경고가 뜰 수 있습니다. 계속하려면 <kbd>추가 정보</kbd>를 누른 뒤 <kbd>실행</kbd>을 누르세요.

> [!TIP]
> 창을 닫아도 트레이에서 계속 작동합니다. 끝내려면 트레이 아이콘을 오른쪽 클릭하세요.

## 고장과 내 손을 구별하는 방법

```mermaid
flowchart LR
    A([휠 신호]) --> B{굴리던 쪽과<br>같은 방향인가?}
    B -- 예 --> C[바로 통과]
    B -- 아니요 --> D{계속<br>이어지는가?}
    D -- 아니요 --> E[잘못된 신호<br>화면이 되돌아가지 않음]
    D -- 예 --> F[진짜 방향 전환<br>새 방향으로 따라감]
```

반대 신호 하나는 고장일 수도 있고, 방향을 바꾼 것일 수도 있습니다. 마우스닥터는 첫 신호를 무시해 화면이 되돌아가지도, 가던 쪽으로 밀리지도 않게 하고, 대개 둘째 신호부터 새 방향으로 움직입니다. 튀지 않는 휠로 확인되면 대개 첫 신호부터 따라갑니다. 자세한 방식과 측정 결과는 [docs/ALGORITHM.md](docs/ALGORITHM.md)에 있습니다.

## 알아 두세요

<details>
<summary><b>내 정보가 밖으로 전송되나요?</b></summary>
<br>

아니요. 마우스닥터에는 인터넷으로 보내는 기능이 없습니다. 설정, 바로잡은 횟수, 휠 상태, 최근의 빠른 클릭 간격만 이 PC에 둡니다. 휠을 굴린 기록은 진단 기록을 직접 저장할 때가 아니면 남기지 않습니다. 홈페이지와 Discord 링크는 브라우저에서 열립니다.

</details>

<details>
<summary><b>고칠 수 없는 것은 무엇인가요?</b></summary>
<br>

- 신호를 아예 보내지 않는 버튼은 살릴 수 없습니다.
- 휠 고장이 아주 심하면 튐이 조금 남을 수 있습니다. 강도를 '강'으로 바꾸거나 휠을 청소해 보세요.
- 튀는 휠에서는 굴리던 중에 방향을 바꾸면 첫 칸이 무시됩니다. 잠깐 쉬었다 굴리면 첫 칸부터 움직입니다.
- 빠르게 굴릴 때 두 번 읽힌 칸은 정상 칸과 똑같아 보여 그대로 둡니다.
- 마우스를 직접 읽는 게임(Raw Input)에는 적용되지 않을 수 있습니다.
- 관리자 권한으로 실행한 창을 쓰는 동안에는 작동하지 않습니다. Windows 보안 규칙 때문입니다.

</details>

<details>
<summary><b>업데이트와 제거는 어떻게 하나요?</b></summary>
<br>

새 설치 파일을 실행하면 설정을 그대로 두고 업데이트합니다. 제거는 Windows **설정 > 앱 > 설치된 앱**에서 합니다.

</details>

<details>
<summary><b>어떤 Windows에서 쓸 수 있나요?</b></summary>
<br>

64비트 Windows 10과 11입니다. 직접 확인한 것은 Windows 11입니다.

</details>

<details>
<summary><b>소스에서 직접 빌드하려면?</b></summary>
<br>

Visual Studio 2022나 Build Tools의 C++ 도구가 있으면 됩니다. 따로 받을 것은 없습니다.

```
build.bat            → MouseDoctor.exe
build_setup.bat      → dist\MouseDoctor-Setup.exe
```

코드 구조, 검사 방법, 언어 추가 방법은 [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)에 있습니다.

</details>

## 라이선스

Copyright (C) 2026 Edenova Games. 코드는 [GNU GPL 3.0](LICENSE)으로 공개하며, 어떤 보증도 하지 않습니다. 누구나 쓰고, 고치고, 나눌 수 있습니다. 고친 것을 배포할 때는 그 코드도 같은 라이선스로 공개해야 합니다.

'마우스닥터', 'MouseDoctor', 'Edenova Games'라는 이름과 앱 아이콘(`src/icon`, `src/app.ico`, `src/off.ico`, `docs/images/icon.png`, 앱 안에 그려지는 같은 모양의 로고)은 여기에 들어가지 않습니다. 고친 것을 배포할 때는 다른 이름과 아이콘을 써 주세요. 고치지 않은 그대로 나눌 때는 그대로 두어도 됩니다.

휠 튐을 가려내는 방식은 [WheelScrollFixer](https://github.com/MeteAvci/WheelScrollFixer)에서 가져와 고쳤습니다. Copyright (c) 2025 Me the Tech, [MIT License](src/licenses/wheelscrollfixer.txt).

실행 파일에는 Microsoft C++ Standard Library가 들어 있습니다. Copyright (c) Microsoft Corporation, [Apache License 2.0 with LLVM Exceptions](src/licenses/microsoft-stl.txt).

<div align="center">
<br>

<a href="https://github.com/EdenovaGames/MouseDoctor/releases/latest/download/MouseDoctor-Setup.exe"><img src="docs/images/download.ko.svg" width="330" alt="Windows용 마우스닥터 다운로드"></a>

[업데이트 내역](CHANGELOG.ko.md) · [홈페이지](https://edenovagames.com/) · [Discord](https://discord.gg/y9m83Y4SRe) · support@edenovagames.com

</div>
