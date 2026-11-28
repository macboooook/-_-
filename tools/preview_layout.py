"""Render a layout preview of the WiimoteAirMouse window.

This is NOT a Windows screenshot: it re-implements the same layout constants and
drawing order as src/main.cpp with PIL, so the geometry (card sizes, text fit,
overlaps) can be reviewed on Linux with a substitute Korean font.
"""
import os
from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc"

BG      = (15, 17, 21)
CARD    = (28, 32, 39)
INNER   = (20, 23, 29)
BORDER  = (46, 52, 62)
TEXT    = (236, 239, 244)
SUB     = (148, 157, 172)
DIM     = (104, 113, 128)
ACCENT  = (108, 140, 255)
ACCENT_BG = (44, 56, 92)
OK      = (74, 222, 128)
WARN    = (251, 191, 36)
KEYBG   = (36, 40, 48)

S = 1.0
W = 560
PAD = 22
GAP = 14


def f(px):
    return ImageFont.truetype(FONT, int(px))


F_TITLE = f(22); F_H2 = f(16); F_H3 = f(13); F_BODY = f(12.5)
F_SMALL = f(11); F_KEY = f(11.5); F_BTN = f(13); F_NUM = f(10)


def wrap(draw, text, font, width):
    lines = []
    for para in text.split("\n"):
        cur = ""
        for word in para.split(" "):
            cand = word if not cur else cur + " " + word
            if draw.textlength(cand, font=font) <= width:
                cur = cand
            else:
                if cur:
                    lines.append(cur)
                cur = word
        lines.append(cur)
    return lines


def measure(draw, text, font, width):
    lines = wrap(draw, text, font, width)
    h = 0
    for ln in lines:
        b = draw.textbbox((0, 0), ln or "가", font=font)
        h += (b[3] - b[1]) + 3
    return h, lines


def text(draw, s, x, y, w, font, color, align="l", wrap_width=None):
    if wrap_width:
        _, lines = measure(draw, s, font, wrap_width)
        yy = y
        for ln in lines:
            b = draw.textbbox((0, 0), ln or "가", font=font)
            draw.text((x, yy), ln, font=font, fill=color)
            yy += (b[3] - b[1]) + 3
        return yy - y
    b = draw.textbbox((0, 0), s, font=font)
    tw = b[2] - b[0]
    th = b[3] - b[1]
    if align == "c":
        draw.text((x + (w - tw) / 2 - b[0], y + (20 - th) / 2 - b[1]), s, font=font, fill=color)
    elif align == "r":
        draw.text((x + w - tw - b[0], y + (20 - th) / 2 - b[1]), s, font=font, fill=color)
    else:
        draw.text((x - b[0], y + (20 - th) / 2 - b[1] if False else y), s, font=font, fill=color)
    return th


