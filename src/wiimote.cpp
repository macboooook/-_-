// WiimoteAirMouse - engine implementation
//
//  1) Bluetooth: find "Nintendo RVL-CNT-01" (inquiry + remembered list) and raise
//     its HID service with BluetoothSetServiceState - no PIN exchange first, the
//     way Dolphin connects an original RVL-CNT-01. Only when that fails does the
//     raw 6-byte MAC PIN go out (BluetoothRegisterForAuthenticationEx /
//     BluetoothSendAuthenticationResponseEx) and the service get one more try.
//  2) HID: open the 0x057E:0x0306 / 0x0330 device, switch it to reporting mode 0x31
//     and turn LED 1 on.
//  3) Mouse: parse the accelerometer, emit SendInput events.
//
// Only Windows system libraries are used (bthprops, hid, setupapi, user32).

#include "wiimote.h"

#include <bluetoothapis.h>
#include <bthdef.h>
#include <bthsdpdef.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>

#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>
#include <vector>

#pragma comment(lib, "bthprops.lib")
#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "user32.lib")

// ---------------------------------------------------------------- constants

#define WIIMOTE_VID      0x057E
#define WIIMOTE_PID      0x0306   // RVL-CNT-01
#define WIIMOTE_PID_TR   0x0330   // RVL-CNT-01-TR
#define WIIMOTE_NAME     L"RVL-CNT-01"
#define WIIMOTE_MAX_SCAN 3        // inquiry rounds per manual scan

// 00001124-0000-1000-8000-00805F9B34FB (HID service class)
static const GUID kHidServiceUuid =
    { 0x00001124, 0x0000, 0x1000, { 0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB } };

// core button bits (little endian word from report 0x30/0x31)
#define WBTN_LEFT   0x0001
#define WBTN_RIGHT  0x0002
#define WBTN_DOWN   0x0004
#define WBTN_UP     0x0008
#define WBTN_PLUS   0x0010
#define WBTN_TWO    0x0100
#define WBTN_ONE    0x0200
#define WBTN_B      0x0400
#define WBTN_A      0x0800
#define WBTN_MINUS  0x1000
#define WBTN_HOME   0x8000

// ---------------------------------------------------------------- state

static CRITICAL_SECTION g_cs;
static WmSnapshot       g_snap;
static WmSettings       g_set;
static HWND             g_notify;
static HANDLE           g_thread;
static HANDLE           g_wake;
static volatile LONG    g_quit;
static volatile LONG    g_scan;
static volatile LONG    g_paused;

static HANDLE g_authRadio = NULL;   // radio handle valid during pairing (for the callback)
static BYTE   g_authPin[6] = { 0 }; // PIN to answer the callback with (see AuthCallback)
static BOOL   g_authPinValid = FALSE;

static BOOL IsQuit(void)  { return InterlockedCompareExchange(&g_quit, 0, 0) != 0; }
static BOOL TakeScan(void){ return InterlockedExchange(&g_scan, 0) != 0; }

static void WaitWake(DWORD ms)
{
    if (g_wake) WaitForSingleObject(g_wake, ms);
    else Sleep(ms);
}

// ---------------------------------------------------------------- snapshot / settings

static void PublishV(int status, const WCHAR* fmt, va_list ap)
{
    EnterCriticalSection(&g_cs);
    g_snap.status = status;
    if (fmt) vswprintf_s(g_snap.detail, 256, fmt, ap);
    g_snap.paused = g_paused ? TRUE : FALSE;
    HWND n = g_notify;
    LeaveCriticalSection(&g_cs);
    if (n) PostMessageW(n, WM_APP_ENGINE, 0, 0);
}

static void Publish(int status, const WCHAR* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    PublishV(status, fmt, ap);
    va_end(ap);
}

static void PublishCalibrated(BOOL on)
{
    EnterCriticalSection(&g_cs);
    g_snap.calibrated = on;
    HWND n = g_notify;
    LeaveCriticalSection(&g_cs);
    if (n) PostMessageW(n, WM_APP_ENGINE, 0, 0);
}

static void SetDeviceName(const WCHAR* name)
{
    EnterCriticalSection(&g_cs);
    lstrcpynW(g_snap.device, name ? name : L"", 128);
    HWND n = g_notify;
    LeaveCriticalSection(&g_cs);
    if (n) PostMessageW(n, WM_APP_ENGINE, 0, 0);
}

static int SnapshotStatus(void)
{
    EnterCriticalSection(&g_cs);
    int st = g_snap.status;
    LeaveCriticalSection(&g_cs);
    return st;
}

static void SetLiveAccel(int x, int y, int z, int reports)
{
    EnterCriticalSection(&g_cs);
    g_snap.accelX = x;
    g_snap.accelY = y;
    g_snap.accelZ = z;
    g_snap.reports = reports;
    LeaveCriticalSection(&g_cs);
}

void WmSetSettings(const WmSettings* s)
{
    if (!s) return;
    EnterCriticalSection(&g_cs);
    g_set = *s;
    if (g_set.sensitivity < 1)  g_set.sensitivity = 1;
    if (g_set.sensitivity > 10) g_set.sensitivity = 10;
    if (g_set.deadband < 0)     g_set.deadband = 0;
    if (g_set.deadband > 100)   g_set.deadband = 100;
    LeaveCriticalSection(&g_cs);
}

