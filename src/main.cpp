// WiimoteAirMouse - Win32 GUI
//
// A single-window utility: pairing status, one-click pair button, live guide,
// sensitivity sliders and a tray icon. Everything is drawn with GDI+ so the app
// stays a single self-contained .exe with no runtime dependency.

#include "wiimote.h"

#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include <vector>
#include <string>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ole32.lib")

using namespace Gdiplus;

#define IDI_APP       101
#define WM_APP_TRAY   (WM_APP + 20)

#define IDB_SCAN      1
#define IDB_PAUSE     2
#define IDS_SENS      3
#define IDS_DEAD      4
#define IDC_INVX      5
#define IDC_INVY      6
#define IDL_EXIT      7
#define IDC_PTR       8

#define IDM_SHOW      40001
#define IDM_PAUSE     40002
#define IDM_EXIT      40003

// ---------------------------------------------------------------- palette

static const Color kBg        (255,  15,  17,  21);
static const Color kCard      (255,  28,  32,  39);
static const Color kInner     (255,  20,  23,  29);
static const Color kBorder    (255,  46,  52,  62);
static const Color kText      (255, 236, 239, 244);
static const Color kSub       (255, 148, 157, 172);
static const Color kDim       (255, 104, 113, 128);
static const Color kAccent    (255, 108, 140, 255);
static const Color kAccentBg  (255,  44,  56,  92);
static const Color kOk        (255,  74, 222, 128);
static const Color kWarn      (255, 251, 191,  36);
static const Color kErr       (255, 248, 113, 113);
static const Color kKeyBg     (255,  36,  40,  48);

// ---------------------------------------------------------------- state

static HINSTANCE g_inst;
static HWND      g_hwnd;
static HDC       g_measureDc;
static Graphics* g_measure;
static float     g_scale = 1.0f;
static int       g_clientW = 0, g_clientH = 0;
static float     g_scroll = 0.0f, g_contentH = 0.0f;
static WmSettings g_set;
static WmSnapshot g_snap;
static Image*    g_guide = NULL;
static std::wstring g_guideName;
static BOOL      g_trayAdded = FALSE;
static BOOL      g_trayHintShown = FALSE;
static BOOL      g_exiting = FALSE;
static int       g_hoverId = 0;
static int       g_dragId = 0;
static BOOL      g_tracking = FALSE;
static UINT_PTR  g_timer = 0;
static DWORD     g_startTick = 0;
static BOOL      g_pointerOn = TRUE;    // on-screen pointer ring

// pointer overlay (defined further down)
static void PointerHide(void);
static void PointerSync(void);
static void PointerDropSurface(void);

// ---------------------------------------------------------------- fonts

struct Fonts {
    Font* title;
    Font* h2;
    Font* h3;
    Font* body;
    Font* bodyB;
    Font* small;
    Font* key;
    Font* btn;
    Font* num;
};

static Fonts F;

static const FontFamily* Family(void)
{
    static FontFamily malgun(L"Malgun Gothic");
    if (malgun.GetLastStatus() == Ok) return &malgun;
    return FontFamily::GenericSansSerif();
}

static Font* NewFont(float px, INT style)
{
    Font* f = new Font(Family(), px, style, UnitPixel);
    if (f->GetLastStatus() != Ok) {
        delete f;
        f = new Font(FontFamily::GenericSansSerif(), px, style, UnitPixel);
    }
    return f;
}

static void FreeFont(Font* f) { if (f) delete f; }

static void BuildFonts(void)
{
    FreeFont(F.title);  FreeFont(F.h2);  FreeFont(F.h3);
    FreeFont(F.body);   FreeFont(F.bodyB); FreeFont(F.small);
    FreeFont(F.key);    FreeFont(F.btn); FreeFont(F.num);

    float s = g_scale;
    F.title = NewFont(22 * s, FontStyleBold);
    F.h2    = NewFont(16 * s, FontStyleBold);
    F.h3    = NewFont(13 * s, FontStyleBold);
    F.body  = NewFont(12.5f * s, FontStyleRegular);
    F.bodyB = NewFont(12.5f * s, FontStyleBold);
    F.small = NewFont(11 * s, FontStyleRegular);
    F.key   = NewFont(11.5f * s, FontStyleBold);
    F.btn   = NewFont(13 * s, FontStyleBold);
    F.num   = NewFont(10 * s, FontStyleBold);
}

// ---------------------------------------------------------------- layout

enum {
    HK_NONE = 0,
    HK_BTN,
    HK_SLIDER,
    HK_CHIP,
    HK_LINK
};

struct HitEntry {
    int id;
    int kind;
    RectF r;
};

static std::vector<HitEntry> g_hits;

struct Lay {
    RectF header, sub;
    RectF statusCard, setCard, pairCard, ctrlCard;
    RectF btnScan, btnPause;
    RectF sensLabel, sensValue, sensTrack, deadLabel, deadValue, deadTrack;
    RectF chipX, chipY, chipP;
    RectF statusTitle, statusDetail, tiltBox;
    RectF pairTitle, imgBox, pairNote;
    RectF ctrlTitle;
    float ctrlRowsTop;
    RectF footer, exitLink;
    float pairStepsTop;
    float noteY;
};

static Lay L;

// ---------------------------------------------------------------- small helpers

static float S(float v) { return v * g_scale; }

static void AddRound(GraphicsPath& p, const RectF& r, float rad)
{
    float d = rad * 2.0f;
    if (d > r.Width)  d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}

