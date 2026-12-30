# 개발 안내

## 코드 구조
```
src/
  main.cpp        시작과 종료. app/ 과 ui/ 를 순서대로 포함해 한 번에 컴파일한다
  version.h       이름과 버전 번호
  core/           보정 판단. Windows 와 무관한 순수 계산이라 tests/ 에서 그대로 쓴다
    filter.h        휠 튐 보정과 휠 상태 배우기
    wheels.h        마우스마다 따로 둔 휠 보정
    mouse.h         클릭, 드래그, 포인터, 스크롤 양
    diagnose.h      마우스 진단의 재는 규칙과 설정 고르기
  app/            Windows 와 만나는 부분
    state.h         공용 상수, 설정, 최근 신호
    storage.h       레지스트리, 저장 폴더, 자동 실행
    mice.h          연결된 마우스 찾기, 휠마다 배운 값 저장
    hook.h          마우스 신호를 받고 바꿔 내보내기
    tray.h          트레이 아이콘
    window.h        설정 창과 명령
  ui/             화면 (Direct2D 로 직접 그린다)
    draw.h          색과 그리기 도구. 설치 프로그램도 함께 쓴다
    scene.h/.hlsl   커서에 반응하는 배경
    base.h graph.h pages.h sheet.h guide.h diag.h frame.h input.h
  lang/           번역
    lang.h          언어 목록과 고르기
    en.h            영어 표
  setup/          설치 프로그램
  icon/           아이콘 원본(SVG)
tests/            검사
docs/ALGORITHM.md 보정 방식과 그 근거
docs/make_gifs.py README 의 GIF 만들기
```

`app/`과 `ui/`의 `.h`는 따로 쓰는 머리 파일이 아니라 `main.cpp`를 주제별로 나눈 조각입니다. 앞 파일의 `static` 상태를 뒤 파일이 쓰므로 포함 순서를 지켜야 합니다.

## 스레드
- **훅 스레드:** 마우스 신호를 받아 `core/`로 판단합니다. 여기서 오래 걸리면 마우스가 느려지므로 파일이나 레지스트리를 건드리지 않습니다.
- **내보내기 스레드:** 보정 출력은 여기서만 보냅니다. 훅 스레드에서 `SendInput`을 부르면 마우스가 약 300ms씩 멈춥니다.
- **UI 스레드:** 트레이, 설정 창, 저장. 설정은 이 스레드가 갖고 훅 스레드에는 복사본을 보냅니다.
- **배경 스레드:** 창을 보고 있을 때만 배경을 그립니다.

## 빌드
- `build.bat [출력 이름.exe]`: 앱이 실행 중이면 다른 이름으로 빌드한 뒤 실행하세요. 실행 중인 앱을 이어받습니다.
- `build_setup.bat`: 앱을 새로 빌드해 `dist\MouseDoctor-Setup.exe`에 넣습니다. 설치 파일 옵션은 `--silent`, `--dir=폴더`, `--no-desktop`, `--no-autorun`, `--lang=ko|en`입니다.
- 아이콘: `src/icon/*.svg`(크기별 세 가지)를 고친 뒤 `python src/make_icon.py`로 `app.ico`(켜짐)와 `off.ico`(꺼짐)를 다시 만듭니다. Pillow 와 Edge 가 필요합니다. 앱 안의 로고는 `src/ui/draw.h`의 `logo()`가 같은 모양으로 그립니다.
- 코드 모양은 `.clang-format`(C++)과 black `-l 120 -S`(Python)에 맞춥니다.

## 언어 더하기
코드에는 한국어 원문을 그대로 쓰고, 화면에 낼 때 `src/lang`의 표에서 번역을 찾습니다. 표에 없는 글은 한국어로 나옵니다.
1. `src/lang/en.h`를 `ja.h`처럼 복사해 오른쪽 글을 옮깁니다. `%d`, `%s` 같은 자리의 종류와 순서는 원문과 같아야 합니다.
2. `src/lang/lang.h`에서 새 파일을 포함하고 `kLangs`에 한 줄을 더합니다. 메뉴, 설치 창, Windows 언어 따라가기는 이 목록만 보고 작동합니다.
3. `CHANGELOG.ja.md`를 만들고 `src/app.rc`에 새 번호로 넣어 `kLangs`에 적습니다.
4. `python tests/lang_check.py`로 빠진 글과 어긋난 자리를 찾습니다.
5. 글이 칸에 들어가는지 봅니다. `set CL=-DLANG_CHECK` 뒤에 다른 이름으로 빌드해 화면 검사를 돌리면, 번역되지 않았거나 넘치거나 두 줄이 된 글이 `%TEMP%\lang-check.txt`에 모입니다.