WmSettings WmGetSettings(void)
{
    WmSettings s;
    EnterCriticalSection(&g_cs);
    s = g_set;
    LeaveCriticalSection(&g_cs);
    return s;
}

static WmSettings SettingsCopy(void) { return WmGetSettings(); }

BOOL WmSnapshotNow(WmSnapshot* out)
{
    if (!out) return FALSE;
    EnterCriticalSection(&g_cs);
    *out = g_snap;
    LeaveCriticalSection(&g_cs);
    out->paused = g_paused ? TRUE : FALSE;
    return TRUE;
}

BOOL WmIsPaused(void) { return g_paused ? TRUE : FALSE; }

void WmSetPaused(BOOL paused)
{
    InterlockedExchange(&g_paused, paused ? 1 : 0);
    EnterCriticalSection(&g_cs);
    g_snap.paused = paused ? TRUE : FALSE;
    if (paused) {
        if (g_snap.status == WMS_ACTIVE) g_snap.status = WMS_PAUSED;
    } else {
        if (g_snap.status == WMS_PAUSED) g_snap.status = WMS_ACTIVE;
    }
    HWND n = g_notify;
    LeaveCriticalSection(&g_cs);
    if (n) PostMessageW(n, WM_APP_ENGINE, 0, 0);
    if (g_wake) SetEvent(g_wake);
}

void WmScanNow(void)
{
    InterlockedExchange(&g_scan, 1);
    if (g_wake) SetEvent(g_wake);
}

// ---------------------------------------------------------------- helpers

static BOOL IsWiimoteName(const WCHAR* name)
{
    if (!name || !name[0]) return FALSE;
    return wcsstr(name, WIIMOTE_NAME) != NULL;
}

// ---------------------------------------------------------------- input injection

static void SendMouseMove(int dx, int dy)
{
    INPUT in;
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(in));
}

static void SendMouseFlags(DWORD flags)
{
    INPUT in;
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = flags;
    SendInput(1, &in, sizeof(in));
}

static void SendWheel(int delta)
{
    INPUT in;
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_WHEEL;
    in.mi.mouseData = (DWORD)delta;
    SendInput(1, &in, sizeof(in));
}

// Put the cursor in the middle of the monitor it is currently on (the primary
// monitor when that cannot be determined). The work area is used so the cursor
// does not land underneath the taskbar.
static void MoveCursorToScreenCenter(void)
{
    POINT pt;
    if (!GetCursorPos(&pt)) {
        pt.x = 0;
        pt.y = 0;
    }

    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);

    if (mon && GetMonitorInfoW(mon, &mi)) {
        RECT r = mi.rcWork;
        if (r.right <= r.left || r.bottom <= r.top) r = mi.rcMonitor;
        if (r.right > r.left && r.bottom > r.top) {
            SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2);
            return;
        }
    }

    SetCursorPos(GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2);
}

// ---------------------------------------------------------------- HID device

struct HidDevice {
    HANDLE h;
    ULONG  inLen;
    ULONG  outLen;
    WCHAR  name[128];
};

static BOOL QueryHidCaps(HANDLE h, ULONG* inLen, ULONG* outLen)
{
    *inLen = 22;
    *outLen = 22;

    PHIDP_PREPARSED_DATA pp = NULL;
    if (!HidD_GetPreparsedData(h, &pp) || !pp) return FALSE;

    HIDP_CAPS caps;
    ZeroMemory(&caps, sizeof(caps));
    if (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS) {
        if (caps.InputReportByteLength  > 1) *inLen  = caps.InputReportByteLength;
        if (caps.OutputReportByteLength > 1) *outLen = caps.OutputReportByteLength;
    }
    HidD_FreePreparsedData(pp);
    return TRUE;
}

// Open the first 0x057E:0x0306 / 0x0330 HID interface.
static BOOL OpenWiimoteHid(HidDevice* dev)
{
    ZeroMemory(dev, sizeof(*dev));
    dev->h = INVALID_HANDLE_VALUE;

    GUID hidGuid;
    HidD_GetHidGuid(&hidGuid);

    HDEVINFO set = SetupDiGetClassDevsW(&hidGuid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return FALSE;

    BOOL found = FALSE;
    SP_DEVICE_INTERFACE_DATA did;
    ZeroMemory(&did, sizeof(did));
    did.cbSize = sizeof(did);

    for (DWORD i = 0; !found && SetupDiEnumDeviceInterfaces(set, NULL, &hidGuid, i, &did); ++i) {
        DWORD needed = 0;
        if (!SetupDiGetDeviceInterfaceDetailW(set, &did, NULL, 0, &needed, NULL)) {
            if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || needed == 0) continue;
        }
        if (needed == 0) continue;

        std::vector<BYTE> raw(needed);
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W detail = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)&raw[0];
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &did, detail, needed, NULL, NULL)) continue;
        if (!detail->DevicePath[0]) continue;

        HANDLE h = CreateFileW(detail->DevicePath,
                               GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;

        HIDD_ATTRIBUTES attrs;
        ZeroMemory(&attrs, sizeof(attrs));
        attrs.Size = sizeof(attrs);
        BOOL isWii = HidD_GetAttributes(h, &attrs) &&
                     attrs.VendorID == WIIMOTE_VID &&
                     (attrs.ProductID == WIIMOTE_PID || attrs.ProductID == WIIMOTE_PID_TR);
        if (!isWii) { CloseHandle(h); continue; }

        if (!QueryHidCaps(h, &dev->inLen, &dev->outLen)) {
            dev->inLen = 22;
            dev->outLen = 22;
        }
        if (dev->inLen < 8) dev->inLen = 22;

        WCHAR product[128];
        ZeroMemory(product, sizeof(product));
        if (!HidD_GetProductString(h, product, sizeof(product)) || !product[0])
            lstrcpynW(product, L"Nintendo RVL-CNT-01", 128);
        lstrcpynW(dev->name, product, 128);

        dev->h = h;
        found = TRUE;
    }

    SetupDiDestroyDeviceInfoList(set);
    if (!found) return FALSE;

    SetDeviceName(dev->name);
    return TRUE;
}