static void FillRound(Graphics& g, const RectF& r, float rad, const Color& c)
{
    if (r.Width <= 0 || r.Height <= 0) return;
    GraphicsPath p;
    AddRound(p, r, rad);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void StrokeRound(Graphics& g, const RectF& r, float rad, const Color& c, float w)
{
    if (r.Width <= 0 || r.Height <= 0) return;
    GraphicsPath p;
    AddRound(p, r, rad);
    Pen pen(c, w);
    g.DrawPath(&pen, &p);
}

static float MeasureW(const WCHAR* s, Font* f)
{
    RectF box(0, 0, 4000.0f, 400.0f), out;
    StringFormat sf;
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    g_measure->MeasureString(s, -1, f, box, &sf, &out);
    return out.Width;
}

static float MeasureH(const WCHAR* s, Font* f, float w)
{
    RectF box(0, 0, w, 4000.0f), out;
    StringFormat sf;
    g_measure->MeasureString(s, -1, f, box, &sf, &out);
    return out.Height;
}

enum { AL_NEAR = 0, AL_CENTER = 1, AL_FAR = 2 };

static void Txt(Graphics& g, const WCHAR* s, const RectF& r, Font* f, const Color& c,
         int align, BOOL wrap, BOOL vcenter)
{
    if (!s || !s[0]) return;
    StringFormat sf;
    sf.SetAlignment(align == AL_CENTER ? StringAlignmentCenter
                  : align == AL_FAR ? StringAlignmentFar : StringAlignmentNear);
    sf.SetLineAlignment(vcenter ? StringAlignmentCenter : StringAlignmentNear);
    if (!wrap) {
        sf.SetFormatFlags(StringFormatFlagsNoWrap);
        sf.SetTrimming(StringTrimmingEllipsisCharacter);
    }
    SolidBrush b(c);
    g.DrawString(s, -1, f, r, &sf, &b);
}

// ---------------------------------------------------------------- status text

static const WCHAR* StatusTitle(int st)
{
    switch (st) {
    case WMS_SCANNING:     return L"리모컨 찾는 중";
    case WMS_PAIRING:      return L"페어링 진행 중";
    case WMS_CONNECTING:   return L"연결 중";
    case WMS_ACTIVE:       return L"연결됨 · 에어마우스 활성";
    case WMS_PAUSED:       return L"연결됨 · 일시정지";
    case WMS_DISCONNECTED: return L"연결 끊김 · 재연결 중";
    case WMS_ERROR:        return L"확인이 필요합니다";
    default:               return L"대기 중";
    }
}

static Color StatusColor(int st)
{
    switch (st) {
    case WMS_ACTIVE:       return kOk;
    case WMS_SCANNING:
    case WMS_PAIRING:
    case WMS_CONNECTING:
    case WMS_PAUSED:
    case WMS_DISCONNECTED: return kWarn;
    case WMS_ERROR:        return kErr;
    default:               return kDim;
    }
}

// ---------------------------------------------------------------- settings file

static void IniPath(WCHAR* out, int cch)
{
    WCHAR dir[MAX_PATH] = L"";
    if (SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, dir) == S_OK) {
        wcscat_s(dir, MAX_PATH, L"\\WiimoteAirMouse");
        CreateDirectoryW(dir, NULL);
        swprintf_s(out, cch, L"%s\\settings.ini", dir);
    } else {
        wcscpy_s(out, cch, L"settings.ini");
    }
}

static void LoadSettings(void)
{
    WCHAR ini[MAX_PATH];
    IniPath(ini, MAX_PATH);

    g_set.sensitivity = GetPrivateProfileIntW(L"air", L"sensitivity", 5, ini);
    g_set.deadband    = GetPrivateProfileIntW(L"air", L"deadband", 8, ini);
    g_set.invertX     = GetPrivateProfileIntW(L"air", L"invertX", 0, ini) ? TRUE : FALSE;
    g_set.invertY     = GetPrivateProfileIntW(L"air", L"invertY", 1, ini) ? TRUE : FALSE;
    g_pointerOn       = GetPrivateProfileIntW(L"ui", L"pointer", 1, ini) ? TRUE : FALSE;

    if (g_set.sensitivity < 1)  g_set.sensitivity = 1;
    if (g_set.sensitivity > 10) g_set.sensitivity = 10;
    if (g_set.deadband < 0)     g_set.deadband = 0;
    if (g_set.deadband > 100)   g_set.deadband = 100;
}

static void SaveSettings(void)
{
    WCHAR ini[MAX_PATH], buf[32];
    IniPath(ini, MAX_PATH);

    swprintf_s(buf, 32, L"%d", g_set.sensitivity);
    WritePrivateProfileStringW(L"air", L"sensitivity", buf, ini);
    swprintf_s(buf, 32, L"%d", g_set.deadband);
    WritePrivateProfileStringW(L"air", L"deadband", buf, ini);
    WritePrivateProfileStringW(L"air", L"invertX", g_set.invertX ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"air", L"invertY", g_set.invertY ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"ui", L"pointer", g_pointerOn ? L"1" : L"0", ini);
}

static void ApplySettings(void)
{
    WmSetSettings(&g_set);
}

// ---------------------------------------------------------------- guide image

static void LoadGuideImage(void)
{
    WCHAR exe[MAX_PATH] = L"";
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    std::wstring dir(exe);
    size_t slash = dir.find_last_of(L'\\');
    if (slash != std::wstring::npos) dir = dir.substr(0, slash + 1);

    const WCHAR* names[] = {
        L"assets\\sync.jpg", L"assets\\sync.png", L"assets\\sync.jpeg",
        L"assets\\guide.jpg", L"assets\\guide.png",
        L"assets\\pair.jpg", L"assets\\pair.png"
    };

    for (int i = 0; i < (int)(sizeof(names) / sizeof(names[0])); ++i) {
        std::wstring full = dir + names[i];
        Image* img = Image::FromFile(full.c_str());
        if (img && img->GetLastStatus() == Ok) {
            g_guide = img;
            g_guideName = names[i];
            return;
        }
        delete img;
    }
}

// ---------------------------------------------------------------- layout build

static void AddHit(int id, int kind, const RectF& r)
{
    HitEntry e;
    e.id = id;
    e.kind = kind;
    e.r = r;
    g_hits.push_back(e);
}

