// WiimoteAirMouse - engine interface
// Bluetooth pairing + HID + mouse emulation, driven from a worker thread.
#pragma once
#ifndef WIIMOTE_AIRMOUSE_H
#define WIIMOTE_AIRMOUSE_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// Posted to the UI window whenever the engine snapshot changed.
#define WM_APP_ENGINE (WM_APP + 10)

enum WmStatus {
    WMS_IDLE = 0,      // waiting for a remote
    WMS_SCANNING,      // bluetooth inquiry running
    WMS_PAIRING,       // auth / HID service
    WMS_CONNECTING,    // opening the HID device
    WMS_ACTIVE,        // connected, air mouse running
    WMS_PAUSED,        // connected, input suspended
    WMS_DISCONNECTED,  // lost the link, retrying
    WMS_ERROR
};

struct WmSettings {
    int  sensitivity;  // 1..10  (gain = 0.04 * sensitivity per report)
    int  deadband;     // 0..100 raw accelerometer units
    BOOL invertX;
    BOOL invertY;
};

struct WmSnapshot {
    int   status;
    WCHAR detail[256];
    WCHAR device[128];
    BOOL  calibrated;
    BOOL  paused;
    BOOL  pointer;     // B is held and the cursor is being driven
    int   reports;
    int   accelX;      // raw 0..1023 (0 when no data)
    int   accelY;
    int   accelZ;
};

void       WmStart(HWND notifyWnd);
void       WmStop(void);
void       WmScanNow(void);
void       WmSetPaused(BOOL paused);
BOOL       WmIsPaused(void);
void       WmSetSettings(const WmSettings* s);
WmSettings WmGetSettings(void);
BOOL       WmSnapshotNow(WmSnapshot* out);

#endif // WIIMOTE_AIRMOUSE_H