// HID output report. WriteFile is the interrupt-out path the Wiimote expects;
// HidD_SetOutputReport (control transfer) is kept as a fallback.
static BOOL WriteOutputReport(HANDLE h, ULONG outLen, BYTE reportId, const BYTE* payload, int payloadLen)
{
    ULONG len = (ULONG)(payloadLen + 1);
    if (outLen > len) len = outLen;
    if (len < 2) len = 2;

    std::vector<BYTE> buf(len, 0);
    buf[0] = reportId;
    for (int i = 0; i < payloadLen && (i + 1) < (int)len; ++i) buf[i + 1] = payload[i];

    OVERLAPPED ov;
    ZeroMemory(&ov, sizeof(ov));
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (ov.hEvent) {
        DWORD written = 0;
        BOOL ok = WriteFile(h, &buf[0], len, NULL, &ov);
        if (!ok) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                if (WaitForSingleObject(ov.hEvent, 1000) == WAIT_OBJECT_0)
                    ok = GetOverlappedResult(h, &ov, &written, FALSE);
                else {
                    CancelIo(h);
                    ok = FALSE;
                }
            } else {
                ok = FALSE;
            }
        }
        CloseHandle(ov.hEvent);
        if (ok) return TRUE;
    }

    return HidD_SetOutputReport(h, &buf[0], len);
}

// ---------------------------------------------------------------- mouse engine

// Wheel scrolling while the D-pad is held: units per second (a notch is 120).
// ~720/s lands around 6 notches a second - smooth, not too fast.
static const float kScrollUnitsPerSecond = 720.0f;

struct MouseState {
    float offX, offY;
    float accX, accY;
    BOOL  calibrated;
    WORD  prevButtons;
    float wheelAcc;
    DWORD lastTick;
};

static float Deadband(float v, float d)
{
    if (v >  d) return v - d;
    if (v < -d) return v + d;
    return 0.0f;
}

static void ProcessReport(MouseState* m, const BYTE* b, DWORD n, int* reportCount)
{
    if (n < 7 || b[0] != 0x31) return;

    WORD buttons = (WORD)(b[1] | (b[2] << 8));

    unsigned short ax = (unsigned short)(b[3] | (((unsigned)b[6] & 0x03) << 8));
    unsigned short ay = (unsigned short)(b[4] | ((((unsigned)b[6] >> 2) & 0x03) << 8));
    unsigned short az = (unsigned short)(b[5] | ((((unsigned)b[6] >> 4) & 0x03) << 8));

    ++(*reportCount);
    SetLiveAccel((int)ax, (int)ay, (int)az, *reportCount);

    // Raw acceleration, no smoothing: the cursor answers the very next report.
    float sx = (float)ax;
    float sy = (float)ay;

    // Home: take the current attitude as the new zero point.
    if ((buttons & WBTN_HOME) && !(m->prevButtons & WBTN_HOME)) {
        m->offX = sx;
        m->offY = sy;
        m->calibrated = TRUE;
        m->accX = 0.0f;
        m->accY = 0.0f;
        PublishCalibrated(TRUE);
    }
    // 1: jump the cursor to the middle of the screen (once per press).
    if ((buttons & WBTN_ONE) && !(m->prevButtons & WBTN_ONE)) {
        MoveCursorToScreenCenter();
    }
    // Minus: pause / resume (handled by the UI through the snapshot).
    if ((buttons & WBTN_MINUS) && !(m->prevButtons & WBTN_MINUS)) {
        WmSetPaused(WmIsPaused() ? FALSE : TRUE);
    }

    if (WmIsPaused()) {
        m->prevButtons = buttons;
        return;
    }

    // A -> left click (holding keeps it down, so drag works)
    {
        BOOL now = (buttons & WBTN_A) != 0;
        BOOL was = (m->prevButtons & WBTN_A) != 0;
        if (now && !was) SendMouseFlags(MOUSEEVENTF_LEFTDOWN);
        if (!now && was) SendMouseFlags(MOUSEEVENTF_LEFTUP);
    }
    // Plus -> right click
    {
        BOOL now = (buttons & WBTN_PLUS) != 0;
        BOOL was = (m->prevButtons & WBTN_PLUS) != 0;
        if (now && !was) SendMouseFlags(MOUSEEVENTF_RIGHTDOWN);
        if (!now && was) SendMouseFlags(MOUSEEVENTF_RIGHTUP);
    }
    // D-pad up / down -> smooth continuous wheel while held. Instead of one
    // full notch every 90 ms (which stops and starts), the wheel delta is
    // accumulated by elapsed time and sent in small pieces each report, so
    // browsers and documents keep scrolling without stutter.
    {
        DWORD now = GetTickCount();
        float dt = (float)(now - m->lastTick);
        m->lastTick = now;
        if (dt < 1.0f)  dt = 1.0f;
        if (dt > 50.0f) dt = 50.0f;     // ignore stalls / reconnects

        BOOL up   = (buttons & WBTN_UP)   != 0;
        BOOL down = (buttons & WBTN_DOWN) != 0;
        int  dir  = (up && !down) ? 1 : ((down && !up) ? -1 : 0);

        if (dir == 0) {
            m->wheelAcc = 0.0f;
        } else {
            m->wheelAcc += (float)dir * kScrollUnitsPerSecond * dt * 0.001f;
            if (m->wheelAcc >= 8.0f || m->wheelAcc <= -8.0f) {
                int step = (int)m->wheelAcc;
                SendWheel(step);
                m->wheelAcc -= (float)step;
            }
        }
    }
    // B held -> move the cursor with the tilt
    if (buttons & WBTN_B) {
        WmSettings s = SettingsCopy();
        float gain = 0.04f * (float)s.sensitivity;
        float dead = (float)s.deadband;

        float dx = sx - m->offX;
        float dy = sy - m->offY;
        if (s.invertX) dx = -dx;
        if (s.invertY) dy = -dy;

        dx = Deadband(dx, dead);
        dy = Deadband(dy, dead);

        if (dx >  350.0f) dx =  350.0f;
        if (dx < -350.0f) dx = -350.0f;
        if (dy >  350.0f) dy =  350.0f;
        if (dy < -350.0f) dy = -350.0f;

        m->accX += dx * gain;
        m->accY += dy * gain;

        int mx = (int)m->accX;
        int my = (int)m->accY;
        m->accX -= (float)mx;
        m->accY -= (float)my;

        if (mx != 0 || my != 0) SendMouseMove(mx, my);
    }

    m->prevButtons = buttons;
}