static void BuildLayout(void)
{
    g_hits.clear();
    if (!g_measure || !F.body) return;

    const float W = (float)g_clientW;
    const float pad = S(22);
    const float cardW = W - pad * 2.0f;
    const float innerX = pad + S(20);
    const float innerW = cardW - S(40);

    float y = S(20);

    // header
    L.header = RectF(pad, y, cardW, S(30));
    L.sub    = RectF(pad, y + S(31), cardW, S(20));
    y += S(20) + S(31) + S(20) + S(14);

    // status card
    {
        float d = S(46);
        L.statusCard = RectF(pad, y, cardW, S(108));
        L.statusTitle = RectF(pad + S(38), y + S(18), cardW - S(38) - S(88), S(24));
        L.statusDetail = RectF(pad + S(38), y + S(44), cardW - S(38) - S(90), S(30));
        L.tiltBox = RectF(pad + cardW - S(20) - d, y + S(16), d, d);
    }
    y += S(108) + S(14);

    // buttons
    float btnH = S(46);
    float scanW = cardW * 0.60f;
    L.btnScan  = RectF(pad, y, scanW, btnH);
    L.btnPause = RectF(pad + scanW + S(10), y, cardW - scanW - S(10), btnH);
    y += btnH + S(14);

    // settings card
    float setH = S(206);
    L.setCard = RectF(pad, y, cardW, setH);
    L.sensLabel = RectF(innerX, y + S(48), innerW - S(70), S(20));
    L.sensValue = RectF(innerX + innerW - S(70), y + S(48), S(70), S(20));
    L.sensTrack = RectF(innerX, y + S(80), innerW, S(6));
    L.deadLabel = RectF(innerX, y + S(108), innerW - S(70), S(20));
    L.deadValue = RectF(innerX + innerW - S(70), y + S(108), S(70), S(20));
    L.deadTrack = RectF(innerX, y + S(140), innerW, S(6));
    L.chipX = RectF(innerX, y + S(162), S(112), S(28));
    L.chipY = RectF(innerX + S(112) + S(8), y + S(162), S(112), S(28));
    L.chipP = RectF(innerX + S(240), y + S(162), S(118), S(28));

    AddHit(IDS_SENS, HK_SLIDER, RectF(innerX, y + S(66), innerW, S(32)));
    AddHit(IDS_DEAD, HK_SLIDER, RectF(innerX, y + S(126), innerW, S(32)));
    AddHit(IDC_INVX, HK_CHIP, L.chipX);
    AddHit(IDC_INVY, HK_CHIP, L.chipY);
    AddHit(IDC_PTR,  HK_CHIP, L.chipP);
    y += setH + S(14);

    // pairing card
    float stepW = innerW - S(34);
    const WCHAR* steps[3] = {
        L"리모컨 뒤쪽 건전지 커버를 열고, 가운데의 빨간 SYNC 버튼을 누릅니다.\n앞쪽 LED가 깜빡이면 준비가 끝난 상태입니다.",
        L"위의 [리모컨 찾기 및 페어링] 버튼을 누르면 블루투스 스캔이 시작됩니다.\n(최대 3회, 약 15초 동안 리모컨을 찾습니다.)",
        L"리모컨이 잡히면 PIN 인증과 HID 연결이 자동으로 끝납니다.\nPIN은 리모컨 MAC 주소 6바이트라 직접 입력할 필요가 없습니다."
    };

    float cardTop = y;
    float cy = y + S(18) + S(24) + S(14);   // title + gap
    L.pairStepsTop = cy;

    float stepHeights[3];
    float totalSteps = 0;
    for (int i = 0; i < 3; ++i) {
        float h = MeasureH(steps[i], F.body, stepW);
        if (h < S(20)) h = S(20);
        stepHeights[i] = h;
        totalSteps += h + S(12);
    }

    cy += totalSteps;

    float imgH = g_guide ? S(200) : S(86);
    L.imgBox = RectF(innerX, cy + S(2), innerW, imgH);
    cy += imgH + S(14);

    const WCHAR* note =
        L"Windows 설정의 [Bluetooth 장치 추가]로는 PIN 입력 단계에서 막힙니다. "
        L"이 앱은 리모컨의 raw 6바이트 PIN을 자동으로 보내기 때문에 별도 마법사 없이 연결됩니다.";
    L.pairNote = RectF(innerX, cy, innerW, MeasureH(note, F.small, innerW));
    cy += L.pairNote.Height + S(18);

    L.pairTitle = RectF(innerX, cardTop + S(18), innerW, S(24));
    L.pairCard = RectF(pad, cardTop, cardW, cy - cardTop);
    L.noteY = L.pairNote.Y;
    y = cardTop + L.pairCard.Height + S(14);

    // controls card
    const int rows = 7;
    L.ctrlCard = RectF(pad, y, cardW, S(20) + S(24) + S(12) + rows * S(32) + S(8));
    L.ctrlTitle = RectF(innerX, y + S(18), innerW, S(24));
    L.ctrlRowsTop = y + S(18) + S(24) + S(12);
    y += L.ctrlCard.Height + S(16);

    // footer
    L.footer = RectF(pad, y, cardW, S(18));
    L.exitLink = RectF(pad, y + S(26), S(100), S(18));
    y += S(26) + S(18) + S(24);

    g_contentH = y;

    AddHit(IDB_SCAN, HK_BTN, L.btnScan);
    AddHit(IDB_PAUSE, HK_BTN, L.btnPause);
    AddHit(IDL_EXIT, HK_LINK, L.exitLink);

    (void)stepHeights;

    float maxScroll = g_contentH - (float)g_clientH;
    if (maxScroll < 0) maxScroll = 0;
    if (g_scroll > maxScroll) g_scroll = maxScroll;
    if (g_scroll < 0) g_scroll = 0;
}

// ---------------------------------------------------------------- drawing

static void DrawCard(Graphics& g, const RectF& r)
{
    FillRound(g, r, S(16), kCard);
    StrokeRound(g, r, S(16), kBorder, 1.0f);
}

static void DrawTitleRow(Graphics& g, const WCHAR* text, const RectF& r)
{
    Txt(g, text, r, F.h3, kSub, AL_NEAR, FALSE, TRUE);
}

static void DrawChip(Graphics& g, const RectF& r, const WCHAR* label, BOOL on, BOOL hover)
{
    Color bg = on ? kAccentBg : kInner;
    if (hover) bg = on ? Color(255, 56, 70, 112) : Color(255, 28, 32, 39);
    FillRound(g, r, S(14), bg);
    StrokeRound(g, r, S(14), on ? Color(255, 84, 108, 190) : kBorder, 1.0f);

    Color tc = on ? kAccent : kSub;
    float pad = S(12);
    RectF dot(r.X + pad, r.Y + r.Height / 2 - S(3), S(6), S(6));
    SolidBrush db(on ? kAccent : kDim);
    g.FillEllipse(&db, dot);

    RectF tr(r.X + pad + S(12), r.Y, r.Width - pad * 2 - S(12), r.Height);
    Txt(g, label, tr, F.small, tc, AL_NEAR, FALSE, TRUE);
}

static void DrawButton(Graphics& g, const RectF& r, const WCHAR* label, BOOL primary,
                       BOOL hover, BOOL down, BOOL disabled)
{
    Color bg;
    if (disabled)          bg = Color(255, 44, 48, 57);
    else if (primary)      bg = down ? Color(255, 86, 116, 230)
                                      : (hover ? Color(255, 122, 152, 255) : kAccent);
    else                   bg = down ? Color(255, 30, 34, 42)
                                      : (hover ? Color(255, 40, 45, 55) : kInner);

    FillRound(g, r, S(12), bg);
    if (!primary) StrokeRound(g, r, S(12), kBorder, 1.0f);

    Color tc = disabled ? Color(255, 146, 154, 168) : (primary ? Color(255, 12, 16, 28) : kText);
    Txt(g, label, r, F.btn, tc, AL_CENTER, FALSE, TRUE);
}

static void DrawSlider(Graphics& g, const RectF& track, int value, int vmin, int vmax,
                       const WCHAR* valueText)
{
    (void)valueText;

    float t = (vmax > vmin) ? (float)(value - vmin) / (float)(vmax - vmin) : 0.0f;
    if (t < 0) t = 0;
    if (t > 1) t = 1;

    RectF bg(track.X, track.Y, track.Width, track.Height);
    FillRound(g, bg, track.Height / 2, Color(255, 34, 38, 46));

    float fillW = track.Width * t;
    if (fillW > S(8)) {
        RectF fill(track.X, track.Y, fillW, track.Height);
        FillRound(g, fill, track.Height / 2, kAccent);
    }

    float cx = track.X + fillW;
    float cy = track.Y + track.Height / 2;
    float rad = S(8);
    SolidBrush sb(Color(255, 245, 247, 252));
    g.FillEllipse(&sb, cx - rad, cy - rad, rad * 2, rad * 2);
}

