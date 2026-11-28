# Wiimote AirMouse

> Turn an old Wii Remote (no MotionPlus, no sensor bar) into an air mouse on Windows — a standalone `.exe` with automatic Bluetooth pairing, and a FreePIE script.
>
> 센서바도 MotionPlus도 없는 구형 Wii 리모컨을, 3축 가속도계만으로 윈도우에서 에어마우스처럼 쓰는 프로젝트입니다. 단독 실행 파일(`WiimoteAirMouse.exe`)과 FreePIE 스크립트 두 가지로 들어 있습니다.

## 이게 뭔가요

집에 굴러다니는 구형 Wii 리모컨(`RVL-003` / `RVL-CNT-01`, MotionPlus 없음)에는 3축 가속도계가 들어 있습니다.
이 프로젝트는 그 가속도 값의 변화를 마우스 커서 이동으로 바꿔 줍니다.

- 적외선(IR) 센서바를 쓰지 않습니다. 센서바가 없어도, 리모컨을 TV 쪽으로 겨누지 않아도 됩니다.
- MotionPlus(자이로) 확장이 없어도 됩니다. 순수 가속도계만 사용합니다.
- `B` 버튼을 누르고 있는 동안만 커서가 움직입니다. 평소에는 손을 자유롭게 써도 커서가 흔들리지 않습니다.
- `Home` 버튼으로 "지금 잡은 자세"를 기준점으로 잡을 수 있어, 팔 자세가 불편해지면 언제든 다시 영점을 잡으면 됩니다.
- `B` 를 누르고 있는 동안 커서 옆에 반투명 파란 링(포인터)이 따라다녀서, 화면 어디를 겨누고 있는지 한눈에 보입니다. 원치 않으면 앱의 `포인터 링` 칩으로 끕니다.

## 두 가지 버전