static void RunMouseLoop(HidDevice* dev)
{
    MouseState m;
    ZeroMemory(&m, sizeof(m));
    m.offX = 512.0f;
    m.offY = 512.0f;
    m.lastTick = GetTickCount();
    int reports = 0;

    { BYTE p[2] = { 0x00, 0x31 }; WriteOutputReport(dev->h, dev->outLen, 0x12, p, 2); }
    { BYTE p[1] = { 0x10 };       WriteOutputReport(dev->h, dev->outLen, 0x11, p, 1); }

    Publish(g_paused ? WMS_PAUSED : WMS_ACTIVE,
            g_paused ? L"일시정지 상태입니다. 재개하면 다시 커서가 움직입니다."
                     : L"B 버튼을 누른 채 리모컨을 기울이면 커서가 움직입니다.");

    OVERLAPPED ov;
    ZeroMemory(&ov, sizeof(ov));
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!ov.hEvent) return;

    std::vector<BYTE> buf(dev->inLen + 16, 0);
    DWORD timeouts = 0;
    DWORD connectedAt = GetTickCount();
    int   rewrites = 0;
    BOOL  wasPaused = FALSE;

    while (!IsQuit()) {
        if (WmIsPaused() != wasPaused) {
            wasPaused = WmIsPaused();
            Publish(wasPaused ? WMS_PAUSED : WMS_ACTIVE,
                    wasPaused ? L"일시정지 상태입니다. 재개하면 다시 커서가 움직입니다."
                              : L"B 버튼을 누른 채 리모컨을 기울이면 커서가 움직입니다.");
        }

        DWORD got = 0;
        ResetEvent(ov.hEvent);

        BOOL ok = ReadFile(dev->h, &buf[0], dev->inLen, NULL, &ov);
        if (!ok) {
            DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING) break;   // device gone

            DWORD wait = WaitForSingleObject(ov.hEvent, 250);
            if (wait != WAIT_OBJECT_0) {
                CancelIo(dev->h);
                WaitForSingleObject(ov.hEvent, 250);
                GetOverlappedResult(dev->h, &ov, &got, TRUE);
                got = 0;

                if (reports == 0) {
                    // The handle is open but the remote is not reporting yet:
                    // re-send the mode / LED reports a couple of times before giving up.
                    DWORD elapsed = GetTickCount() - connectedAt;
                    if (rewrites < 3 && elapsed > 1200 * (DWORD)(rewrites + 1)) {
                        BYTE p1[2] = { 0x00, 0x31 };
                        WriteOutputReport(dev->h, dev->outLen, 0x12, p1, 2);
                        BYTE p2[1] = { 0x10 };
                        WriteOutputReport(dev->h, dev->outLen, 0x11, p2, 1);
                        ++rewrites;
                    }
                    if (elapsed > 9000) {
                        Publish(WMS_ERROR, L"리모컨은 잡혔지만 리포트가 오지 않습니다. Dolphin 같은 다른 프로그램이 리모컨을 쓰고 있지 않은지 확인해 주세요.");
                        break;
                    }
                    continue;
                }

                if (++timeouts > 24) break;       // ~6 s without a single report
                continue;
            }
            if (!GetOverlappedResult(dev->h, &ov, &got, FALSE)) break;
        } else {
            got = (DWORD)ov.InternalHigh;
        }

        timeouts = 0;
        if (got > 0) ProcessReport(&m, &buf[0], got, &reports);
    }

    CloseHandle(ov.hEvent);
}