static void DrawTiltDot(Graphics& g, const RectF& box, int ax, int ay, BOOL live)
{
    Color ring = live ? kOk : kDim;
    Pen pen(ring, 1.2f);
    SolidBrush dotc(live ? kOk : kDim);

    if (!live) {
        // small hollow circle when there is nothing to show
        RectF c(box.X, box.Y, box.Width, box.Height);
        g.DrawEllipse(&pen, c);
        return;
    }

    RectF c(box.X, box.Y, box.Width, box.Height);
    g.DrawEllipse(&pen, c);

    float dx = ((float)ax - 512.0f) / 512.0f;
    float dy = ((float)ay - 512.0f) / 512.0f;
    if (dx >  1.0f) dx =  1.0f;
    if (dx < -1.0f) dx = -1.0f;
    if (dy >  1.0f) dy =  1.0f;
    if (dy < -1.0f) dy = -1.0f;

    float r = box.Width / 2;
    float px = box.X + r + dx * (r - S(3));
    float py = box.Y + r + dy * (r - S(3));
    float dr = S(2.6f);
    g.FillEllipse(&dotc, px - dr, py - dr, dr * 2, dr * 2);
}

static void DrawStep(Graphics& g, float y, int index, const WCHAR* text, float x, float w, float h)
{
    float d = S(20);
    RectF circle(x, y + S(2), d, d);
    SolidBrush sb(Color(255, 34, 38, 47));
    g.FillEllipse(&sb, circle);
    StrokeRound(g, RectF(x, y + S(2), d, d), d / 2, Color(255, 50, 56, 68), 1.0f);

    WCHAR num[8];
    swprintf_s(num, 8, L"%d", index + 1);
    Txt(g, num, circle, F.num, kSub, AL_CENTER, FALSE, TRUE);

    RectF tr(x + d + S(12), y, w, h);
    Txt(g, text, tr, F.body, Color(255, 206, 213, 224), AL_NEAR, TRUE, FALSE);
}

static void DrawGuideImage(Graphics& g)
{
    RectF box = L.imgBox;
    float rad = S(12);

    if (!g_guide) {
        FillRound(g, box, rad, kInner);
        StrokeRound(g, box, rad, kBorder, 1.0f);
        Txt(g, L"가이드 사진 자리 · assets\\sync.jpg 를 넣으면 여기에 표시됩니다",
            RectF(box.X + S(16), box.Y, box.Width - S(32), box.Height),
            F.small, kDim, AL_CENTER, TRUE, TRUE);
        return;
    }

    GraphicsPath clip;
    AddRound(clip, box, rad);
    g.SetClip(&clip);

    float iw = (float)g_guide->GetWidth();
    float ih = (float)g_guide->GetHeight();
    if (iw > 0 && ih > 0) {
        float sc = box.Width / iw;
        if (ih * sc > box.Height) sc = box.Height / ih;
        float w = iw * sc, h = ih * sc;
        RectF dst(box.X + (box.Width - w) / 2, box.Y + (box.Height - h) / 2, w, h);
        g.DrawImage(g_guide, dst);
    }
    g.ResetClip();
    StrokeRound(g, box, rad, kBorder, 1.0f);
}

