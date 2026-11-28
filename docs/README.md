# docs — 문서와 UI 레이아웃 미리보기

- [`freepie-guide.md`](freepie-guide.md) — FreePIE 스크립트(`wiimote_airmouse.py`) 버전 전용 가이드. 페어링·실행·감도 튜닝을 다룹니다.

아래 PNG는 **Windows에서 실행해 찍은 스크린샷이 아닙니다.**
`tools/preview_layout.py` 가 `src/main.cpp` 의 레이아웃 상수와 그리기 순서를 PIL로 다시 구현해 그린 **레이아웃 검토용 미리보기**입니다. 폰트는 대체 폰트(한글 지원)를 쓰기 때문에 실제 실행 화면과 글꼴·안티앨리어싱이 다릅니다.

- `ui-preview-full.png` — 스크롤되는 전체 내용(약 1110px)
- `ui-preview.png` — 실제 창 높이(560×760)에서 처음 보이는 부분

카드 크기·여백·텍스트 줄바꿈·겹침을 Linux에서 확인하려고 만든 것이고, 실제 렌더링은 GDI+ 로 합니다.