def main():
    # ---- first pass: measure to get the content height
    probe = Image.new("RGB", (W, 10))
    d = ImageDraw.Draw(probe)

    steps = [
        "리모컨 뒤쪽 건전지 커버를 열고, 가운데의 빨간 SYNC 버튼을 누릅니다.\n앞쪽 LED가 깜빡이면 준비가 끝난 상태입니다.",
        "위의 [리모컨 찾기 및 페어링] 버튼을 누르면 블루투스 스캔이 시작됩니다.\n(최대 3회, 약 15초 동안 리모컨을 찾습니다.)",
        "리모컨이 잡히면 PIN 인증과 HID 연결이 자동으로 끝납니다.\nPIN은 리모컨 MAC 주소 6바이트라 직접 입력할 필요가 없습니다.",
    ]
    note = ("Windows 설정의 [Bluetooth 장치 추가]로는 PIN 입력 단계에서 막힙니다. "
            "이 앱은 리모컨의 raw 6바이트 PIN을 자동으로 보내기 때문에 별도 마법사 없이 연결됩니다.")

    innerW = W - PAD * 2 - 40
    stepW = innerW - 34

    step_h = []
    for s in steps:
        h, _ = measure(d, s, F_BODY, stepW)
        step_h.append(max(h, 20))
    note_h, _ = measure(d, note, F_SMALL, innerW)

    total = 20 + 31 + 20 + 14
    total += 108 + GAP
    total += 46 + GAP
    total += 206 + GAP
    pair_h = 18 + 24 + 14 + sum(h + 12 for h in step_h) + 2 + 86 + 14 + note_h + 18
    total += pair_h + GAP
    total += 20 + 24 + 12 + 7 * 32 + 8 + 16
    total += 26 + 18 + 24
    H = int(total) + 10

    img = Image.new("RGB", (W, H), BG)
    draw = ImageDraw.Draw(img)

    def card(x, y, w, h):
        draw.rounded_rectangle([x, y, x + w, y + h], radius=16, fill=CARD, outline=BORDER)

    y = 20
    # header
    draw.text((PAD, y), "Wiimote AirMouse", font=F_TITLE, fill=TEXT)
    draw.text((PAD, y + 31), "구형 Wii 리모컨을 가속도계만으로 PC 에어마우스로", font=F_SMALL, fill=SUB)
    y += 20 + 31 + 20 + 14

    # ---- status card
    card(PAD, y, W - PAD * 2, 108)
    cx, cy = PAD + 22 + 5, y + 27
    draw.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=WARN)
    draw.text((PAD + 38, y + 18), "리모컨 찾는 중", font=F_H2, fill=TEXT)
    text(draw, "Wii 리모컨 찾는 중... 리모컨 뒤 빨간 SYNC 버튼을 누르세요 (1/3)",
         PAD + 38, y + 44, W - PAD * 2 - 38 - 90, F_SMALL, SUB, wrap_width=W - PAD * 2 - 38 - 90)
    # tilt ring
    tx = PAD + (W - PAD * 2) - 20 - 46
    draw.ellipse([tx, y + 16, tx + 46, y + 16 + 46], outline=DIM, width=1)
    # badges
    bx, by = PAD + 20, y + 108 - 30
    badge = "영점 · 보정 전"
    bw = draw.textlength(badge, font=F_SMALL) + 20
    draw.rounded_rectangle([bx, by, bx + bw, by + 22], radius=11, fill=INNER)
    draw.text((bx + 10, by + 5), badge, font=F_SMALL, fill=SUB)
    y += 108 + GAP

    # ---- buttons
    scan_w = (W - PAD * 2) * 0.60
    draw.rounded_rectangle([PAD, y, PAD + scan_w, y + 46], radius=12, fill=(44, 48, 57))
    text(draw, "리모컨 찾는 중...", PAD, y + 13, scan_w, F_BTN, (146, 154, 168), "c")
    px = PAD + scan_w + 10
    draw.rounded_rectangle([px, y, W - PAD, y + 46], radius=12, fill=INNER, outline=BORDER)
    text(draw, "일시정지", px, y + 13, W - PAD - px, F_BTN, TEXT, "c")
    y += 46 + GAP

    # ---- settings card
    card(PAD, y, W - PAD * 2, 206)
    draw.text((PAD + 20, y + 16), "감도 · 데드밴드", font=F_H3, fill=SUB)
    draw.text((PAD + 20, y + 48), "감도", font=F_BODY, fill=(206, 213, 224))
    v = "x1.0"
    draw.text((PAD + 20 + innerW - 70 + 70 - draw.textlength(v, font=F_BODY), y + 48), v, font=F_BODY, fill=ACCENT)
    draw.rounded_rectangle([PAD + 20, y + 80, W - PAD - 20, y + 86], radius=3, fill=(34, 38, 46))
    draw.rounded_rectangle([PAD + 20, y + 80, PAD + 20 + innerW * 0.44, y + 86], radius=3, fill=ACCENT)
    thumb = PAD + 20 + innerW * 0.44
    draw.ellipse([thumb - 8, y + 75, thumb + 8, y + 91], fill=(245, 247, 252))
    draw.text((PAD + 20, y + 108), "데드밴드 (손떨림 무시)", font=F_BODY, fill=(206, 213, 224))
    v2 = "8"
    draw.text((W - PAD - 20 - draw.textlength(v2, font=F_BODY), y + 108), v2, font=F_BODY, fill=ACCENT)
    draw.rounded_rectangle([PAD + 20, y + 140, W - PAD - 20, y + 146], radius=3, fill=(34, 38, 46))
    draw.rounded_rectangle([PAD + 20, y + 140, PAD + 20 + innerW * 0.08, y + 146], radius=3, fill=ACCENT)
    thumb = PAD + 20 + innerW * 0.08
    draw.ellipse([thumb - 8, y + 135, thumb + 8, y + 151], fill=(245, 247, 252))
    cxx = PAD + 20
    for label, on, cw in [("X축 반전", False, 112), ("Y축 반전", True, 112), ("포인터 링", True, 118)]:
        draw.rounded_rectangle([cxx, y + 162, cxx + cw, y + 190], radius=14,
                               fill=ACCENT_BG if on else INNER,
                               outline=(84, 108, 190) if on else BORDER)
        dot = 6
        draw.ellipse([cxx + 12, y + 169, cxx + 12 + dot * 2, y + 169 + dot * 2], fill=ACCENT if on else DIM)
        draw.text((cxx + 26, y + 168), label, font=F_SMALL, fill=ACCENT if on else SUB)
        cxx += cw + 8
    y += 206 + GAP

    # ---- pairing card
    card_top = y
    draw.text((PAD + 20, card_top + 18), "페어링 가이드", font=F_H3, fill=SUB)
    cy2 = card_top + 18 + 24 + 14
    for i, s in enumerate(steps):
        draw.ellipse([PAD + 20, cy2 + 2, PAD + 40, cy2 + 22], fill=(34, 38, 47), outline=(50, 56, 68))
        num = str(i + 1)
        draw.text((PAD + 20 + 10 - draw.textlength(num, font=F_NUM) / 2, cy2 + 6), num, font=F_NUM, fill=SUB)
        text(draw, s, PAD + 20 + 32, cy2, stepW, F_BODY, (206, 213, 224), wrap_width=stepW)
        cy2 += step_h[i] + 12

    img_box = [PAD + 20, cy2 + 2, W - PAD - 20, cy2 + 2 + 86]
    draw.rounded_rectangle(img_box, radius=12, fill=INNER, outline=BORDER)
    text(draw, "가이드 사진 자리 · assets\\sync.jpg 를 넣으면 여기에 표시됩니다",
         img_box[0] + 16, img_box[1] + 30, img_box[2] - img_box[0] - 32, F_SMALL, DIM, "c")
    cy2 += 86 + 14
    text(draw, note, PAD + 20, cy2, innerW, F_SMALL, DIM, wrap_width=innerW)
    y = card_top + pair_h + GAP

    # ---- controls card
    card(PAD, y, W - PAD * 2, 20 + 24 + 12 + 7 * 32 + 8)
    draw.text((PAD + 20, y + 18), "조작법", font=F_H3, fill=SUB)
    rows = [("B", "누르고 있는 동안 커서 이동 (리모컨 기울이기)"),
            ("Home", "지금 손 자세를 0점(기준)으로 보정"),
            ("1", "커서를 화면 정중앙으로 이동"),
            ("A", "좌클릭 (누르고 있으면 드래그)"),
            ("+", "우클릭"),
            ("↑ / ↓", "누르고 있는 동안 부드럽게 연속 스크롤"),
            ("-", "일시정지 / 재개")]
    ry = y + 54
    for i, (k, desc) in enumerate(rows):
        yy = ry + 32 * i
        draw.rounded_rectangle([PAD + 20, yy + 4, PAD + 20 + 62, yy + 28], radius=7, fill=KEYBG, outline=(52, 58, 70))
        text(draw, k, PAD + 20, yy + 8, 62, F_KEY, (214, 220, 230), "c")
        draw.text((PAD + 20 + 74, yy + 6), desc, font=F_BODY,
                  fill=(226, 232, 240) if i == 0 else (188, 197, 210))
    y += 20 + 24 + 12 + 7 * 32 + 8 + 16

    draw.text((PAD, y), "창을 닫으면 트레이에서 계속 실행됩니다. · MIT License", font=F_SMALL, fill=DIM)
    draw.text((PAD, y + 26), "프로그램 종료", font=F_SMALL, fill=DIM)

    out_dir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs")
    os.makedirs(out_dir, exist_ok=True)
    full = os.path.join(out_dir, "ui-preview-full.png")
    img.save(full)
    # a 760-tall viewport crop, as the window shows it
    img.crop((0, 0, W, min(760, H))).save(os.path.join(out_dir, "ui-preview.png"))
    print("content height", H)
    print("wrote", full)


if __name__ == "__main__":
    main()