static void DrawUI(Graphics& g)
{
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);

    RectF full(0, 0, (float)g_clientW, (float)g_clientH);
    SolidBrush bg(kBg);
    g.FillRectangle(&bg, full);

    g.TranslateTransform(0.0f, -g_scroll);
    g.SetClip(RectF(0, g_scroll, (float)g_clientW, (float)g_clientH));

    // ---- header
    Txt(g, L"Wiimote AirMouse", L.header, F.title, kText, AL_NEAR, FALSE, TRUE);
    Txt(g, L"구형 Wii 리모컨을 가속도계만으로 PC 에어마우스로", L.sub, F.small, kSub, AL_NEAR, FALSE, TRUE);

    // ---- status card
    DrawCard(g, L.statusCard);

    int st = g_snap.status;
    Color sc = StatusColor(st);

    // pulsing dot while scanning / pairing
    float dotR = S(5);
    float cx = L.statusCard.X + S(22) + dotR;
    float cy = L.statusCard.Y + S(27);
    float alpha = 1.0f;
    if (st == WMS_SCANNING || st == WMS_PAIRING || st == WMS_CONNECTING) {
        float phase = (float)((GetTickCount() - g_startTick) % 1000) / 1000.0f;
        alpha = 0.45f + 0.55f * (0.5f + 0.5f * (float)cos(phase * 6.28318f));
    }
    SolidBrush dot(sc);
    {
        Color glow(sc.GetR(), sc.GetG(), sc.GetB(), (BYTE)(60 * alpha));
        SolidBrush halo(glow);
        float hr = dotR * 2.4f;
        g.FillEllipse(&halo, cx - hr, cy - hr, hr * 2, hr * 2);
    }
    dot.SetColor(Color((BYTE)(255 * alpha), sc.GetR(), sc.GetG(), sc.GetB()));
    g.FillEllipse(&dot, cx - dotR, cy - dotR, dotR * 2, dotR * 2);

    Txt(g, StatusTitle(st), L.statusTitle, F.h2, kText, AL_NEAR, FALSE, TRUE);
    Txt(g, g_snap.detail, L.statusDetail, F.small, kSub, AL_NEAR, TRUE, FALSE);

    // badge: calibration
    {
        WCHAR badge[64];
        if (g_snap.calibrated)
            lstrcpynW(badge, L"영점 · Home 보정됨", 64);
        else
            lstrcpynW(badge, L"영점 · 보정 전", 64);

        float by = L.statusCard.GetBottom() - S(30);
        float bw = MeasureW(badge, F.small) + S(20);
        RectF br(L.statusCard.X + S(20), by, bw, S(22));
        FillRound(g, br, S(11), g_snap.calibrated ? Color(255, 26, 48, 34) : kInner);
        Txt(g, badge, br, F.small, g_snap.calibrated ? kOk : kSub, AL_CENTER, FALSE, TRUE);
    }
    // badge: device
    if (g_snap.device[0]) {
        float by = L.statusCard.GetBottom() - S(30);
        float prevW = MeasureW(g_snap.calibrated ? L"영점 · Home 보정됨" : L"영점 · 보정 전", F.small) + S(20);
        float bx = L.statusCard.X + S(20) + prevW + S(8);
        float bw = MeasureW(g_snap.device, F.small) + S(20);
        float maxW = L.tiltBox.X - S(14) - bx;
        if (maxW < S(60)) maxW = S(60);
        if (bw > maxW) bw = maxW;
        RectF br(bx, by, bw, S(22));
        FillRound(g, br, S(11), kInner);
        Txt(g, g_snap.device, RectF(br.X + S(10), br.Y, br.Width - S(20), br.Height),
            F.small, kSub, AL_NEAR, FALSE, TRUE);
    }

    // tilt indicator (right side of the card)
    {
        BOOL live = (st == WMS_ACTIVE || st == WMS_PAUSED) && g_snap.reports > 0;
        DrawTiltDot(g, L.tiltBox, g_snap.accelX, g_snap.accelY, live);
    }

    // ---- buttons
    BOOL hoverScan = (g_hoverId == IDB_SCAN);
    BOOL hoverPause = (g_hoverId == IDB_PAUSE);
    BOOL scanning = (st == WMS_SCANNING || st == WMS_PAIRING || st == WMS_CONNECTING);
    BOOL paused = g_snap.paused ? TRUE : FALSE;

    DrawButton(g, L.btnScan, scanning ? L"리모컨 찾는 중..." : L"리모컨 찾기 및 페어링",
               TRUE, hoverScan, FALSE, scanning);
    DrawButton(g, L.btnPause, paused ? L"재개" : L"일시정지",
               FALSE, hoverPause, FALSE, FALSE);

    // ---- settings card
    DrawCard(g, L.setCard);
    DrawTitleRow(g, L"감도 · 데드밴드", RectF(L.setCard.X + S(20), L.setCard.Y + S(16), L.setCard.Width - S(40), S(22)));

    {
        WCHAR v[32];
        swprintf_s(v, 32, L"x%.1f", (float)g_set.sensitivity / 5.0f);
        Txt(g, L"감도", L.sensLabel, F.body, Color(255, 206, 213, 224), AL_NEAR, FALSE, TRUE);
        Txt(g, v, L.sensValue, F.bodyB, kAccent, AL_FAR, FALSE, TRUE);
        DrawSlider(g, L.sensTrack, g_set.sensitivity, 1, 10, v);

        swprintf_s(v, 32, L"%d", g_set.deadband);
        Txt(g, L"데드밴드 (손떨림 무시)", L.deadLabel, F.body, Color(255, 206, 213, 224), AL_NEAR, FALSE, TRUE);
        Txt(g, v, L.deadValue, F.bodyB, kAccent, AL_FAR, FALSE, TRUE);
        DrawSlider(g, L.deadTrack, g_set.deadband, 0, 100, v);
    }

    DrawChip(g, L.chipX, L"X축 반전", g_set.invertX, g_hoverId == IDC_INVX);
    DrawChip(g, L.chipY, L"Y축 반전", g_set.invertY, g_hoverId == IDC_INVY);
    DrawChip(g, L.chipP, L"포인터 링", g_pointerOn, g_hoverId == IDC_PTR);

    // ---- pairing card
    DrawCard(g, L.pairCard);
    DrawTitleRow(g, L"페어링 가이드", L.pairTitle);

    {
        const WCHAR* steps[3] = {
            L"리모컨 뒤쪽 건전지 커버를 열고, 가운데의 빨간 SYNC 버튼을 누릅니다.\n앞쪽 LED가 깜빡이면 준비가 끝난 상태입니다.",
            L"위의 [리모컨 찾기 및 페어링] 버튼을 누르면 블루투스 스캔이 시작됩니다.\n(최대 3회, 약 15초 동안 리모컨을 찾습니다.)",
            L"리모컨이 잡히면 PIN 인증과 HID 연결이 자동으로 끝납니다.\nPIN은 리모컨 MAC 주소 6바이트라 직접 입력할 필요가 없습니다."
        };
        float x = L.pairCard.X + S(20);
        float w = L.pairCard.Width - S(40) - S(34);
        float y = L.pairStepsTop;
        for (int i = 0; i < 3; ++i) {
            float h = MeasureH(steps[i], F.body, w);
            if (h < S(20)) h = S(20);
            DrawStep(g, y, i, steps[i], x, w, h);
            y += h + S(12);
        }
    }

    DrawGuideImage(g);
    {
        const WCHAR* note =
            L"Windows 설정의 [Bluetooth 장치 추가]로는 PIN 입력 단계에서 막힙니다. "
            L"이 앱은 리모컨의 raw 6바이트 PIN을 자동으로 보내기 때문에 별도 마법사 없이 연결됩니다.";
        Txt(g, note, L.pairNote, F.small, kDim, AL_NEAR, TRUE, FALSE);
    }

    // ---- controls card
    DrawCard(g, L.ctrlCard);
    DrawTitleRow(g, L"조작법", L.ctrlTitle);

    {
        struct Row { const WCHAR* key; const WCHAR* desc; };
        const Row rows[] = {
            { L"B",       L"누르고 있는 동안 커서 이동 (리모컨 기울이기)" },
            { L"Home",    L"지금 손 자세를 0점(기준)으로 보정" },
            { L"1",       L"커서를 화면 정중앙으로 이동" },
            { L"A",       L"좌클릭 (누르고 있으면 드래그)" },
            { L"+",       L"우클릭" },
            { L"↑ / ↓",   L"누르고 있는 동안 부드럽게 연속 스크롤" },
            { L"-",       L"일시정지 / 재개" }
        };
        const int n = (int)(sizeof(rows) / sizeof(rows[0]));

        float x = L.ctrlCard.X + S(20);
        float rowH = S(32);
        float keyW = S(62);

        for (int i = 0; i < n; ++i) {
            float y = L.ctrlRowsTop + rowH * i;

            RectF keyR(x, y + S(4), keyW, S(24));
            FillRound(g, keyR, S(7), kKeyBg);
            StrokeRound(g, keyR, S(7), Color(255, 52, 58, 70), 1.0f);
            Txt(g, rows[i].key, keyR, F.key, Color(255, 214, 220, 230), AL_CENTER, FALSE, TRUE);

            RectF desc(x + keyW + S(12), y, L.ctrlCard.Width - S(40) - keyW - S(12), S(32));
            Txt(g, rows[i].desc, desc, F.body, i == 0 ? Color(255, 226, 232, 240) : Color(255, 188, 197, 210),
                AL_NEAR, FALSE, TRUE);
        }
    }

    // ---- footer
    Txt(g, L"창을 닫으면 트레이에서 계속 실행됩니다. · MIT License", L.footer, F.small, kDim, AL_NEAR, FALSE, TRUE);
    Txt(g, L"프로그램 종료", L.exitLink, F.small, g_hoverId == IDL_EXIT ? kErr : kDim, AL_NEAR, FALSE, TRUE);

    g.ResetClip();
    g.ResetTransform();

    // ---- scroll indicator
    if (g_contentH > g_clientH) {
        float trackH = (float)g_clientH - S(16);
        float thumbH = trackH * ((float)g_clientH / g_contentH);
        if (thumbH < S(28)) thumbH = S(28);
        float maxScroll = g_contentH - (float)g_clientH;
        float t = maxScroll > 0 ? g_scroll / maxScroll : 0.0f;
        float top = S(8) + (trackH - thumbH) * t;
        RectF thumb((float)g_clientW - S(8), top, S(4), thumbH);
        FillRound(g, thumb, S(2), Color(255, 60, 66, 78));
    }
}