// ---------------------------------------------------------------- Bluetooth

static BOOL CALLBACK AuthCallback(LPVOID pvParam, PBLUETOOTH_AUTHENTICATION_CALLBACK_PARAMS p)
{
    (void)pvParam;
    if (!p) return TRUE;

    // The PIN bytes are the raw BD_ADDR in rgBytes order (0 <-> last octet of the
    // printed MAC), which is the "reversed 6 bytes" both pairing modes expect.
    // Red SYNC (bonding) pairing wants the host adapter's address; 1+2 (temporary)
    // wants the remote's own address. PairFlow installs the address of the current
    // attempt in g_authPin before the exchange starts and keeps it set for the whole
    // flow, because a SYNC-paired remote can request the PIN on its own at any time.
    // The remote's own address stays the fallback so a request that arrives with no
    // attempt in flight is still answered with a valid PIN.
    BLUETOOTH_AUTHENTICATE_RESPONSE resp;
    ZeroMemory(&resp, sizeof(resp));
    resp.bthAddressRemote = p->deviceInfo.Address;
    resp.authMethod = BLUETOOTH_AUTHENTICATION_METHOD_LEGACY;
    for (int i = 0; i < 6; ++i)
        resp.pinInfo.pin[i] = g_authPinValid ? g_authPin[i] : p->deviceInfo.Address.rgBytes[i];
    resp.pinInfo.pinLength = 6;
    resp.negativeResponse = 0;

    BluetoothSendAuthenticationResponseEx(g_authRadio, &resp);
    return TRUE;
}

// One authentication attempt with an explicit 6-byte PIN. The callback must
// already be registered (see PairFlow). The PIN stays installed in g_authPin after
// the call returns - the remote may ask for it again while the pairing records are
// still being written - and PairFlow clears it when the whole flow ends. The return
// value is the Bluetooth stack's own answer: ERROR_SUCCESS means the exchange
// finished, WAIT_TIMEOUT and friends mean nothing answered.
static DWORD AuthenticateWithPin(HANDLE radio, BLUETOOTH_DEVICE_INFO* di, const BYTE* pin)
{
    for (int i = 0; i < 6; ++i) g_authPin[i] = pin[i];
    g_authPinValid = TRUE;

    return BluetoothAuthenticateDeviceEx(NULL, radio, di, NULL, MITMProtectionNotRequired);
}

// Poll until Windows reports the device as authenticated (the pairing records are
// written asynchronously), giving up after polls * 200 ms.
static BOOL IsAuthenticatedNow(HANDLE radio, BLUETOOTH_DEVICE_INFO* di, int polls)
{
    for (int i = 0; i < polls && !IsQuit(); ++i) {
        BLUETOOTH_DEVICE_INFO probe;
        ZeroMemory(&probe, sizeof(probe));
        probe.dwSize = sizeof(probe);
        probe.Address = di->Address;
        if (BluetoothGetDeviceInfo(radio, &probe) == ERROR_SUCCESS && probe.fAuthenticated) {
            *di = probe;
            di->dwSize = sizeof(*di);
            return TRUE;
        }
        Sleep(200);
    }
    return FALSE;
}

// A radio handle plus the enumeration handle that produced it. Both are kept
// alive while the radio is in use and released together.
struct Radio {
    HANDLE                 radio;
    HBLUETOOTH_RADIO_FIND  find;
};

static BOOL OpenRadio(Radio* out)
{
    BLUETOOTH_FIND_RADIO_PARAMS params;
    params.dwSize = sizeof(params);

    out->radio = NULL;
    out->find  = NULL;

    out->find = BluetoothFindFirstRadio(&params, &out->radio);
    if (!out->find || !out->radio) {
        if (out->find) BluetoothFindRadioClose(out->find);
        out->find = NULL;
        out->radio = NULL;
        return FALSE;
    }
    return TRUE;
}

static void CloseRadio(Radio* r)
{
    if (r->find)  BluetoothFindRadioClose(r->find);
    if (r->radio) CloseHandle(r->radio);
    r->find = NULL;
    r->radio = NULL;
}

static BOOL FindWiimote(HANDLE radio, BOOL inquiry, BLUETOOTH_DEVICE_INFO* out)
{
    BLUETOOTH_DEVICE_SEARCH_PARAMS sp;
    ZeroMemory(&sp, sizeof(sp));
    sp.dwSize = sizeof(sp);
    sp.fReturnAuthenticated = TRUE;
    sp.fReturnRemembered = TRUE;
    sp.fReturnUnknown = TRUE;
    sp.fReturnConnected = TRUE;
    sp.fIssueInquiry = inquiry ? TRUE : FALSE;
    sp.cTimeoutMultiplier = (UCHAR)(inquiry ? 4 : 0);
    sp.hRadio = radio;

    BLUETOOTH_DEVICE_INFO di;
    ZeroMemory(&di, sizeof(di));
    di.dwSize = sizeof(di);

    HBLUETOOTH_DEVICE_FIND find = BluetoothFindFirstDevice(&sp, &di);
    if (!find) return FALSE;

    BOOL found = FALSE;
    do {
        if (di.dwSize == 0) di.dwSize = sizeof(di);
        if (IsWiimoteName(di.szName)) {
            *out = di;
            out->dwSize = sizeof(*out);
            found = TRUE;
            break;
        }
        di.dwSize = sizeof(di);
    } while (BluetoothFindNextDevice(find, &di));

    BluetoothFindDeviceClose(find);
    return found;
}

