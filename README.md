# Wiimote AirMouse

> Turn an old Wii Remote (no MotionPlus, no sensor bar) into an air mouse on Windows — a standalone `.exe` with automatic Bluetooth pairing, and a FreePIE script.
>
> 센서바도 MotionPlus도 없는 구형 Wii 리모컨을, 3축 가속도계만으로 윈도우에서 에어마우스처럼 쓰는 프로젝트입니다. 단독 실행 파일(`WiimoteAirMouse.exe`)과 [FreePIE 스크립트](docs/freepie-guide.md) 두 가지로 들어 있습니다.

## 제작 배경

이 리모컨은 집에 있는 아부지 닌텐도 Wii에 딸려 있던 물건입니다. 콘솔은 그대로 두고 리모컨만 쌔벼와서 굴려 본 게 이 프로젝트의 시작입니다.

평소라면 십자드라이버부터 들고 케이스를 열어 기판을 뜯고 납땜부터 했겠지만, 아부지 물건이라 그럴 수가 없었습니다. 잘못 건드렸다가 들키면 호적에서 파이니까요.

그래서 이번에는 순정 상태 그대로 케이스도, 버튼도, 기판도 손대지 않고 소프트웨어로만 안 되는 걸 되게 만드는 쪽으로 타협했습니다.

덕분에 하드웨어 개조 없이 리모컨만 있으면 누구나 똑같이 따라 할 수 있는 스크립트가 됐습니다. 뜯어보고 싶은 마음은 아직도 남아 있지만, 제 호적의 안녕을 위해 마음 한 켠 보안폴더에 저장해놨습니다.

## 이게 뭔가요

집에 굴러다니는 구형 Wii 리모컨(`RVL-003` / `RVL-CNT-01`, MotionPlus 없음)에는 3축 가속도계가 들어 있습니다.
이 프로젝트는 그 가속도 값의 변화를 마우스 커서 이동으로 바꿔 줍니다.

- 적외선(IR) 센서바를 쓰지 않습니다. 센서바가 없어도, 리모컨을 TV 쪽으로 겨누지 않아도 됩니다.
- MotionPlus(자이로) 확장이 없어도 됩니다. 순수 가속도계만 사용합니다.
- `B` 버튼을 누르고 있는 동안만 커서가 움직입니다. 평소에는 손을 자유롭게 써도 커서가 흔들리지 않습니다.
- `Home` 버튼으로 "지금 잡은 자세"를 기준점으로 잡을 수 있어, 팔 자세가 불편해지면 언제든 다시 영점을 잡으면 됩니다.

## 두 가지 버전

