# Wiimote AirMouse (FreePIE)

> Turn an old Wii Remote (no MotionPlus, no sensor bar) into an air mouse on Windows using only its 3-axis accelerometer — a FreePIE script.
>
> 센서바도 MotionPlus도 없는 구형 Wii 리모컨을, 3축 가속도계만으로 윈도우에서 에어마우스처럼 쓰는 FreePIE 스크립트입니다.

## 이게 뭔가요

집에 굴러다니는 구형 Wii 리모컨(`RVL-003` / `RVL-CNT-01`, MotionPlus 없음)에는 3축 가속도계가 들어 있습니다.
이 스크립트는 그 가속도 값의 변화를 마우스 커서 이동으로 바꿔 줍니다.

- 적외선(IR) 센서바를 쓰지 않습니다. 센서바가 없어도, 리모컨을 TV 쪽으로 겨누지 않아도 됩니다.
- MotionPlus(자이로) 확장이 없어도 됩니다. 순수 가속도계만 사용합니다.
- `B` 버튼을 누르고 있는 동안만 커서가 움직입니다. 평소에는 손을 자유롭게 써도 커서가 흔들리지 않습니다.
- `Home` 버튼으로 "지금 잡은 자세"를 기준점으로 잡을 수 있어, 팔 자세가 불편해지면 언제든 다시 영점을 잡으면 됩니다.

## 요구 사항

| 항목 | 내용 |
| --- | --- |
| OS | Windows 10 / 11 |
| 리모컨 | 오리지널 Wii 리모컨 (`RVL-003` / `RVL-CNT-01`). MotionPlus·센서바 불필요 |
| 연결 | Bluetooth. Windows에서 `Win + R` → `devicepairingwizard` 로 PIN 없이 페어링 |
| 소프트웨어 | [FreePIE](https://github.com/AndersMalmgren/FreePIE/releases) v1.12.759 이상 |

## 사용 방법

1. 리모컨의 `1` + `2` 버튼을 동시에 눌러 페어링 모드로 만듭니다. (앞쪽 LED가 깜빡입니다)
2. Windows에서 `Win + R` 을 누르고 `devicepairingwizard` 를 실행해 Wii 리모컨을 추가합니다. PIN은 비워 두고 다음으로 넘어가면 됩니다.
3. FreePIE를 실행하고 `wiimote_airmouse.py` 를 열어 스크립트를 로드합니다.
4. FreePIE에서 `F5` (Run) 로 스크립트를 실행합니다.
5. 이제 `B` 버튼을 누른 채 리모컨을 기울이면 마우스 커서가 움직입니다.

> 페어링이 계속 풀리거나 FreePIE에서 리모컨이 잡히지 않으면, 장치 관리자에서 해당 Bluetooth 장치를 제거한 뒤 1~2번을 다시 하면 대부분 해결됩니다.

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
- FreePIE는 리모컨을 하나만 잡도록 설계된 스크립트입니다(`wiimote[0]`). 여러 개를 동시에 쓰려면 인덱스를 바꿔야 합니다.

## 라이선스

MIT License — [LICENSE](LICENSE) 참고. 자유롭게 고쳐서 쓰세요.