// Enable the HID service of a remembered remote. BluetoothSetServiceState is
// a heavy call for the Windows 11 HidBth driver, so this runs once at startup and
// after a pairing only - never from the idle loop. An original RVL-CNT-01 that
// connects through the no-authentication path stays unauthenticated in Windows'
// list, so the service is raised for any remembered remote, authenticated or not.
static BOOL TryConnectRemembered(void)
{
    Radio r;
    if (!OpenRadio(&r)) return FALSE;

    BLUETOOTH_DEVICE_INFO di;
    ZeroMemory(&di, sizeof(di));
    di.dwSize = sizeof(di);

    BOOL ok = FALSE;
    if (FindWiimote(r.radio, FALSE, &di)) {
        DWORD hr = BluetoothSetServiceState(r.radio, &di, &kHidServiceUuid, BLUETOOTH_SERVICE_ENABLE);
        ok = (hr == ERROR_SUCCESS || hr == ERROR_SERVICE_ALREADY_RUNNING);
    }
    CloseRadio(&r);
    return ok;
}

static BOOL AnyRememberedWiimote(void)
{
    Radio r;
    if (!OpenRadio(&r)) return FALSE;
    BLUETOOTH_DEVICE_INFO di;
    ZeroMemory(&di, sizeof(di));
    di.dwSize = sizeof(di);
    BOOL found = FindWiimote(r.radio, FALSE, &di);
    CloseRadio(&r);
    return found;
}

// Drop remembered RVL-CNT-01 records that are not connected right now. Windows
// hands such a stale record back to a new pairing, pairs with the ghost instead
// of the live remote and leaves a HID node in "Code 31"; starting a manual
// pairing from a clean list is what stops that loop.
static int RemoveGhostWiimotes(HANDLE radio)
{
    BLUETOOTH_DEVICE_SEARCH_PARAMS sp;
    ZeroMemory(&sp, sizeof(sp));
    sp.dwSize = sizeof(sp);
    sp.fReturnAuthenticated = TRUE;
    sp.fReturnRemembered = TRUE;
    sp.fReturnUnknown = TRUE;
    sp.fReturnConnected = TRUE;
    sp.fIssueInquiry = FALSE;
    sp.cTimeoutMultiplier = 0;
    sp.hRadio = radio;

    BLUETOOTH_DEVICE_INFO di;
    ZeroMemory(&di, sizeof(di));
    di.dwSize = sizeof(di);

    // Collect first, remove afterwards: the find handle and the device list must
    // not be mutated while it is being enumerated.
    std::vector<BLUETOOTH_ADDRESS> ghosts;
    HBLUETOOTH_DEVICE_FIND find = BluetoothFindFirstDevice(&sp, &di);
    if (!find) return 0;

    do {
        if (di.dwSize == 0) di.dwSize = sizeof(di);
        if (IsWiimoteName(di.szName) && !di.fConnected)
            ghosts.push_back(di.Address);
        di.dwSize = sizeof(di);
    } while (BluetoothFindNextDevice(find, &di));

    BluetoothFindDeviceClose(find);

    int removed = 0;
    for (size_t i = 0; i < ghosts.size(); ++i)
        if (BluetoothRemoveDevice(&ghosts[i]) == ERROR_SUCCESS) ++removed;
    return removed;
}

static BOOL EnableHidService(HANDLE radio, BLUETOOTH_DEVICE_INFO* di)
{
    DWORD hr = BluetoothSetServiceState(radio, di, &kHidServiceUuid, BLUETOOTH_SERVICE_ENABLE);
    return (hr == ERROR_SUCCESS || hr == ERROR_SERVICE_ALREADY_RUNNING);
}