새 글을 넣을 때 `text()`로 그리는 글은 저절로 번역됩니다. 서식이 있는 글은 `say()`로, 메뉴와 알림 상자에 넣는 글은 `T()`로 감쌉니다.

## 검사
| 무엇 | 방법 |
|---|---|
| 판단 규칙 | `tests\build_tests.bat unit replay simulate bench latency` 후 `tests\obj\unit.exe` |
| 휠 기록 재생 | `tests\obj\replay.exe tests\data\sample.txt` |
| 대량 시뮬레이션 | `tests\obj\simulate.exe tests\data\sample.txt 200` |
| 고장 종류별 비교(1.3.1, 새 방식, 기법을 뺀 것) | `tests\obj\bench.exe dev 60 act`, 마지막 확인만 `val 100 act` |
| 지연, CPU, 메모리 | `tests\obj\latency.exe`(앱 없이), `tests\obj\latency.exe <앱 전체 경로> [--mice]` |
| 실제 입력 경로 | `python tests/e2e.py`, `python tests/e2e_mouse.py` |
| 화면 | `python tests/ui_check.py <출력폴더> [옛 실행 파일...]` |
| 번역 표 | `python tests/lang_check.py` |
| 설치와 제거 | `python tests/setup_check.py <출력폴더>` |

- `tests/data/sample.txt`는 `tests/make_sample.py`가 만든 가상 기록입니다. 실제 사람의 기록은 저장소에 넣지 않습니다. 내 마우스로 재 보려면 앱의 **설정 > 진단 기록**에서 저장한 파일을 `tests/label.py`, `tests/relabel.py`에 차례로 넣어 만든 파일을 쓰세요. `tests/data/real-*.txt`는 git 이 무시합니다.
- 휠 상수는 `bench dev`와 내 기록으로만 정합니다. `val`을 보고 고치면 독립 검증이 아니게 됩니다.
- 지연은 PC 가 한가할 때 잽니다. 두 앱을 견줄 때는 환경 변수 `QUICK=1`로 번갈아 여러 번 돌립니다. 관리자 권한 창이 앞에 있으면 가상 입력이 막혀 재지 못합니다.
- 화면 검사는 환경 변수 `MM_PART=1`, `2`, `3`으로 나눠 1초 간격으로 함께 돌리면 빨리 끝납니다. 다른 이름의 실행 파일은 `MM_EXE`로, 화면 언어는 `MM_LANG=ko`나 `en`으로 정합니다. 설치 검사도 `MM_LANG`을 따릅니다.
- 화면과 설치 검사는 창을 띄웁니다. 검사용 이름을 따로 쓰므로 설치된 앱과 설정은 건드리지 않습니다.
- 휠 보정 식을 바꿀 때는 계산 결과만 보지 말고 써 본 느낌을 먼저 확인합니다. 까닭은 [ALGORITHM.md](ALGORITHM.md)에 있습니다.

## 새 버전 내기
1. `src/version.h`의 번호를 고칩니다.
2. `CHANGELOG.md`(영어)와 `CHANGELOG.ko.md`(한국어) 맨 위에 달라진 점을 적습니다. 빌드하면 앱의 **정보 > 업데이트 내역**에 그대로 나옵니다.
3. 위의 검사를 모두 돌린 뒤 `build_setup.bat`을 실행합니다.
4. 화면이 달라졌으면 `python docs/make_gifs.py en`과 `ko`로 README 의 GIF 를 다시 만듭니다.
5. 커밋 메시지, 릴리스 글, 저장소 소개는 영어로 씁니다.

새 오픈소스를 넣으면 전문을 `src/licenses`에 두고 앱의 라이선스 창과 README 두 개(영어, 한국어)에 함께 적습니다.

## 예전 이름에서 넘어오기
이 앱은 WheelFix → MouseMend → 마우스닥터로 이름이 바뀌었습니다. 버전은 마우스닥터 1.0.0부터 새로 셉니다. `MouseDoctor.exe`를 처음 실행하면 실행 중인 예전 앱을 끝내고 설정과 자동 실행 상태를 한 번 이어받습니다. 마우스닥터가 켜져 있으면 예전 앱은 켜지지 않아 이중으로 보정되지 않습니다. 이어받은 뒤에는 예전 실행 파일과 `HKCU\Software`, `%LOCALAPPDATA%`의 `MouseMend`, `WheelFix`를 지워도 됩니다.