| | **WiimoteAirMouse.exe** (권장) | FreePIE 스크립트 |
| --- | --- | --- |
| 준비물 | `.exe` 파일 하나 | [FreePIE](https://github.com/AndersMalmgren/FreePIE/releases) 설치 + `wiimote_airmouse.py` |
| 블루투스 페어링 | **앱이 자동으로** (PIN·HID 연결까지) | `devicepairingwizard` 등으로 직접 |
| 화면 | 상태·가이드·감도 조절 GUI | 없음 (스크립트만) |
| 감도 조절 | 실행 중 슬라이더로 즉시 | 스크립트 숫자 수정 후 재실행 |

---

# WiimoteAirMouse.exe — 단독 실행 버전

외부 런타임(.NET, Python, VC++ 재배포 패키지) 없이 **파일 하나로** 도는 Win32 C++ 앱입니다.
가속도계 리포트 파싱, 블루투스 raw PIN 인증, HID 서비스 활성화, `SendInput` 마우스 주입을 모두 앱 안에서 처리합니다.

## 내려받기

1. **[Releases](https://github.com/macboooook/-_-/releases)** 에 `WiimoteAirMouse.exe` 가 있는지 확인합니다.
2. 원하는 폴더에 두고 실행하면 끝입니다. (설치 과정 없음, 관리자 권한 불필요)
3. 가이드 사진을 쓰려면 같은 폴더에 `assets` 폴더를 만들고 사진을 넣습니다 — [가이드 사진 넣기](#가이드-사진-넣기).

Releases에 아직 빌드가 없다면 두 가지 방법이 있습니다.

- **직접 빌드** — 아래 [빌드하기](#빌드하기) 대로 Visual Studio에서 `build.bat` 한 번.
- **Actions 빌드 켜기** — 저장소의 [`ci/build.yml`](ci/build.yml) 내용을 GitHub 웹에서 `.github/workflows/build.yml` 파일로 만들면 Actions가 켜집니다. (GitHub 웹 UI → Add file → Create new file → 파일 이름에 `.github/workflows/build.yml`, 내용에 `ci/build.yml` 붙여넣기). 그 뒤로는 `main` 푸시마다 `WiimoteAirMouse-x64` 아티팩트가 생기고, `v*` 태그를 푸시하면 Releases에 exe가 첨부됩니다.

## 실행 화면

창 하나에 필요한 것을 다 담았습니다. 위에서부터:

- **상태 배너** — `대기 중 / 리모컨 찾는 중 / 페어링 진행 중 / 연결됨 · 에어마우스 활성 / 일시정지` 와 지금 해야 할 일을 한 줄로 안내합니다. 오른쪽 동그라미는 리모컨이 지금 어느 쪽으로 기울어 있는지 보여 줍니다.
- **`리모컨 찾기 및 페어링`** — 한 번 누르면 블루투스 스캔 → PIN 인증 → HID 연결까지 자동으로 끝납니다.
- **`일시정지 / 재개`** — 커서 입력만 잠시 멈춥니다. 연결은 유지됩니다.
- **감도 · 데드밴드** — 슬라이더로 실행 중에 바로 조절합니다. `X축 반전` / `Y축 반전` 으로 커서 방향을 뒤집고, `포인터 링` 으로 `B` 를 누를 때 따라다니는 화면 포인터를 켜고 끕니다. 설정은 `%APPDATA%\WiimoteAirMouse\settings.ini` 에 저장되어 다음 실행에도 유지됩니다.
- **페어링 가이드** — SYNC 버튼 위치와 순서, 그리고 넣어 둔 사진.
- **조작법** — 버튼별 동작을 표로.

창을 닫으면 **트레이로 숨고 계속 실행**됩니다. 완전히 끄려면 트레이 아이콘을 오른쪽 클릭 → `종료`, 또는 창 아래 `프로그램 종료`.

## 처음 한 번: 페어링

Wii 리모컨의 PIN은 `0000`·`1234` 같은 숫자가 아니라 **기기 블루투스 MAC 주소를 뒤집은 6바이트 raw 값**입니다. 그래서 Windows 설정 앱의 "Bluetooth 및 기타 장치 추가"에서는 PIN 입력 단계에서 막힙니다. 이 앱은 그 6바이트를 직접 보내기 때문에 마법사 없이 붙습니다.

1. 리모컨 뒤쪽 **건전지 커버를 열고**, 가운데의 **빨간 `SYNC` 버튼**을 누릅니다. (앞쪽 LED가 깜빡이면 준비 완료)
2. 앱에서 **`리모컨 찾기 및 페어링`** 을 누릅니다. (최대 3회, 약 15초 동안 리모컨을 찾습니다)
3. 리모컨이 잡히면 **PIN 인증과 HID 연결이 자동으로** 끝나고, 상태 배너가 `연결됨 · 에어마우스 활성` 으로 바뀝니다.

> `SYNC` 로 잡으면 연결 정보가 PC에 저장돼, 다음부터는 아무 버튼이나 눌러 바로 재연결됩니다.
> 저장 없이 이번 한 번만 붙이려면 `1` + `2` 버튼을 **동시에** 누릅니다.

## 두 번째부터

앱을 켜면 등록된 리모컨을 먼저 찾아봅니다. 리모컨의 **아무 버튼(`A`)을 누르면** 연결되고, 자동으로 에어마우스 모드로 들어갑니다.
연결이 끊기면 앱이 스스로 다시 붙습니다(상태 배너에 `연결 끊김 · 재연결 중`).

## 조작법

| 버튼 | 동작 |
| --- | --- |
| `B` (홀드) | 커서 이동 — 리모컨을 기울인 방향으로 마우스가 움직입니다 (포인터 링 표시) |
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
- **포인터 링** — `B` 를 누르고 커서를 움직이는 동안 커서 자리에 반투명 파란 링이 따라다니는 표시입니다. 기본값은 켜짐이고, 거슬리면 이 칩으로 끕니다. (클릭을 가로채지 않고, 창 포커스도 뺏지 않습니다)

  ![포인터 링 도형 미리보기](docs/pointer-ring-preview.png)

## 가이드 사진 넣기

`WiimoteAirMouse.exe` 옆에 `assets` 폴더를 만들고 아래 이름 중 하나로 사진을 넣으면, 앱의 **페어링 가이드** 카드에 자동으로 표시됩니다.

```
WiimoteAirMouse.exe
assets\
  sync.jpg     ← 가장 먼저 찾음 (또는 sync.png, guide.jpg, pair.jpg ...)
```

정확한 파일 이름 목록은 [`assets/README.md`](assets/README.md) 참고. 사진이 없으면 안내 상자가 대신 표시됩니다.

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

- **자동 페어링** — `BluetoothFindFirstDevice`(`fReturnRemembered`, `fReturnUnknown`, `fIssueInquiry`, `cTimeoutMultiplier=4`)로 이름에 `RVL-CNT-01` 이 들어간 장치를 찾습니다. `!fAuthenticated` 이면 `BluetoothRegisterForAuthenticationEx` 로 콜백을 걸고 `BluetoothAuthenticateDeviceEx` 를 호출한 뒤, 콜백에서 `BLUETOOTH_AUTHENTICATE_RESPONSE`(`authMethod = LEGACY`, `pin[0..5]` = `BLUETOOTH_ADDRESS.rgBytes[0..5]`, `pinLength = 6`)를 `BluetoothSendAuthenticationResponseEx` 로 응답합니다. 이어 `BluetoothSetServiceState(..., HumanInterfaceDeviceServiceClass_UUID, BLUETOOTH_SERVICE_ENABLE)` 로 HID 서비스를 켭니다.
  - `BluetoothAuthenticateDevice` 의 `pszPasskey` 는 NUL 종료 문자열이라 MAC에 `0x00` 바이트가 있으면 잘립니다. 그래서 raw 6바이트를 보내는 `...Ex` 콜백 방식을 씁니다.
- **HID** — `HidD_GetHidGuid` + `SetupDiGetClassDevs` + `HidD_GetAttributes` 로 `VID 0x057E`, `PID 0x0306`(또는 `0x0330`)을 찾아 `CreateFile` 로 엽니다. Output Report `0x12`(`[0x12, 0x00, 0x31]` — 연속 보고, 리포트 `0x31`)와 LED `0x11`(`[0x11, 0x10]`)을 보낸 뒤, `ReadFile` 로 22바이트 `0x31` 리포트를 읽어 버튼 2바이트와 10비트 가속도계 X/Y/Z를 파싱합니다.
- **마우스** — 가속도계 중립값(약 `512`) 기준 오프셋을 빼고, 데드밴드를 적용해 `SendInput`(`MOUSEEVENTF_MOVE` / `LEFTDOWN` / `RIGHTDOWN` / `WHEEL`)을 보냅니다. 가속도 값은 필터 없이 바로 쓰고, 버튼은 상태가 바뀔 때만 DOWN/UP을 쏘기 때문에 클릭·드래그가 정상 동작합니다. 갱신은 리포트가 오는 대로(약 100Hz)입니다.
- **연속 스크롤** — 십자키 `위`/`아래`를 누르고 있는 동안 휠 델타를 시간으로 적산해(약 720 units/s ≈ 초당 6노치) 매 리포트마다 작게 나눠 보냅니다. 한 번에 한 노치씩 90ms 간격으로 보내 끊기던 것을 브라우저 스크롤 애니메이션에 맞춘 방식입니다.
- **화면 정중앙 이동** — `1` 버튼을 누를 때 `GetCursorPos` → `MonitorFromPoint` → `GetMonitorInfo`로 커서가 있는 모니터의 작업 영역 중앙을 구해 `SetCursorPos`로 옮깁니다. (멀티모니터에서도 커서가 놓인 화면 중앙으로)
- **포인터 링** — `WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE` 팝업 창 하나에 GDI+로 그린 56px 링을 `UpdateLayeredWindow(ULW_ALPHA)` 로 합성해 커서 위치에 띄웁니다. 클릭은 그대로 통과하고 포커스도 뺏지 않으며, `B` 를 떼거나 일시정지·연결 해제되면 `ShowWindow(SW_HIDE)` 로 숨깁니다. 표시 여부는 `B` 가 눌린 상태(엔진 스냅샷)와 `포인터 링` 칩 설정을 함께 봅니다.

---

# FreePIE 스크립트 버전

## 제작 배경

이 리모컨은 집에 있는 아부지 닌텐도 Wii에 딸려 있던 물건입니다. 콘솔은 그대로 두고 리모컨만 쌔벼와서 굴려 본 게 이 프로젝트의 시작입니다.

평소라면 십자드라이버부터 들고 케이스를 열어 기판을 뜯고 납땜부터 했겠지만, 아부지 물건이라 그럴 수가 없었습니다. 잘못 건드렸다가 들키면 호적에서 파이니까요.

그래서 이번에는 순정 상태 그대로 케이스도, 버튼도, 기판도 손대지 않고 소프트웨어로만 안 되는 걸 되게 만드는 쪽으로 타협했습니다.

덕분에 하드웨어 개조 없이 리모컨만 있으면 누구나 똑같이 따라 할 수 있는 스크립트가 됐습니다. 뜯어보고 싶은 마음은 아직도 남아 있지만, 제 호적의 안녕을 위해 마음 한 켠 보안폴더에 저징해놨습니다.

## 요구 사항

| 항목 | 내용 |
| --- | --- |
| OS | Windows 10 / 11 |
| 리모컨 | 오리지널 Wii 리모컨 (`RVL-003` / `RVL-CNT-01`). MotionPlus·센서바 불필요 |
| 연결 | Bluetooth — 아래 **Windows 10/11 블루투스 페어링** 절차 참고 |
| 소프트웨어 | [FreePIE](https://github.com/AndersMalmgren/FreePIE/releases) v1.12.759 이상 |

## Windows 10/11 블루투스 페어링

Wii 리모컨의 PIN은 `0000`·`1234` 같은 일반 숫자가 아니라 **기기 블루투스 MAC 주소를 뒤집은 6바이트 raw 값**입니다. 그래서 Windows 10/11 설정 앱의 "Bluetooth 및 기타 장치 추가" 창에서는 PIN 입력 단계에서 막힙니다. 아래 **방법 1**(구형 장치 추가 마법사)을 쓰면 PIN을 묻지 않고 붙일 수 있습니다.

> 위의 `WiimoteAirMouse.exe` 를 쓰면 이 절차가 필요 없습니다. 앱이 raw PIN을 직접 보냅니다.

### 방법 1: 구형 장치 추가 마법사 (`devicepairingwizard`) — 권장

1. `Win + R` 을 누르고 **`devicepairingwizard`** 를 입력한 뒤 실행합니다. (Windows 10/11 기본 설정창의 "장치 추가"는 PIN 입력을 요구해 막히므로 이 마법사를 씁니다)
2. 리모컨의 **건전지 커버 안쪽 빨간 `SYNC` 버튼** 을 누릅니다.
   - `SYNC` 로 잡으면 연결 정보가 PC에 저장돼, 다음부터는 아무 버튼이나 눌러 바로 재연결됩니다.
   - 저장 없이 이번 한 번만 임시로 붙이려면 `1` + `2` 버튼을 **동시에** 누릅니다.
3. 목록에 **`Nintendo RVL-CNT-01`** 이 나타나면 선택하고 **다음** 을 누릅니다.
4. PIN 입력 화면이 나오면 **아무 숫자도 입력하지 말고** 아래쪽 **'암호를 입력하지 않고 페어링'** 을 선택합니다.

### 방법 2: 전용 툴로 먼저 페어링 잡기 (마법사에서 목록에 안 뜰 때)

마법사에서 리모컨이 아예 잡히지 않으면, 블루투스 리모컨을 다루는 프로그램이 직접 연결을 잡게 한 뒤 그 연결을 넘겨받습니다.

1. `Dolphin` 에뮬레이터의 **연속 스캔(Continuous Scan)** 을 켜거나, `WiinUPro` 안의 **`Sync`** 버튼을 누릅니다. 이때도 리모컨의 **빨간 `SYNC` 버튼**을 함께 눌러 줍니다.
2. 목록에 리모컨이 잡히면 그 프로그램을 **완전히 종료**합니다. (트레이 아이콘까지 닫아 리모컨을 놓아 줍니다)
3. `FreePIE` 를 실행하고 스크립트를 로드하면, 이미 등록된 장치라 바로 잡힙니다.

> 팁: 방법 1로 한 번 저장해 두면 이후에는 `SYNC` 대신 아무 버튼(`A` 등)을 눌러도 재연결됩니다. 연결이 계속 끊기면 장치 관리자에서 `Nintendo RVL-CNT-01` 을 제거하고 위 절차를 처음부터 다시 하면 대부분 해결됩니다.

## 사용 방법

1. 위 **Windows 10/11 블루투스 페어링** 절차로 리모컨을 PC에 연결합니다.
2. `FreePIE` 를 실행하고 `wiimote_airmouse.py` 를 열어 스크립트를 로드합니다.
3. `F5` (Run) 로 스크립트를 실행합니다.
4. 이제 `B` 버튼을 누른 채 리모컨을 기울이면 마우스 커서가 움직입니다.

## 조작법

| 버튼 | 동작 |
| --- | --- |
| `B` (홀드) | 커서 이동 — 리모컨을 기울인 방향으로 마우스가 움직입니다 |
| `Home` | 지금 잡고 있는 자세를 0점(기준)으로 영점 보정 |
| `1` | 영점 보정 초기화 (`0.0, 0.0`) |
| `A` | 마우스 좌클릭 |
| `+` | 마우스 우클릭 |
| 십자키 `위` / `아래` | 마우스 휠 스크롤 (위 / 아래) |

## 감도 튜닝

스크립트 안의 두 숫자만 바꾸면 감도를 조절할 수 있습니다.

```python
mx = filters.deadband(ax - offset_x, 1.2)   # 1.2 = 데드밴드(손 떨림 무시 폭)
my = filters.deadband(ay - offset_y, 1.2)
mouse.deltaX = mx * 1.8                     # 1.8 = 이동 배율(감도)
mouse.deltaY = my * 1.8
```

- **데드밴드 (`1.2`)** — 값을 키우면 손 떨림에 커서가 덜 반응하고, 줄이면 미세한 움직임까지 잡습니다.
- **배율 (`1.8`)** — 값을 키우면 조금만 기울여도 커서가 크게 움직입니다. 화면이 크거나 커서가 굼뜨면 올리고, 너무 날카로우면 내리세요.

`system.threadExecutionInterval = 10` 은 갱신 주기(10ms ≈ 100Hz)입니다. 값을 키우면 CPU 부담이 줄지만 반응이 조금 둔해집니다.

## 참고

- 가속도계만 쓰기 때문에 커서가 완전히 1:1로 따라오지는 않습니다. 손목을 살짝 기울여 "밀어 주는" 감각으로 쓰면 훨씬 편합니다.
- 영점이 자꾸 어긋나면 `Home` 을 눌러 다시 잡는 습관을 들이면 됩니다. 팔을 내렸다 올릴 때마다 한 번씩.
- 연결이 자주 끊기면 위 **Windows 10/11 블루투스 페어링** 절차를 처음부터 다시 하는 게 가장 빠릅니다.
- FreePIE는 리모컨을 하나만 잡도록 설계된 스크립트입니다(`wiimote[0]`). 여러 개를 동시에 쓰려면 인덱스를 바꿔야 합니다.

## 라이선스

MIT License — [LICENSE](LICENSE) 참고. 자유롭게 고쳐서 쓰세요.