// Scan (optionally with inquiry), connect the HID service and, only if the
// no-authentication connect fails, authenticate with the raw MAC PIN.
static BOOL PairFlow(BOOL inquiry)
{
    Radio r;
    if (!OpenRadio(&r)) {
        Publish(WMS_ERROR, L"블루투스 어댑터를 찾을 수 없습니다. 어댑터가 켜져 있는지 확인해 주세요.");
        return FALSE;
    }

    BLUETOOTH_DEVICE_INFO di;
    ZeroMemory(&di, sizeof(di));
    di.dwSize = sizeof(di);

    BOOL found = FALSE;

    if (!inquiry) {
        found = FindWiimote(r.radio, FALSE, &di);
    } else {
        // A manual pairing is the moment to clear stale records: the inquiry
        // enumerates remembered devices too, so a ghost would be picked first.
        int ghosts = RemoveGhostWiimotes(r.radio);
        if (ghosts > 0) {
            Publish(WMS_SCANNING, L"이미 고장 난 등록 정보 %d개를 지웠습니다. 리모컨의 빨간 SYNC 버튼을 누르세요.",
                    ghosts);
        }

        for (int round = 1; round <= WIIMOTE_MAX_SCAN && !found; ++round) {
            if (IsQuit()) break;
            Publish(WMS_SCANNING,
                    L"Wii 리모컨 찾는 중... 리모컨 뒤 빨간 SYNC 버튼을 누르세요 (%d/%d)",
                    round, WIIMOTE_MAX_SCAN);
            found = FindWiimote(r.radio, TRUE, &di);
        }
    }

    if (!found) {
        CloseRadio(&r);
        return FALSE;
    }

    SetDeviceName(di.szName[0] ? di.szName : L"Nintendo RVL-CNT-01");

    // 1) No-authentication HID connect - the Dolphin order (IOWin.cpp enables the
    //    HID service directly instead of running an authentication). An original
    //    RVL-CNT-01 accepts the HID (L2CAP) connection without a finished PIN
    //    exchange, and on Windows 11 the PIN exchange through
    //    BluetoothAuthenticateDeviceEx is exactly the step that hangs while
    //    devicepairingwizard's "코드 없이 페어링" gets through. So the service is
    //    raised first, authenticated or not, and the success here goes straight
    //    back to EngineProc, whose OpenWiimoteHid() picks the report device up.
    Publish(WMS_PAIRING, L"PIN 없이 HID 서비스로 바로 연결 중...");
    if (EnableHidService(r.radio, &di)) {
        CloseRadio(&r);
        return TRUE;
    }

    if (di.fAuthenticated) {
        // Paired already, yet the service would not come up. There is no PIN to
        // send and a finished bonding record worth keeping, so only report it.
        CloseRadio(&r);
        Publish(WMS_ERROR,
                L"HID 서비스를 켜지 못했습니다. 리모컨은 등록돼 있지만 Windows가 연결을 열지 못했습니다. 리모컨 배터리를 확인하고 A 버튼을 눌러 다시 시도해 주세요.");
        return FALSE;
    }

    // 2) Fallback only: a model or stack that insists on a PIN (RVL-CNT-01-TR,
    //    or a HidBth driver that refuses an unauthenticated service).
    BYTE remotePin[6];
    for (int i = 0; i < 6; ++i) remotePin[i] = di.Address.rgBytes[i];

    // Red SYNC pairing: the remote asks for the *host adapter* address as its PIN.
    // 1+2 temporary pairing: it expects its own address instead.
    BLUETOOTH_RADIO_INFO ri;
    ZeroMemory(&ri, sizeof(ri));
    ri.dwSize = sizeof(ri);
    BOOL haveHostPin = (BluetoothGetRadioInfo(r.radio, &ri) == ERROR_SUCCESS);
    BYTE hostPin[6];
    if (haveHostPin)
        for (int i = 0; i < 6; ++i) hostPin[i] = ri.address.rgBytes[i];

    // One registration covers both attempts and the poll windows between them, so
    // a late callback still finds a radio to answer on. The PIN is installed before
    // the first call and stays valid through the whole flow: with SYNC the remote
    // issues its own PIN request, which may land outside the AuthenticateDeviceEx
    // call.
    HBLUETOOTH_AUTHENTICATION_REGISTRATION reg = NULL;
    g_authRadio = r.radio;
    const BYTE* firstPin = haveHostPin ? hostPin : remotePin;
    for (int i = 0; i < 6; ++i) g_authPin[i] = firstPin[i];
    g_authPinValid = TRUE;

    BOOL authed = FALSE;
    if (BluetoothRegisterForAuthenticationEx(&di, &reg, AuthCallback, NULL) == ERROR_SUCCESS) {
        DWORD ret = ERROR_INVALID_PARAMETER;

        // 1) SYNC pairing: the PIN is the host adapter's MAC, reversed.
        if (haveHostPin) {
            Publish(WMS_PAIRING, L"PIN 인증 중... PC 어댑터 MAC(SYNC용)으로 인증합니다.");
            ret = AuthenticateWithPin(r.radio, &di, hostPin);

            // ERROR_SUCCESS means the exchange completed; anything else means
            // nothing answered, so do not sit in a long poll loop.
            authed = IsAuthenticatedNow(r.radio, &di, ret == ERROR_SUCCESS ? 20 : 5);
        }

        if (!authed) {
            // 2) 1+2 temporary connection: the PIN is the remote's own MAC.
            Publish(WMS_PAIRING, L"PIN 인증 재시도 중... 리모컨 MAC(1+2용)으로 시도합니다.");
            ret = AuthenticateWithPin(r.radio, &di, remotePin);
            authed = IsAuthenticatedNow(r.radio, &di, ret == ERROR_SUCCESS ? 20 : 5);
        }
    }

    if (reg) BluetoothUnregisterAuthentication(reg);
    g_authRadio = NULL;
    g_authPinValid = FALSE;

    if (!authed) {
        // Leave no half-made record behind, otherwise the next attempt picks the
        // ghost up again and Windows ends at Code 31.
        BluetoothRemoveDevice(&di.Address);
        CloseRadio(&r);
        if (!haveHostPin) {
            Publish(WMS_ERROR,
                    L"PIN 인증 실패: PIN 없이 HID로 바로 붙는 데 실패했고, PC 블루투스 어댑터 주소도 읽지 못해 SYNC용 PIN을 보내지 못했으며 리모컨 MAC(1+2용)도 거부됐습니다. 어댑터가 켜져 있는지 확인한 뒤 SYNC 버튼을 다시 눌러 주세요.");
        } else {
            Publish(WMS_ERROR,
                    L"PIN 인증 실패: PIN 없이 HID로 바로 붙는 데 실패했고, PC 어댑터 MAC(SYNC용)과 리모컨 MAC(1+2용)도 모두 리모컨이 거부했습니다. 배터리를 뺐다 끼우고 SYNC 버튼을 눌러 LED가 깜빡이는 동안 다시 시도해 주세요.");
        }
        return FALSE;
    }

    // PIN finished - retry the service it was blocking.
    Publish(WMS_PAIRING, L"PIN 인증 완료. HID 서비스 활성화 중...");
    BOOL serviceUp = EnableHidService(r.radio, &di);
    CloseRadio(&r);
    if (!serviceUp) {
        // The bonding record itself is valid here, so it stays: only the service
        // failed to open, which a retry can still fix.
        Publish(WMS_ERROR,
                L"HID 서비스를 켜지 못했습니다: PIN 인증은 끝났지만 Windows가 HID 서비스를 열지 못했습니다. 리모컨 배터리를 확인하고 다시 시도해 주세요.");
        return FALSE;
    }
    return TRUE;
}