// ---------------------------------------------------------------- window buffer

static void PaintWindow(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    if (!hdc) return;

    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    if (w > 0 && h > 0) {
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ old = SelectObject(mem, bmp);

        {
            Graphics g(mem);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAlias);
            SolidBrush bg(kBg);
            g.FillRectangle(&bg, RectF(0, 0, (float)w, (float)h));
            DrawUI(g);
        }

        BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
    }

    EndPaint(hwnd, &ps);
}

// ---------------------------------------------------------------- tray

static HICON AppIcon(void)
{
    HICON ic = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    if (!ic) ic = LoadIconW(g_inst, MAKEINTRESOURCEW(IDI_APP));
    if (!ic) {
        // No resource (e.g. a build without the .rc step): use app.ico next to the exe.
        WCHAR exe[MAX_PATH] = L"";
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        std::wstring path(exe);
        size_t slash = path.find_last_of(L'\\');
        if (slash != std::wstring::npos) path = path.substr(0, slash + 1);
        path += L"app.ico";
        ic = (HICON)LoadImageW(NULL, path.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
    }
    if (!ic) ic = LoadIconW(NULL, IDI_APPLICATION);
    return ic;
}

static void TrayAdd(void)
{
    if (g_trayAdded) return;
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = AppIcon();
    lstrcpynW(nid.szTip, L"Wiimote AirMouse", 128);
    if (Shell_NotifyIconW(NIM_ADD, &nid)) g_trayAdded = TRUE;
}

static void TrayRemove(void)
{
    if (!g_trayAdded) return;
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_trayAdded = FALSE;
}

static void TrayBalloon(const WCHAR* title, const WCHAR* text)
{
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    lstrcpynW(nid.szInfoTitle, title, 64);
    lstrcpynW(nid.szInfo, text, 256);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

// ---------------------------------------------------------------- actions

static void RefreshSnapshot(void)
{
    WmSnapshot s;
    if (WmSnapshotNow(&s)) {
        g_snap = s;
    }
}

static void DoExit(HWND hwnd)
{
    if (g_exiting) return;
    g_exiting = TRUE;
    if (g_timer) { KillTimer(hwnd, (UINT_PTR)1); g_timer = 0; }
    PointerHide();
    WmStop();
    TrayRemove();
    DestroyWindow(hwnd);
}

static void TogglePause(void)
{
    WmSetPaused(WmIsPaused() ? FALSE : TRUE);
    RefreshSnapshot();
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void ShowFromTray(void)
{
    ShowWindow(g_hwnd, SW_SHOW);
    ShowWindow(g_hwnd, SW_RESTORE);
    SetForegroundWindow(g_hwnd);
}

static int SliderValueFromX(const RectF& track, float x, int vmin, int vmax, int step)
{
    float t = (track.Width > 0) ? (x - track.X) / track.Width : 0.0f;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    int v = vmin + (int)(t * (float)(vmax - vmin) + 0.5f);
    if (step > 1) v = vmin + ((v - vmin + step / 2) / step) * step;
    if (v < vmin) v = vmin;
    if (v > vmax) v = vmax;
    return v;
}

static void ApplySliderDrag(int id, float mx)
{
    if (id == IDS_SENS) {
        g_set.sensitivity = SliderValueFromX(L.sensTrack, mx, 1, 10, 1);
    } else if (id == IDS_DEAD) {
        g_set.deadband = SliderValueFromX(L.deadTrack, mx, 0, 100, 1);
    }
    ApplySettings();
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static int HitTest(float sx, float sy)
{
    float cy = sy + g_scroll;
    for (int i = (int)g_hits.size() - 1; i >= 0; --i) {
        const RectF& r = g_hits[i].r;
        if (sx >= r.X && sx <= r.X + r.Width && cy >= r.Y && cy <= r.Y + r.Height)
            return g_hits[i].id;
    }
    return 0;
}

static void UpdateHover(float sx, float sy)
{
    int id = HitTest(sx, sy);
    if (id != g_hoverId) {
        g_hoverId = id;
        InvalidateRect(g_hwnd, NULL, FALSE);
    }
    if (!g_tracking) {
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = g_hwnd;
        tme.dwHoverTime = 0;
        TrackMouseEvent(&tme);
        g_tracking = TRUE;
    }
}

// ---------------------------------------------------------------- pointer overlay
//
// A small click-through, non-activating, topmost layered window that draws a
// translucent blue pointer ring around the cursor while B is held, so the user
// can see where the air mouse is aiming. It never takes focus or input.

#define WMP_CLASSNAME L"WiimoteAirMousePointer"
#define WMP_TIMER     2
#define WMP_DESIGN    56          // window size at 96 dpi, in px

static HWND    g_ptrWnd    = NULL;
static HBITMAP g_ptrDib    = NULL;
static HDC     g_ptrMemDc  = NULL;
static void*   g_ptrBits   = NULL;
static int     g_ptrPx     = 0;       // built surface size, device px
static BOOL    g_ptrShown  = FALSE;
static BOOL    g_ptrTicking = FALSE;

static void PointerDropSurface(void)
{
    if (g_ptrMemDc) { DeleteDC(g_ptrMemDc); g_ptrMemDc = NULL; }
    if (g_ptrDib)   { DeleteObject(g_ptrDib); g_ptrDib = NULL; }
    g_ptrBits = NULL;
    g_ptrPx = 0;
}

static LRESULT CALLBACK PointerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCHITTEST)     return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static BOOL PointerEnsureWindow(void)
{
    if (g_ptrWnd) return TRUE;

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = 0;
    wc.lpfnWndProc = PointerProc;
    wc.hInstance = g_inst;
    wc.hCursor = NULL;
    wc.lpszClassName = WMP_CLASSNAME;
    RegisterClassExW(&wc);           // ERROR_CLASS_ALREADY_EXISTS is fine

    g_ptrWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        WMP_CLASSNAME, L"", WS_POPUP,
        0, 0, WMP_DESIGN, WMP_DESIGN, NULL, NULL, g_inst, NULL);
    return g_ptrWnd != NULL;
}

// Paint the ring into a premultiplied 32bpp DIB section, which is what
// UpdateLayeredWindow(ULW_ALPHA) expects.
static BOOL PointerBuildSurface(int size)
{
    PointerDropSurface();

    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;      // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    HBITMAP dib = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dib || !bits) { if (dib) DeleteObject(dib); return FALSE; }

    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) { DeleteObject(dib); return FALSE; }
    HGDIOBJ old = SelectObject(dc, dib);

    {
        Bitmap bmp(size, size, size * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.Clear(Color(0, 0, 0, 0));
        g.SetCompositingMode(CompositingModeSourceOver);

        const float cx = size / 2.0f;
        const float cy = size / 2.0f;
        const float u  = (float)size / (float)WMP_DESIGN;   // 56px reference

        // soft outer halo
        for (int i = 0; i < 4; ++i) {
            float r = 18.0f * u + (float)(4 - i) * 2.0f * u;
            BYTE a = (BYTE)(16 + i * 12);
            Pen pen(Color(a, 118, 200, 255), 2.0f * u);
            g.DrawEllipse(&pen, cx - r, cy - r, r * 2, r * 2);
        }
        // main ring
        {
            float r = 18.0f * u;
            Pen pen(Color(205, 130, 200, 255), 2.4f * u);
            g.DrawEllipse(&pen, cx - r, cy - r, r * 2, r * 2);
        }
        // four ticks
        {
            Pen pen(Color(150, 155, 212, 255), 1.6f * u);
            float r0 = 21.5f * u, r1 = 25.0f * u;
            g.DrawLine(&pen, cx, cy - r1, cx, cy - r0);
            g.DrawLine(&pen, cx, cy + r0, cx, cy + r1);
            g.DrawLine(&pen, cx - r1, cy, cx - r0, cy);
            g.DrawLine(&pen, cx + r0, cy, cx + r1, cy);
        }
        // centre dot
        {
            float r = 2.6f * u;
            SolidBrush dot(Color(240, 226, 240, 255));
            g.FillEllipse(&dot, cx - r, cy - r, r * 2, r * 2);
        }
    }

    SelectObject(dc, old);
    g_ptrDib   = dib;
    g_ptrMemDc = dc;
    g_ptrBits  = bits;
    g_ptrPx    = size;
    return TRUE;
}

static void PointerHide(void)
{
    if (g_ptrShown && g_ptrWnd) {
        ShowWindow(g_ptrWnd, SW_HIDE);
        g_ptrShown = FALSE;
    }
    if (g_ptrTicking && g_hwnd) {
        KillTimer(g_hwnd, (UINT_PTR)WMP_TIMER);
        g_ptrTicking = FALSE;
    }
}

static void PointerPlace(void)
{
    if (!g_ptrWnd || !g_ptrMemDc || g_ptrPx <= 0) return;

    POINT cur;
    if (!GetCursorPos(&cur)) return;

    POINT src = { 0, 0 };
    SIZE  sz  = { g_ptrPx, g_ptrPx };
    POINT dst = { cur.x - g_ptrPx / 2, cur.y - g_ptrPx / 2 };

    BLENDFUNCTION bf;
    bf.BlendOp = AC_SRC_OVER;
    bf.BlendFlags = 0;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(g_ptrWnd, NULL, &dst, &sz, g_ptrMemDc, &src, 0, &bf, ULW_ALPHA);
}

static void PointerTick(void)
{
    int size = (int)(S((float)WMP_DESIGN) + 0.5f);
    if (size < 24) size = 24;
    if (size != g_ptrPx && !PointerBuildSurface(size)) { PointerHide(); return; }
    if (!PointerEnsureWindow()) { PointerHide(); return; }

    PointerPlace();
    if (!g_ptrShown) {
        ShowWindow(g_ptrWnd, SW_SHOWNOACTIVATE);
        g_ptrShown = TRUE;
    }
}

// Called by the UI whenever the snapshot changes: show the ring only while B is
// held on a live connection with the option on, and follow it with a fast timer.
static void PointerSync(void)
{
    BOOL want = g_pointerOn && g_snap.pointer && g_snap.status == WMS_ACTIVE;
    if (!want) { PointerHide(); return; }

    if (!g_ptrTicking && g_hwnd) {
        g_ptrTicking = (SetTimer(g_hwnd, (UINT_PTR)WMP_TIMER, 16, NULL) != 0);
    }
    PointerTick();
}

// ---------------------------------------------------------------- window proc

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        return 0;

    case WM_SIZE:
        g_clientW = LOWORD(lp);
        g_clientH = HIWORD(lp);
        BuildLayout();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_PAINT:
        PaintWindow(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_APP_ENGINE:
        RefreshSnapshot();
        PointerSync();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_TIMER:
        if (wp == WMP_TIMER) {
            PointerTick();
            return 0;
        }
        if (wp == 1) {
            RefreshSnapshot();
            PointerSync();
            int st = g_snap.status;
            if (st == WMS_SCANNING || st == WMS_PAIRING || st == WMS_CONNECTING ||
                st == WMS_ACTIVE || st == WMS_PAUSED) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        return 0;

    case WM_MOUSEMOVE:
        {
            float x = (float)GET_X_LPARAM(lp);
            float y = (float)GET_Y_LPARAM(lp);
            if (g_dragId) ApplySliderDrag(g_dragId, x);
            else UpdateHover(x, y);
        }
        return 0;

    case WM_MOUSELEAVE:
        g_tracking = FALSE;
        if (g_hoverId) { g_hoverId = 0; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hwnd, &p);
            int id = HitTest((float)p.x, (float)p.y);
            if (id) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
        }
        break;

    case WM_LBUTTONDOWN:
        {
            float x = (float)GET_X_LPARAM(lp);
            float y = (float)GET_Y_LPARAM(lp);
            int id = HitTest(x, y);
            if (id == IDS_SENS || id == IDS_DEAD) {
                g_dragId = id;
                SetCapture(hwnd);
                ApplySliderDrag(id, x);
                return 0;
            }
            if (id == IDB_SCAN) {
                WmScanNow();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDB_PAUSE) {
                TogglePause();
                return 0;
            }
            if (id == IDC_INVX) {
                g_set.invertX = g_set.invertX ? FALSE : TRUE;
                ApplySettings(); SaveSettings();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDC_INVY) {
                g_set.invertY = g_set.invertY ? FALSE : TRUE;
                ApplySettings(); SaveSettings();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDC_PTR) {
                g_pointerOn = g_pointerOn ? FALSE : TRUE;
                SaveSettings();
                if (g_pointerOn) PointerSync(); else PointerHide();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDL_EXIT) {
                DoExit(hwnd);
                return 0;
            }
        }
        break;

    case WM_LBUTTONUP:
        if (g_dragId) {
            g_dragId = 0;
            ReleaseCapture();
            SaveSettings();
            return 0;
        }
        break;

    case WM_MOUSEWHEEL:
        {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            float maxScroll = g_contentH - (float)g_clientH;
            if (maxScroll < 0) maxScroll = 0;
            g_scroll -= (float)delta / (float)WHEEL_DELTA * S(64);
            if (g_scroll < 0) g_scroll = 0;
            if (g_scroll > maxScroll) g_scroll = maxScroll;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_APP_TRAY:
        if (LOWORD(lp) == WM_LBUTTONDBLCLK) {
            ShowFromTray();
        } else if (LOWORD(lp) == WM_RBUTTONUP) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, IDM_SHOW, L"열기");
            AppendMenuW(menu, MF_STRING, IDM_PAUSE, WmIsPaused() ? L"재개" : L"일시정지");
            AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(menu, MF_STRING, IDM_EXIT, L"종료");
            POINT p;
            GetCursorPos(&p);
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, hwnd, NULL);
            DestroyMenu(menu);
            PostMessageW(hwnd, WM_NULL, 0, 0);
            if (cmd == IDM_SHOW)  ShowFromTray();
            if (cmd == IDM_PAUSE) TogglePause();
            if (cmd == IDM_EXIT)  DoExit(hwnd);
        }
        return 0;

    case WM_CLOSE:
        if (!g_exiting) {
            if (!g_trayAdded) {          // no tray icon -> closing would strand the app
                DoExit(hwnd);
                return 0;
            }
            ShowWindow(hwnd, SW_HIDE);
            if (!g_trayHintShown) {
                g_trayHintShown = TRUE;
                TrayBalloon(L"Wiimote AirMouse", L"트레이에서 계속 실행 중입니다. 종료하려면 트레이 아이콘을 마우스 오른쪽 버튼으로 누르세요.");
            }
        }
        return 0;

    case WM_DESTROY:
        PointerHide();
        if (g_ptrWnd) { DestroyWindow(g_ptrWnd); g_ptrWnd = NULL; }
        PointerDropSurface();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------- dpi

typedef BOOL (WINAPI *FnSetDpiCtx)(HANDLE);
typedef BOOL (WINAPI *FnSetDpiAware)(void);
typedef UINT (WINAPI *FnGetDpiForWindow)(HWND);

static void EnableDpiAwareness(void)
{
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) return;
    FnSetDpiCtx ctx = (FnSetDpiCtx)(void*)GetProcAddress(u, "SetProcessDpiAwarenessContext");
    if (ctx) {
        if (ctx((HANDLE)(LONG_PTR)-4)) return;   // PER_MONITOR_AWARE_V2
        if (ctx((HANDLE)(LONG_PTR)-3)) return;   // PER_MONITOR_AWARE
    }
    FnSetDpiAware aware = (FnSetDpiAware)(void*)GetProcAddress(u, "SetProcessDPIAware");
    if (aware) aware();
}