| | **WiimoteAirMouse.exe** (권장) | FreePIE 스크립트 |
| --- | --- | --- |
| 준비물 | `.exe` 파일 하나 | [FreePIE](https://github.com/AndersMalmgren/FreePIE/releases) 설치 + `wiimote_airmouse.py` |
| 블루투스 페어링 | **앱이 자동으로** (HID 무인증 직결, 필요할 때만 PIN) | `devicepairingwizard` 등으로 직접 |
| 화면 | 상태·감도 조절 GUI | 없음 (스크립트만) |
| 감도 조절 | 실행 중 슬라이더로 즉시 | 스크립트 숫자 수정 후 재실행 |
| 설명서 | 이 문서 | **[docs/freepie-guide.md](docs/freepie-guide.md)** |

---

# WiimoteAirMouse.exe — 단독 실행 버전

외부 런타임(.NET, Python, VC++ 재배포 패키지) 없이 **파일 하나로** 도는 Win32 C++ 앱입니다.
가속도계 리포트 파싱, 블루투스 HID 서비스 직결(실패할 때만 raw PIN 인증), `SendInput` 마우스 주입을 모두 앱 안에서 처리합니다.

## 내려받기

1. **[Releases](https://github.com/macboooook/-_-/releases)** 에 `WiimoteAirMouse.exe` 가 있는지 확인합니다.
2. 원하는 폴더에 두고 실행하면 끝입니다. (설치 과정 없음, 관리자 권한 불필요)

> 코드 서명이 없는 `.exe` 라서 처음 실행할 때 Windows SmartScreen 경고가 뜰 수 있습니다. 그때는 **`추가 정보` → `실행`** 을 누르면 그대로 실행됩니다.

Releases에 아직 빌드가 없다면 두 가지 방법이 있습니다.

- **직접 빌드** — 아래 [빌드하기](#빌드하기) 대로 Visual Studio에서 `build.bat` 한 번.
- **Actions 빌드 켜기** — 저장소의 [`ci/build.yml`](ci/build.yml) 내용을 GitHub 웹에서 `.github/workflows/build.yml` 파일로 만들면 Actions가 켜집니다. (GitHub 웹 UI → Add file → Create new file → 파일 이름에 `.github/workflows/build.yml`, 내용에 `ci/build.yml` 붙여넣기). 그 뒤로는 `main` 푸시마다 `WiimoteAirMouse-x64` 아티팩트가 생기고, `v*` 태그를 푸시하면 Releases에 exe가 첨부됩니다.

## 실행 화면

창 하나에 필요한 것을 다 담았습니다. 위에서부터:

- **상태 배너** — `대기 중 / 리모컨 찾는 중 / 페어링 진행 중 / 연결됨 · 에어마우스 활성 / 일시정지` 와 지금 해야 할 일을 한 줄로 안내합니다. 오른쪽 동그라미는 리모컨이 지금 어느 쪽으로 기울어 있는지 보여 줍니다.
- **`리모컨 찾기 및 페어링`** — 한 번 누르면 블루투스 스캔 → HID 서비스 직결까지 자동으로 끝납니다. 구형 `RVL-CNT-01`은 PIN 없이 바로 붙고, PIN은 안 될 때만 씁니다.
- **`일시정지 / 재개`** — 커서 입력만 잠시 멈춥니다. 연결은 유지됩니다.
- **감도 · 데드밴드** — 슬라이더로 실행 중에 바로 조절하고, `X축 반전` / `Y축 반전` 으로 커서 방향을 뒤집습니다. 설정은 `%APPDATA%\WiimoteAirMouse\settings.ini` 에 저장되어 다음 실행에도 유지됩니다.
- **페어링 가이드** — `SYNC` 버튼 위치와 순서를 글로 안내합니다.
- **조작법** — 버튼별 동작을 표로.

창을 닫으면 **트레이로 숨고 계속 실행**됩니다. 완전히 끄려면 트레이 아이콘을 오른쪽 클릭 → `종료`, 또는 창 아래 `프로그램 종료`.

## 처음 한 번: 페어링

원래 Wii 리모컨의 PIN은 `0000`·`1234` 같은 숫자가 아니라 **블루투스 MAC 주소를 뒤집은 6바이트 raw 값**입니다. Windows 설정 앱의 "Bluetooth 및 기타 장치 추가"는 그 값을 묻는 단계에서 막히고, `BluetoothAuthenticateDeviceEx` 로 PIN을 직접 주고받는 방식도 Windows 11에서는 리모컨 쪽에서 멈춰 버립니다. Dolphin 에뮬레이터가 같은 리모컨을 붙이는 방법은 **PIN 인증을 아예 건너뛰고 HID 서비스를 바로 켜는 것**이고, 이 앱도 1순위로 그 방식을 씁니다.

1. 리모컨 뒤쪽 **건전지 커버를 열고**, 가운데의 **빨간 `SYNC` 버튼**을 누릅니다. (앞쪽 LED가 깜빡이면 준비 완료)
2. 앱에서 **`리모컨 찾기 및 페어링`** 을 누릅니다. (최대 3회, 약 15초 동안 리모컨을 찾습니다)
3. 리모컨이 잡히면 **PIN 없이 HID 서비스로 바로 연결**되고(배너: `PIN 없이 HID 서비스로 바로 연결 중...`), 상태 배너가 `연결됨 · 에어마우스 활성` 으로 바뀝니다.

구형 `RVL-CNT-01`은 이 무인증 직결로 붙습니다. **PIN은 폴백**으로만 쓰입니다 — 신형 `RVL-CNT-01-TR` 처럼 PIN을 강제하는 모델이거나 무인증 서비스가 거부됐을 때만 아래 두 가지 PIN을 차례로 보냅니다.

- **빨간 `SYNC` 버튼(본딩 페어링)** — PIN은 **PC 쪽 블루투스 어댑터의 MAC** (1순위)
- **`1` + `2` 버튼(임시 페어링)** — PIN은 **리모컨 자신의 MAC** (2순위)

폴백까지 실패하면 상태 배너에 어느 단계에서 막혔는지 안내가 뜨고, 반쯤 만들어진 등록 정보는 그 자리에서 지웁니다.

> `SYNC` 로 잡으면 연결 정보가 PC에 저장돼, 다음부터는 아무 버튼이나 눌러 바로 재연결됩니다.
> 저장 없이 이번 한 번만 붙이려면 `1` + `2` 버튼을 **동시에** 누릅니다.

## 두 번째부터

앱을 켜면 등록된 리모컨을 먼저 찾아봅니다. 리모컨의 **아무 버튼(`A`)을 누르면** 연결되고, 자동으로 에어마우스 모드로 들어갑니다.
연결이 끊기면 앱이 스스로 다시 붙습니다(상태 배너에 `연결 끊김 · 재연결 중`).

## 조작법

| 버튼 | 동작 |
| --- | --- |
| `B` (홀드) | 커서 이동 — 리모컨을 기울인 방향으로 마우스가 움직입니다 |
| `Home` | 지금 잡고 있는 자세를 0점(기준)으로 영점 보정 |
| `1` | 커서를 화면 정중앙으로 이동 |
| `A` | 마우스 좌클릭 (누르고 있으면 드래그) |
| `+` | 마우스 우클릭 |
| 십자키 `위` / `아래` | 누르고 있는 동안 부드럽게 연속 휠 스크롤 (위 / 아래) |
| `-` | 일시정지 / 재개 |

## 감도 조절

앱 안의 슬라이더 두 개로 끝납니다.

- **감도 (x0.2 ~ x2.0)** — 값을 키우면 조금만 기울여도 커서가 크게 움직입니다. 화면이 크거나 커서가 굼뜨면 올리고, 너무 날카로우면 내리세요.
- **데드밴드 (0 ~ 100)** — 손 떨림을 무시하는 폭입니다. 기본값은 `8`로 거의 즉각 반응하고, 커서가 미세하게 떨리면 올리고 작은 움직임까지 잡고 싶으면 `0`까지 내리세요.
- **X축 / Y축 반전** — 리모컨을 든 방향과 커서 방향이 어긋날 때 눌러서 뒤집습니다. (기본값은 `Y축 반전` 켜짐)

## 빌드하기

Visual Studio(MSVC)만 있으면 됩니다. 외부 라이브러리는 쓰지 않고 Windows SDK의 `bthprops`, `hid`, `setupapi`, `user32`, `gdi32`, `gdiplus`, `shell32`, `ole32` 만 링크합니다.

**방법 1 — 배치 파일**

```bat
:: "x64 Native Tools Command Prompt for VS" 에서
build.bat
:: 결과: build\WiimoteAirMouse.exe
```

**방법 2 — CMake**

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

**방법 3 — 직접 컴파일** (정적 CRT `/MT`, Unicode, GUI 서브시스템)

```bat
rc /nologo /i res /fo build\app.res res\app.rc
cl /nologo /EHsc /O2 /MT /W3 /DUNICODE /D_UNICODE /Fo:build\ /Fd:build\ ^
   src\main.cpp src\wiimote.cpp /Fe:build\WiimoteAirMouse.exe ^
   /link /SUBSYSTEM:WINDOWS build\app.res ^
   bthprops.lib hid.lib setupapi.lib user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib advapi32.lib
```

CI 정의는 [`ci/build.yml`](ci/build.yml) 에 있습니다. 이 파일을 `.github/workflows/build.yml` 로 옮겨 두면(또는 GitHub 웹에서 같은 경로로 새로 만들면) `main` 푸시마다 `windows-latest` / MSVC x64 로 자동 빌드해 `WiimoteAirMouse-x64` 아티팩트를 올리고, `v*` 태그를 푸시하면 Releases에 exe를 첨부합니다. 빌드 로그에는 PE 확인(서브시스템·필수 import·`/MT` 정적 CRT) 단계가 포함됩니다.

## 동작 원리 (기술 노트)

- **자동 페어링** — `BluetoothFindFirstDevice`(`fReturnRemembered`, `fReturnUnknown`, `fIssueInquiry`, `cTimeoutMultiplier=4`)로 이름에 `RVL-CNT-01` 이 들어간 장치를 찾습니다. 잡히면 **인증 여부와 관계없이 먼저** `BluetoothSetServiceState(..., HumanInterfaceDeviceServiceClass_UUID, BLUETOOTH_SERVICE_ENABLE)` 로 HID 서비스를 켭니다(= Dolphin `IOWin.cpp` 와 같은 순서). `ERROR_SUCCESS` 또는 `ERROR_SERVICE_ALREADY_RUNNING` 이면 그대로 성공으로 보고 엔진 루프의 `OpenWiimoteHid()` 로 넘어갑니다. 이 무인증 직결이 실패했을 때만 `BluetoothRegisterForAuthenticationEx` 로 콜백을 걸고 `BluetoothAuthenticateDeviceEx` → `BLUETOOTH_AUTHENTICATE_RESPONSE`(`authMethod = LEGACY`, `pin[0..5]` = `BLUETOOTH_ADDRESS.rgBytes[0..5]`, `pinLength = 6`) → `BluetoothSendAuthenticationResponseEx` 로 PIN을 주고받은 뒤 HID 서비스를 한 번 더 켭니다. (Windows 11에서 `BluetoothAuthenticateDeviceEx` 기반 PIN 교환이 계속 멈추고 `devicepairingwizard` 의 "코드 없이 페어링" 만 동작하던 문제를 이 순서로 피합니다.)
  - `BluetoothAuthenticateDevice` 의 `pszPasskey` 는 NUL 종료 문자열이라 MAC에 `0x00` 바이트가 있으면 잘립니다. 그래서 raw 6바이트를 보내는 `...Ex` 콜백 방식을 씁니다.
  - 폴백에서도 `1` + `2` 임시 연결을 받아 줍니다. **PIN의 대상이 모드마다 반대**입니다 — 빨간 `SYNC`(본딩)는 **호스트(PC 블루투스 어댑터)의 MAC**, `1` + `2`(임시)는 **리모컨 자신의 MAC** 역순 6바이트입니다. 앱은 `BluetoothGetRadioInfo` 로 어댑터 주소를 먼저 확보해 **1순위**로 보내고, 인증이 끝나지 않으면 `BLUETOOTH_DEVICE_INFO.Address`(리모컨 MAC)로 **2순위** 시도합니다. 1차가 실패해도 인증 콜백 등록과 PIN은 두 시도 내내 유지되어, 리모컨이 늦게 PIN을 요청해도 응답합니다. (이전 버전은 순서가 반대여서 `SYNC` 로 잡을 때 리모컨이 거부하고 "PIN 인증 중"에서 멈추었습니다.)
- **유령 장치 정리** — 수동 페어링을 시작할 때 연결돼 있지 않은 `RVL-CNT-01` 등록 정보를 `BluetoothRemoveDevice` 로 먼저 지웁니다. 예전에 실패한 기록이 남아 있으면 Windows가 그 유령과 다시 붙어 `Code 31`(드라이버 오류)을 반복하기 때문입니다. 폴백 PIN 인증까지 실패한 장치는 그 자리에서 지웁니다. 반대로 무인증 HID 직결이 성공했거나, 이미 등록된 장치의 HID 서비스만 열리지 않은 경우에는 등록 정보를 지우지 않습니다.
- **대기 중 재연결** — 대기 루프에서는 `BluetoothSetServiceState` 를 반복 호출하지 않고 HID 핸들이 열리는지만 확인합니다. Windows 11의 `HidBth` 드라이버는 2.5초마다 서비스 상태를 건드리면 꼬이기 쉬운데, 페어링이 끝난 리모컨은 `A` 버튼을 누르면 Windows가 알아서 다시 붙여 줍니다. 서비스 활성화는 첫 실행과 페어링 직후에만 한 번 호출합니다. 첫 실행 때는 등록된 리모컨이 인증된 상태인지 따지지 않고 서비스를 올립니다(무인증 직결로 붙은 리모컨은 Windows 목록에 미인증으로 남기 때문).
- **HID** — `HidD_GetHidGuid` + `SetupDiGetClassDevs` + `HidD_GetAttributes` 로 `VID 0x057E`, `PID 0x0306`(또는 `0x0330`)을 찾아 `CreateFile` 로 엽니다. Output Report `0x12`(`[0x12, 0x00, 0x31]` — 연속 보고, 리포트 `0x31`)와 LED `0x11`(`[0x11, 0x10]`)을 보낸 뒤, `ReadFile` 로 22바이트 `0x31` 리포트를 읽어 버튼 2바이트와 10비트 가속도계 X/Y/Z를 파싱합니다.
- **마우스** — 가속도계 중립값(약 `512`) 기준 오프셋을 빼고, 데드밴드를 적용해 `SendInput`(`MOUSEEVENTF_MOVE` / `LEFTDOWN` / `RIGHTDOWN` / `WHEEL`)을 보냅니다. 가속도 값은 필터 없이 바로 쓰고, 버튼은 상태가 바뀔 때만 DOWN/UP을 쏘기 때문에 클릭·드래그가 정상 동작합니다. 갱신은 리포트가 오는 대로(약 100Hz)입니다.
- **연속 스크롤** — 십자키 `위`/`아래`를 누르고 있는 동안 휠 델타를 시간으로 적산해(약 720 units/s ≈ 초당 6노치) 매 리포트마다 작게 나눠 보냅니다. 한 번에 한 노치씩 90ms 간격으로 보내 끊기던 것을 브라우저 스크롤 애니메이션에 맞춘 방식입니다.
- **화면 정중앙 이동** — `1` 버튼을 누를 때 `GetCursorPos` → `MonitorFromPoint` → `GetMonitorInfo`로 커서가 있는 모니터의 작업 영역 중앙을 구해 `SetCursorPos`로 옮깁니다. (멀티모니터에서도 커서가 놓인 화면 중앙으로)

---

# FreePIE 스크립트 버전

`WiimoteAirMouse.exe` 없이, [FreePIE](https://github.com/AndersMalmgren/FreePIE/releases) 와 `wiimote_airmouse.py` 만으로 쓰는 방법은 별도 문서로 정리했습니다.

- 준비물: Windows 10/11, FreePIE v1.12.759 이상, 오리지널 Wii 리모컨(`RVL-003` / `RVL-CNT-01`)
- 블루투스 페어링: `devicepairingwizard` 마법사로 직접 (`Dolphin` / `WiinUPro` 우회 포함)
- 감도 조절: 스크립트 안의 숫자 수정 — 데드밴드 `1.2`, 배율 `1.8`

→ **[FreePIE 스크립트 가이드 (docs/freepie-guide.md)](docs/freepie-guide.md)**

## 라이선스

MIT License — [LICENSE](LICENSE) 참고. 자유롭게 고쳐서 쓰세요.