// ---------------------------------------------------------------- worker thread

static DWORD WINAPI EngineProc(LPVOID param)
{
    (void)param;

    BOOL  first = TRUE;
    BOOL  idleHinted = FALSE;

    while (!IsQuit()) {
        // 1) already connected / paired -> straight into air mouse mode
        HidDevice dev;
        if (OpenWiimoteHid(&dev)) {
            Publish(WMS_CONNECTING, L"HID 리포트 모드로 전환 중...");
            RunMouseLoop(&dev);
            CloseHandle(dev.h);
            if (IsQuit()) break;
            Publish(WMS_DISCONNECTED, L"리모컨 연결이 끊겼습니다. 다시 연결하는 중...");
            idleHinted = FALSE;
            continue;
        }

        // 2) first run: look for a paired remote, kick its HID service once, then
        //    leave it to Windows (pressing A reconnects the remote by itself)
        if (first) {
            first = FALSE;
            if (AnyRememberedWiimote()) {
                Publish(WMS_CONNECTING, L"등록된 리모컨에 연결하는 중... 리모컨의 A 버튼을 눌러 주세요.");
                TryConnectRemembered();
                WaitWake(800);
                continue;
            }
            if (PairFlow(TRUE)) {
                WaitWake(400);
                continue;
            }
            if (SnapshotStatus() != WMS_ERROR)
                Publish(WMS_IDLE, L"리모컨을 찾지 못했습니다. 빨간 SYNC 버튼을 누른 뒤 [리모컨 찾기 및 페어링]을 눌러 주세요.");
            idleHinted = TRUE;
            continue;
        }

        // 3) manual scan requested from the UI
        if (TakeScan()) {
            Publish(WMS_SCANNING, L"Wii 리모컨 찾는 중...");
            if (PairFlow(TRUE)) {
                WaitWake(300);
                continue;
            }
            if (SnapshotStatus() != WMS_ERROR)
                Publish(WMS_IDLE, L"리모컨을 찾지 못했습니다. 빨간 SYNC 버튼을 누른 뒤 다시 시도해 주세요.");
            idleHinted = TRUE;
            continue;
        }

        // 4) idle: the HID probe at the top of the loop is the only thing running.
        //    No BluetoothSetServiceState here - calling it every couple of seconds
        //    wedges the HidBth driver ("드라이버 오류") and is not needed: the A
        //    button makes Windows reconnect a paired remote on its own.
        if (!idleHinted) {
            Publish(WMS_IDLE, L"리모컨의 A 버튼을 누르면 다시 연결됩니다. 안 되면 [리모컨 찾기 및 페어링]을 눌러 주세요.");
            idleHinted = TRUE;
        }
        WaitWake(500);
    }
    return 0;
}

// ---------------------------------------------------------------- lifecycle

void WmStart(HWND notifyWnd)
{
    InitializeCriticalSection(&g_cs);

    ZeroMemory(&g_snap, sizeof(g_snap));
    g_snap.status = WMS_IDLE;
    g_snap.calibrated = FALSE;
    lstrcpynW(g_snap.detail, L"리모컨을 켜고 [리모컨 찾기 및 페어링]을 눌러 주세요.", 256);

    g_set.sensitivity = 5;
    g_set.deadband = 8;
    g_set.invertX = FALSE;
    g_set.invertY = TRUE;

    g_notify = notifyWnd;
    g_wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    g_thread = CreateThread(NULL, 0, EngineProc, NULL, 0, NULL);
}

void WmStop(void)
{
    InterlockedExchange(&g_quit, 1);
    if (g_wake) SetEvent(g_wake);
    if (g_thread) {
        WaitForSingleObject(g_thread, 6000);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
    if (g_wake) {
        CloseHandle(g_wake);
        g_wake = NULL;
    }
    g_notify = NULL;
    g_authRadio = NULL;
}