static UINT DpiOfWindow(HWND hwnd)
{
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (u && hwnd) {
        FnGetDpiForWindow f = (FnGetDpiForWindow)(void*)GetProcAddress(u, "GetDpiForWindow");
        if (f) {
            UINT d = f(hwnd);
            if (d) return d;
        }
    }
    HDC dc = GetDC(NULL);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(NULL, dc);
    return (dpi > 0) ? (UINT)dpi : 96;
}

// ---------------------------------------------------------------- entry point

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmd, int show)
{
    (void)hPrev; (void)cmd;

    EnableDpiAwareness();

    HANDLE once = CreateMutexW(NULL, TRUE, L"WiimoteAirMouse_SingleInstance");
    if (once && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(NULL, L"Wiimote AirMouse가 이미 실행 중입니다. 트레이 아이콘을 확인해 주세요.",
                    L"Wiimote AirMouse", MB_OK | MB_ICONINFORMATION);
        CloseHandle(once);
        return 0;
    }

    GdiplusStartupInput gsi;
    ULONG_PTR gdipToken = 0;
    if (GdiplusStartup(&gdipToken, &gsi, NULL) != Ok) {
        MessageBoxW(NULL, L"GDI+ 초기화에 실패했습니다.", L"Wiimote AirMouse", MB_OK | MB_ICONERROR);
        return 0;
    }

    g_inst = hInst;
    g_startTick = GetTickCount();

    g_measureDc = GetDC(NULL);
    if (g_measureDc) g_measure = new Graphics(g_measureDc);
    if (!g_measure) {
        MessageBoxW(NULL, L"화면 장치를 준비하지 못했습니다.", L"Wiimote AirMouse", MB_OK | MB_ICONERROR);
        return 0;
    }

    LoadSettings();
    LoadGuideImage();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = AppIcon();
    wc.hIconSm = AppIcon();
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"WiimoteAirMouseWindow";
    if (!RegisterClassExW(&wc)) {
        MessageBoxW(NULL, L"창 클래스를 등록하지 못했습니다.", L"Wiimote AirMouse", MB_OK | MB_ICONERROR);
        return 0;
    }

    UINT dpi = DpiOfWindow(NULL);
    g_scale = (float)dpi / 96.0f;
    if (g_scale < 0.75f) g_scale = 0.75f;
    if (g_scale > 3.0f)  g_scale = 3.0f;

    int cw = (int)(560 * g_scale);
    int ch = (int)(760 * g_scale);

    RECT r;
    r.left = 0; r.top = 0; r.right = cw; r.bottom = ch;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&r, style, FALSE, 0);

    int sw = r.right - r.left;
    int sh = r.bottom - r.top;

    int sx = (GetSystemMetrics(SM_CXSCREEN) - sw) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - sh) / 2;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;

    HWND hwnd = CreateWindowExW(0, L"WiimoteAirMouseWindow", L"Wiimote AirMouse",
                                style, sx, sy, sw, sh,
                                NULL, NULL, hInst, NULL);
    if (!hwnd) {
        MessageBoxW(NULL, L"창을 만들지 못했습니다.", L"Wiimote AirMouse", MB_OK | MB_ICONERROR);
        return 0;
    }

    BuildFonts();
    {
        RECT cr;
        GetClientRect(hwnd, &cr);
        g_clientW = cr.right - cr.left;
        g_clientH = cr.bottom - cr.top;
    }
    BuildLayout();

    WmStart(hwnd);
    ApplySettings();
    RefreshSnapshot();
    TrayAdd();

    g_timer = SetTimer(hwnd, 1, 60, NULL);

    ShowWindow(hwnd, show == SW_SHOWMINIMIZED ? SW_SHOWNORMAL : show);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (!g_exiting) {
        WmStop();
        TrayRemove();
    }

    if (g_guide) { delete g_guide; g_guide = NULL; }
    delete g_measure;
    g_measure = NULL;
    if (g_measureDc) { ReleaseDC(NULL, g_measureDc); g_measureDc = NULL; }

    FreeFont(F.title);  FreeFont(F.h2);  FreeFont(F.h3);
    FreeFont(F.body);   FreeFont(F.bodyB); FreeFont(F.small);
    FreeFont(F.key);    FreeFont(F.btn); FreeFont(F.num);

    GdiplusShutdown(gdipToken);
    if (once) CloseHandle(once);
    return 0;
}

#ifdef __MINGW32__
// mingw-w64 links a GUI subsystem binary against WinMainCRTStartup, which looks
// for the ANSI WinMain. MSVC (the official build) uses wWinMain directly.
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int show)
{
    (void)cmdLine;
    return wWinMain(hInst, hPrev, GetCommandLineW(), show);
}
#endif
