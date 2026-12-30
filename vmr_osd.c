/*--------------------------------------------------------------------------------*/
/* VMR-OSD : On Screen Display application for Voicemeeter gain & mute changes    */
/*--------------------------------------------------------------------------------*/
/* Based on VB-Audio VoicemeeterRemote SDK sample by V.Burel (c)2015-2021         */
/* Hardened & extended in v2.0.0 (lj5409/vmr_osd)                                 */
/*--------------------------------------------------------------------------------*/

#ifndef __cplusplus
    #ifndef STRICT
        #define STRICT
    #endif
#endif

#ifndef UNICODE
    #define UNICODE
#endif
#ifndef _UNICODE
    #define _UNICODE
#endif

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "vmr_osd.h"
#include "vmr_osd_core.h"
#include "VoicemeeterRemote.h"

/*--------------------------------------------------------------------------------*/
/*                       Optional Win32 Dynamic APIs                              */
/*--------------------------------------------------------------------------------*/

typedef HWND (WINAPI *TYPE_CreateWindowInBand)(
    DWORD dwExStyle, ATOM atom, LPCWSTR lpWindowName, DWORD dwStyle,
    int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD band);

typedef BOOL (WINAPI *TYPE_SetProcessDpiAwarenessContext)(HANDLE value);
typedef UINT (WINAPI *TYPE_GetDpiForWindow)(HWND hwnd);
typedef BOOL (WINAPI *TYPE_SetProcessDPIAware)(void);

static TYPE_CreateWindowInBand G_pCreateWindowInBand = NULL;
static TYPE_GetDpiForWindow    G_pGetDpiForWindow    = NULL;

static void InitDynamicUser32Apis(void)
{
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (!hUser32) return;

    G_pCreateWindowInBand = (TYPE_CreateWindowInBand)
        (void *)GetProcAddress(hUser32, "CreateWindowInBand");
    G_pGetDpiForWindow = (TYPE_GetDpiForWindow)
        (void *)GetProcAddress(hUser32, "GetDpiForWindow");

    TYPE_SetProcessDpiAwarenessContext pSetDpiCtx =
        (TYPE_SetProcessDpiAwarenessContext)(void *)GetProcAddress(
            hUser32, "SetProcessDpiAwarenessContext");
    if (pSetDpiCtx) {
        if (pSetDpiCtx((HANDLE)(INT_PTR)-4)) {
            return;
        }
    }
    TYPE_SetProcessDPIAware pSetDpiAware =
        (TYPE_SetProcessDPIAware)(void *)GetProcAddress(hUser32, "SetProcessDPIAware");
    if (pSetDpiAware) {
        pSetDpiAware();
    }
}

static int GetWindowDpi(HWND hw)
{
    if (G_pGetDpiForWindow && hw) {
        UINT dpi = G_pGetDpiForWindow(hw);
        if (dpi >= 96 && dpi <= 480) return (int)dpi;
    }
    HDC hdc = GetDC(hw);
    int dpi = 96;
    if (hdc) {
        dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        ReleaseDC(hw, hdc);
    }
    return (dpi >= 96) ? dpi : 96;
}

/*--------------------------------------------------------------------------------*/
/*                           System Tray Helpers                                  */
/*--------------------------------------------------------------------------------*/

static BOOL TrayAddIcon(HWND hw, UINT uId, HICON hIcon, const wchar_t *szTip)
{
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hw;
    nid.uID = uId;
    nid.uCallbackMessage = uId;
    nid.uFlags = NIF_MESSAGE;
    if (hIcon) {
        nid.hIcon = hIcon;
        nid.uFlags |= NIF_ICON;
    }
    if (szTip) {
        wcsncpy(nid.szTip, szTip, (sizeof(nid.szTip) / sizeof(nid.szTip[0])) - 1);
        nid.szTip[(sizeof(nid.szTip) / sizeof(nid.szTip[0])) - 1] = L'\0';
        nid.uFlags |= NIF_TIP;
    }
    return Shell_NotifyIconW(NIM_ADD, &nid);
}

static void TrayDelIcon(HWND hw, UINT uId)
{
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hw;
    nid.uID = uId;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

/*--------------------------------------------------------------------------------*/
/*                  O(1) Voicemeeter Foreground Window Detection                  */
/*--------------------------------------------------------------------------------*/

static const wchar_t G_VoicemeeterWindowClassW[] = L"VBCABLE0Voicemeeter0MainWindow0";

static BOOL IsVoicemeeterOnTopScreen(void)
{
    HWND hw = GetForegroundWindow();
    if (!hw) return FALSE;

    wchar_t cls[128] = {0};
    if (GetClassNameW(hw, cls, (int)(sizeof(cls) / sizeof(cls[0]))) <= 0) {
        return FALSE;
    }
    if (wcscmp(cls, G_VoicemeeterWindowClassW) != 0) {
        return FALSE;
    }

    wchar_t title[128] = {0};
    if (GetWindowTextW(hw, title, (int)(sizeof(title) / sizeof(title[0]))) <= 0) {
        return FALSE;
    }
    return wcsncmp(L"VoiceMeeter", title, 11) == 0;
}

/*--------------------------------------------------------------------------------*/
/*                       Windows Startup (Autostart) Helper                       */
/*--------------------------------------------------------------------------------*/

static const wchar_t G_RunKeyPathW[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t G_RunValueNameW[] = L"VMR-OSD";

static BOOL IsAutostartEnabled(void)
{
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, G_RunKeyPathW, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }
    DWORD type = 0;
    DWORD size = 0;
    LONG rep = RegQueryValueExW(hKey, G_RunValueNameW, NULL, &type, NULL, &size);
    RegCloseKey(hKey);
    return (rep == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > sizeof(wchar_t));
}

static BOOL SetAutostartEnabled(BOOL enable)
{
    HKEY hKey = NULL;
    LONG rep = RegOpenKeyExW(HKEY_CURRENT_USER, G_RunKeyPathW, 0, KEY_SET_VALUE, &hKey);
    if (rep != ERROR_SUCCESS) {
        return FALSE;
    }

    BOOL ok = FALSE;
    if (enable) {
        wchar_t exePath[MAX_PATH] = {0};
        DWORD len = GetModuleFileNameW(NULL, exePath, MAX_PATH);
        if (len > 0 && len < MAX_PATH - 4) {
            wchar_t quoted[MAX_PATH + 4] = {0};
            _snwprintf(quoted, (sizeof(quoted) / sizeof(quoted[0])) - 1, L"\"%ls\"", exePath);
            DWORD bytes = (DWORD)((wcslen(quoted) + 1) * sizeof(wchar_t));
            ok = (RegSetValueExW(hKey, G_RunValueNameW, 0, REG_SZ,
                                 (const BYTE *)quoted, bytes) == ERROR_SUCCESS);
        }
    } else {
        LONG delRep = RegDeleteValueW(hKey, G_RunValueNameW);
        ok = (delRep == ERROR_SUCCESS || delRep == ERROR_FILE_NOT_FOUND);
    }

    RegCloseKey(hKey);
    return ok;
}

/*--------------------------------------------------------------------------------*/
/*                       Get Voicemeeter Directory & DLL                          */
/*--------------------------------------------------------------------------------*/

static const wchar_t G_UninstDirKeyW[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\VB:Voicemeeter {17359A74-1236-5467}";

#ifndef KEY_WOW64_32KEY
    #define KEY_WOW64_32KEY 0x0200
#endif

static void RemoveFilenameFromPathW(wchar_t *szPath)
{
    wchar_t *slash = wcsrchr(szPath, L'\\');
    if (slash) {
        *slash = L'\0';
    }
}

static BOOL RegistryGetVoicemeeterFolderW(wchar_t *szDir, size_t dirChars)
{
    HKEY hkResult = NULL;
    LONG rep = RegOpenKeyExW(HKEY_LOCAL_MACHINE, G_UninstDirKeyW, 0, KEY_READ, &hkResult);
    if (rep != ERROR_SUCCESS) {
        rep = RegOpenKeyExW(HKEY_LOCAL_MACHINE, G_UninstDirKeyW, 0,
                            KEY_READ | KEY_WOW64_32KEY, &hkResult);
    }
    if (rep != ERROR_SUCCESS) return FALSE;

    wchar_t rawPath[1024] = {0};
    DWORD nBytes = (DWORD)(sizeof(rawPath) - sizeof(wchar_t));
    DWORD regType = 0;
    rep = RegQueryValueExW(hkResult, L"UninstallString", NULL, &regType,
                           (LPBYTE)rawPath, &nBytes);
    RegCloseKey(hkResult);

    if (rep != ERROR_SUCCESS || (regType != REG_SZ && regType != REG_EXPAND_SZ)) {
        return FALSE;
    }

    wchar_t *start = rawPath;
    if (start[0] == L'"') {
        start++;
        wchar_t *endq = wcschr(start, L'"');
        if (endq) *endq = L'\0';
    }
    RemoveFilenameFromPathW(start);

    wcsncpy(szDir, start, dirChars - 1);
    szDir[dirChars - 1] = L'\0';
    return TRUE;
}

static HMODULE G_H_Module = NULL;
static T_VBVMR_INTERFACE iVMR;

static long InitializeDLLInterfaces(void)
{
    wchar_t szDllName[1024] = {0};
    memset(&iVMR, 0, sizeof(T_VBVMR_INTERFACE));

    if (!RegistryGetVoicemeeterFolderW(szDllName, sizeof(szDllName) / sizeof(szDllName[0]))) {
        return -100;
    }

    const wchar_t *dllFile = (sizeof(void *) == 8)
        ? L"\\VoicemeeterRemote64.dll"
        : L"\\VoicemeeterRemote.dll";
    if (wcslen(szDllName) + wcslen(dllFile) + 1 >= sizeof(szDllName) / sizeof(szDllName[0])) {
        return -101;
    }
    wcscat(szDllName, dllFile);

    G_H_Module = LoadLibraryW(szDllName);
    if (!G_H_Module) return -101;

    iVMR.VBVMR_Login                 = (T_VBVMR_Login)(void *)GetProcAddress(G_H_Module, "VBVMR_Login");
    iVMR.VBVMR_Logout                = (T_VBVMR_Logout)(void *)GetProcAddress(G_H_Module, "VBVMR_Logout");
    iVMR.VBVMR_RunVoicemeeter        = (T_VBVMR_RunVoicemeeter)(void *)GetProcAddress(G_H_Module, "VBVMR_RunVoicemeeter");
    iVMR.VBVMR_GetVoicemeeterType    = (T_VBVMR_GetVoicemeeterType)(void *)GetProcAddress(G_H_Module, "VBVMR_GetVoicemeeterType");
    iVMR.VBVMR_GetVoicemeeterVersion = (T_VBVMR_GetVoicemeeterVersion)(void *)GetProcAddress(G_H_Module, "VBVMR_GetVoicemeeterVersion");
    iVMR.VBVMR_IsParametersDirty     = (T_VBVMR_IsParametersDirty)(void *)GetProcAddress(G_H_Module, "VBVMR_IsParametersDirty");
    iVMR.VBVMR_GetParameterFloat     = (T_VBVMR_GetParameterFloat)(void *)GetProcAddress(G_H_Module, "VBVMR_GetParameterFloat");
    iVMR.VBVMR_GetParameterStringA   = (T_VBVMR_GetParameterStringA)(void *)GetProcAddress(G_H_Module, "VBVMR_GetParameterStringA");
    iVMR.VBVMR_GetParameterStringW   = (T_VBVMR_GetParameterStringW)(void *)GetProcAddress(G_H_Module, "VBVMR_GetParameterStringW");

    if (!iVMR.VBVMR_Login || !iVMR.VBVMR_Logout || !iVMR.VBVMR_GetVoicemeeterType ||
        !iVMR.VBVMR_IsParametersDirty || !iVMR.VBVMR_GetParameterFloat) {
        FreeLibrary(G_H_Module);
        G_H_Module = NULL;
        memset(&iVMR, 0, sizeof(T_VBVMR_INTERFACE));
        return -1;
    }

    return 0;
}

/*--------------------------------------------------------------------------------*/
/*                            GDI Color Helper                                    */
/*--------------------------------------------------------------------------------*/

typedef struct {
    COLORREF color;
    HPEN     pen;
    HBRUSH   brush;
} T_COLORPENBRUSH;

static void CreateColorPenBrush(T_COLORPENBRUSH *gdi, COLORREF color)
{
    if (!gdi) return;
    gdi->color = color;
    gdi->pen   = CreatePen(PS_SOLID, 1, color);
    gdi->brush = CreateSolidBrush(color);
}

static void DestroyColorPenBrush(T_COLORPENBRUSH *gdi)
{
    if (!gdi) return;
    if (gdi->pen)   DeleteObject(gdi->pen);
    if (gdi->brush) DeleteObject(gdi->brush);
    gdi->pen   = NULL;
    gdi->brush = NULL;
    gdi->color = 0;
}

/*--------------------------------------------------------------------------------*/
/*                           Application Context                                  */
/*--------------------------------------------------------------------------------*/

typedef struct {
    HWND        hwnd_MainWindow;
    HINSTANCE   hinstance;
    HICON       hTrayIcon;
    UINT        wmTaskbarCreated;

    DWORD       msCounter0;
    DWORD       msCurrent;

    HMENU       systray_menu;
    HMENU       hStripSubMenu;
    HMENU       hBusSubMenu;
    HMENU       hAutoHideSubMenu;
    HMENU       hSizeSubMenu;
    HMENU       hPosSubMenu;
    HMENU       hOpacitySubMenu;

    const wchar_t **vbvmr_pBUSName;
    const wchar_t **vbvmr_pStripName;

    long        vbvmr_connect;
    int         vbvmr_nbBus;
    int         vbvmr_nbStrip;
    int         vmr_logged_in;

    VmrChannelState ch_state;
    VmrConfig       config;
    BOOL            autostart_enabled;

    long        nChangedDisplayed;
    int         IsShown;

    UINT_PTR    wTimer;
    int         current_dpi;

    T_COLORPENBRUSH cpb_bkg;
    T_COLORPENBRUSH cpb_border;
    T_COLORPENBRUSH cpb_slider;
    T_COLORPENBRUSH cpb_cursor_ok;
    T_COLORPENBRUSH cpb_cursor_mute;
    T_COLORPENBRUSH cpb_zero_tick;
} T_APP_CONTEXT;

static T_APP_CONTEXT G_MainAppCtx;

static const wchar_t *G_szBUSNameList_v1[2] = {L"BUS A", L"BUS B"};
static const wchar_t *G_szBUSNameList_v2[5] = {L"BUS A1", L"BUS A2", L"BUS A3", L"BUS B1", L"BUS B2"};
static const wchar_t *G_szBUSNameList_v3[8] = {
    L"BUS A1", L"BUS A2", L"BUS A3", L"BUS A4", L"BUS A5", L"BUS B1", L"BUS B2", L"BUS B3"
};

static const wchar_t *G_szStripNameList_v1[3] = {L"IN #1", L"IN #2", L"VIN #1"};
static const wchar_t *G_szStripNameList_v2[5] = {L"IN #1", L"IN #2", L"IN #3", L"VIN #1", L"VIN #2"};
static const wchar_t *G_szStripNameList_v3[8] = {
    L"IN #1", L"IN #2", L"IN #3", L"IN #4", L"IN #5", L"VIN #1", L"VIN #2", L"VIN #3"
};

/*--------------------------------------------------------------------------------*/
/*                       Unicode INI Path & Persistence                           */
/*--------------------------------------------------------------------------------*/

static BOOL CanWriteInDirectoryW(const wchar_t *dirPath)
{
    wchar_t probePath[MAX_PATH] = {0};
    _snwprintf(probePath, MAX_PATH - 1, L"%ls\\.vmr_osd_write_test.tmp", dirPath);
    HANDLE hFile = CreateFileW(probePath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        CloseHandle(hFile);
        return TRUE;
    }
    return FALSE;
}

static void GetIniPathW(wchar_t *iniPath, size_t maxChars)
{
    wchar_t exePath[MAX_PATH] = {0};
    DWORD len = GetModuleFileNameW(NULL, exePath, MAX_PATH);
    if (len > 0 && len < MAX_PATH - 8) {
        wchar_t exeDir[MAX_PATH] = {0};
        wcsncpy(exeDir, exePath, MAX_PATH - 1);
        RemoveFilenameFromPathW(exeDir);

        wchar_t *lastSlash = wcsrchr(exePath, L'\\');
        wchar_t *lastDot   = wcsrchr(exePath, L'.');
        if (lastDot && (!lastSlash || lastDot > lastSlash)) {
            *lastDot = L'\0';
        }
        wchar_t candidate[MAX_PATH] = {0};
        _snwprintf(candidate, MAX_PATH - 1, L"%ls.ini", exePath);

        DWORD attr = GetFileAttributesW(candidate);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_READONLY)) {
            wcsncpy(iniPath, candidate, maxChars - 1);
            iniPath[maxChars - 1] = L'\0';
            return;
        }
        if (attr == INVALID_FILE_ATTRIBUTES && CanWriteInDirectoryW(exeDir)) {
            wcsncpy(iniPath, candidate, maxChars - 1);
            iniPath[maxChars - 1] = L'\0';
            return;
        }
    }

    wchar_t appdata[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
        wchar_t dirPath[MAX_PATH] = {0};
        _snwprintf(dirPath, MAX_PATH - 1, L"%ls\\Voicemeeter", appdata);
        CreateDirectoryW(dirPath, NULL);
        _snwprintf(iniPath, maxChars - 1, L"%ls\\vmr_osd.ini", dirPath);
        iniPath[maxChars - 1] = L'\0';
    } else {
        wcsncpy(iniPath, L"vmr_osd.ini", maxChars - 1);
        iniPath[maxChars - 1] = L'\0';
    }
}

static void SaveSettings(const T_APP_CONTEXT *lpapp)
{
    wchar_t iniPath[MAX_PATH] = {0};
    GetIniPathW(iniPath, MAX_PATH);

    wchar_t val[32];
    _snwprintf(val, 31, L"%u", (unsigned int)lpapp->config.auto_hide_ms);
    WritePrivateProfileStringW(L"General", L"AutoHideMs", val, iniPath);

    _snwprintf(val, 31, L"%d", lpapp->config.size_preset);
    WritePrivateProfileStringW(L"General", L"SizePreset", val, iniPath);

    _snwprintf(val, 31, L"%d", lpapp->config.position_preset);
    WritePrivateProfileStringW(L"General", L"PositionPreset", val, iniPath);

    _snwprintf(val, 31, L"%d", lpapp->config.opacity_percent);
    WritePrivateProfileStringW(L"General", L"OpacityPercent", val, iniPath);

    WritePrivateProfileStringW(L"General", L"ShowDbValue",
                               lpapp->config.show_db_value ? L"1" : L"0", iniPath);
    WritePrivateProfileStringW(L"General", L"HideWhenVmForeground",
                               lpapp->config.hide_when_vm_foreground ? L"1" : L"0", iniPath);

    for (int i = 0; i < MAX_STRIP; i++) {
        wchar_t key[32];
        _snwprintf(key, 31, L"Enable%d", i);
        WritePrivateProfileStringW(L"Strip", key,
                                   lpapp->config.strip_osd_enabled[i] ? L"1" : L"0", iniPath);
    }
    for (int i = 0; i < MAX_BUS; i++) {
        wchar_t key[32];
        _snwprintf(key, 31, L"Enable%d", i);
        WritePrivateProfileStringW(L"Bus", key,
                                   lpapp->config.bus_osd_enabled[i] ? L"1" : L"0", iniPath);
    }
}

static void LoadSettings(T_APP_CONTEXT *lpapp)
{
    VmrConfig_InitDefaults(&lpapp->config);

    wchar_t iniPath[MAX_PATH] = {0};
    GetIniPathW(iniPath, MAX_PATH);

    if (GetFileAttributesW(iniPath) == INVALID_FILE_ATTRIBUTES) {
        SaveSettings(lpapp);
        return;
    }

    lpapp->config.auto_hide_ms = (uint32_t)GetPrivateProfileIntW(
        L"General", L"AutoHideMs", (INT)lpapp->config.auto_hide_ms, iniPath);
    lpapp->config.size_preset = (int)GetPrivateProfileIntW(
        L"General", L"SizePreset", lpapp->config.size_preset, iniPath);
    lpapp->config.position_preset = (int)GetPrivateProfileIntW(
        L"General", L"PositionPreset", lpapp->config.position_preset, iniPath);
    lpapp->config.opacity_percent = (int)GetPrivateProfileIntW(
        L"General", L"OpacityPercent", lpapp->config.opacity_percent, iniPath);
    lpapp->config.show_db_value = (int)GetPrivateProfileIntW(
        L"General", L"ShowDbValue", lpapp->config.show_db_value, iniPath);
    lpapp->config.hide_when_vm_foreground = (int)GetPrivateProfileIntW(
        L"General", L"HideWhenVmForeground", lpapp->config.hide_when_vm_foreground, iniPath);

    for (int i = 0; i < MAX_STRIP; i++) {
        wchar_t key[32];
        _snwprintf(key, 31, L"Enable%d", i);
        lpapp->config.strip_osd_enabled[i] =
            GetPrivateProfileIntW(L"Strip", key, 1, iniPath) ? 1 : 0;
    }
    for (int i = 0; i < MAX_BUS; i++) {
        wchar_t key[32];
        _snwprintf(key, 31, L"Enable%d", i);
        lpapp->config.bus_osd_enabled[i] =
            GetPrivateProfileIntW(L"Bus", key, 1, iniPath) ? 1 : 0;
    }

    VmrConfig_Sanitize(&lpapp->config);
}

/*--------------------------------------------------------------------------------*/
/*                    Voicemeeter Labels & Parameter Polling                      */
/*--------------------------------------------------------------------------------*/

static void GetChannelDisplayLabelW(const T_APP_CONTEXT *lpapp, int isBus, int idx,
                                    wchar_t *outBuf, size_t maxChars)
{
    if (!outBuf || maxChars == 0) return;
    outBuf[0] = L'\0';

    if (iVMR.VBVMR_GetParameterStringW && lpapp->vbvmr_connect != 0) {
        char param[64];
        snprintf(param, sizeof(param), isBus ? "Bus[%d].Label" : "Strip[%d].Label", idx);
        unsigned short wlabel[512] = {0};
        if (iVMR.VBVMR_GetParameterStringW(param, wlabel) == 0 && wlabel[0] != 0) {
            wcsncpy(outBuf, (const wchar_t *)wlabel, maxChars - 1);
            outBuf[maxChars - 1] = L'\0';
            return;
        }
    }

    if (isBus && lpapp->vbvmr_pBUSName && idx >= 0 && idx < lpapp->vbvmr_nbBus) {
        wcsncpy(outBuf, lpapp->vbvmr_pBUSName[idx], maxChars - 1);
    } else if (!isBus && lpapp->vbvmr_pStripName && idx >= 0 && idx < lpapp->vbvmr_nbStrip) {
        wcsncpy(outBuf, lpapp->vbvmr_pStripName[idx], maxChars - 1);
    } else {
        _snwprintf(outBuf, maxChars - 1, isBus ? L"BUS %d" : L"STRIP %d", idx);
    }
    outBuf[maxChars - 1] = L'\0';
}

static long UpdateOurParameters(T_APP_CONTEXT *lpapp)
{
    VmrChannelState nextState = lpapp->ch_state;
    char szParam[64];
    float fVal = 0.0f;

    for (int i = 0; i < lpapp->vbvmr_nbBus && i < MAX_BUS; i++) {
        snprintf(szParam, sizeof(szParam), "Bus[%d].Gain", i);
        if (iVMR.VBVMR_GetParameterFloat(szParam, &fVal) >= 0) {
            nextState.bus_gain[i] = fVal;
        }
        snprintf(szParam, sizeof(szParam), "Bus[%d].Mute", i);
        if (iVMR.VBVMR_GetParameterFloat(szParam, &fVal) >= 0) {
            nextState.bus_mute[i] = fVal;
        }
    }

    for (int i = 0; i < lpapp->vbvmr_nbStrip && i < MAX_STRIP; i++) {
        snprintf(szParam, sizeof(szParam), "Strip[%d].Gain", i);
        if (iVMR.VBVMR_GetParameterFloat(szParam, &fVal) >= 0) {
            nextState.strip_gain[i] = fVal;
        }
        snprintf(szParam, sizeof(szParam), "Strip[%d].Mute", i);
        if (iVMR.VBVMR_GetParameterFloat(szParam, &fVal) >= 0) {
            nextState.strip_mute[i] = fVal;
        }
    }

    long nChange = VmrDetectParamChange(&lpapp->ch_state, &nextState, &lpapp->config,
                                        lpapp->vbvmr_nbStrip, lpapp->vbvmr_nbBus);
    lpapp->ch_state = nextState;
    return nChange;
}

static void RebuildChannelSubMenus(T_APP_CONTEXT *lpapp)
{
    if (!lpapp->hStripSubMenu || !lpapp->hBusSubMenu) return;

    while (GetMenuItemCount(lpapp->hStripSubMenu) > 0) {
        RemoveMenu(lpapp->hStripSubMenu, 0, MF_BYPOSITION);
    }
    while (GetMenuItemCount(lpapp->hBusSubMenu) > 0) {
        RemoveMenu(lpapp->hBusSubMenu, 0, MF_BYPOSITION);
    }

    int nStrip = (lpapp->vbvmr_nbStrip > 0) ? lpapp->vbvmr_nbStrip : MAX_STRIP;
    int nBus   = (lpapp->vbvmr_nbBus > 0)   ? lpapp->vbvmr_nbBus   : MAX_BUS;

    for (int i = 0; i < nStrip && i < MAX_STRIP; i++) {
        wchar_t label[64] = {0};
        wchar_t itemText[96] = {0};
        GetChannelDisplayLabelW(lpapp, 0, i, label, 64);
        _snwprintf(itemText, 95, L"Strip %d  (%ls)", i, label);
        UINT flags = MF_STRING | (lpapp->config.strip_osd_enabled[i] ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(lpapp->hStripSubMenu, flags, (UINT_PTR)(IDT_STRIP_ENABLE_BASE + i), itemText);
    }

    for (int i = 0; i < nBus && i < MAX_BUS; i++) {
        wchar_t label[64] = {0};
        wchar_t itemText[96] = {0};
        GetChannelDisplayLabelW(lpapp, 1, i, label, 64);
        _snwprintf(itemText, 95, L"Bus %d  (%ls)", i, label);
        UINT flags = MF_STRING | (lpapp->config.bus_osd_enabled[i] ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(lpapp->hBusSubMenu, flags, (UINT_PTR)(IDT_BUS_ENABLE_BASE + i), itemText);
    }
}

static void SyncMenuCheckmarks(T_APP_CONTEXT *lpapp)
{
    if (!lpapp->systray_menu) return;

    UINT autoHideCmd = IDT_AUTOHIDE_5000;
    if (lpapp->config.auto_hide_ms == 0)          autoHideCmd = IDT_AUTOHIDE_NEVER;
    else if (lpapp->config.auto_hide_ms <= 2000)  autoHideCmd = IDT_AUTOHIDE_1500;
    else if (lpapp->config.auto_hide_ms <= 4000)  autoHideCmd = IDT_AUTOHIDE_3000;
    else if (lpapp->config.auto_hide_ms <= 7500)  autoHideCmd = IDT_AUTOHIDE_5000;
    else                                          autoHideCmd = IDT_AUTOHIDE_10000;
    CheckMenuRadioItem(lpapp->hAutoHideSubMenu, IDT_AUTOHIDE_1500, IDT_AUTOHIDE_NEVER,
                       autoHideCmd, MF_BYCOMMAND);

    UINT sizeCmd = IDT_SIZE_STANDARD;
    if (lpapp->config.size_preset == VMR_SIZE_COMPACT) sizeCmd = IDT_SIZE_COMPACT;
    else if (lpapp->config.size_preset == VMR_SIZE_LARGE) sizeCmd = IDT_SIZE_LARGE;
    CheckMenuRadioItem(lpapp->hSizeSubMenu, IDT_SIZE_COMPACT, IDT_SIZE_LARGE,
                       sizeCmd, MF_BYCOMMAND);

    UINT posCmd = (UINT)(IDT_POS_BOTTOM_RIGHT + lpapp->config.position_preset);
    CheckMenuRadioItem(lpapp->hPosSubMenu, IDT_POS_BOTTOM_RIGHT, IDT_POS_TOP_LEFT,
                       posCmd, MF_BYCOMMAND);

    UINT opCmd = IDT_OPACITY_90;
    if (lpapp->config.opacity_percent >= 95)      opCmd = IDT_OPACITY_100;
    else if (lpapp->config.opacity_percent >= 85) opCmd = IDT_OPACITY_90;
    else if (lpapp->config.opacity_percent >= 72) opCmd = IDT_OPACITY_80;
    else                                          opCmd = IDT_OPACITY_65;
    CheckMenuRadioItem(lpapp->hOpacitySubMenu, IDT_OPACITY_100, IDT_OPACITY_65,
                       opCmd, MF_BYCOMMAND);

    CheckMenuItem(lpapp->systray_menu, IDT_OPT_SHOW_DB,
                  MF_BYCOMMAND | (lpapp->config.show_db_value ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(lpapp->systray_menu, IDT_OPT_HIDE_VM_FG,
                  MF_BYCOMMAND | (lpapp->config.hide_when_vm_foreground ? MF_CHECKED : MF_UNCHECKED));

    lpapp->autostart_enabled = IsAutostartEnabled();
    CheckMenuItem(lpapp->systray_menu, IDT_OPT_AUTOSTART,
                  MF_BYCOMMAND | (lpapp->autostart_enabled ? MF_CHECKED : MF_UNCHECKED));
}

static void DetectVoicemeeterType(T_APP_CONTEXT *lpapp)
{
    long vmType = 0;
    long rep = iVMR.VBVMR_GetVoicemeeterType(&vmType);
    if (rep == 0 && lpapp->vbvmr_connect != vmType) {
        lpapp->vbvmr_connect = vmType;
        lpapp->nChangedDisplayed = 0;
        switch (vmType) {
            case 1:
                lpapp->vbvmr_nbStrip    = 3;
                lpapp->vbvmr_nbBus      = 2;
                lpapp->vbvmr_pBUSName   = G_szBUSNameList_v1;
                lpapp->vbvmr_pStripName = G_szStripNameList_v1;
                break;
            case 2:
                lpapp->vbvmr_nbStrip    = 5;
                lpapp->vbvmr_nbBus      = 5;
                lpapp->vbvmr_pBUSName   = G_szBUSNameList_v2;
                lpapp->vbvmr_pStripName = G_szStripNameList_v2;
                break;
            case 3:
                lpapp->vbvmr_nbStrip    = 8;
                lpapp->vbvmr_nbBus      = 8;
                lpapp->vbvmr_pBUSName   = G_szBUSNameList_v3;
                lpapp->vbvmr_pStripName = G_szStripNameList_v3;
                break;
            default:
                lpapp->vbvmr_nbStrip    = 0;
                lpapp->vbvmr_nbBus      = 0;
                lpapp->vbvmr_pBUSName   = NULL;
                lpapp->vbvmr_pStripName = NULL;
                break;
        }
        RebuildChannelSubMenus(lpapp);
    }
    UpdateOurParameters(lpapp);
}

/*--------------------------------------------------------------------------------*/
/*                       OSD Window Show / Hide / Geometry                        */
/*--------------------------------------------------------------------------------*/

static void ApplyWindowAppearance(T_APP_CONTEXT *lpapp, HWND hw, BOOL forceShow)
{
    lpapp->current_dpi = GetWindowDpi(hw);
    int winW = UI_WIN_DX, winH = UI_WIN_DY;
    VmrGetScaledWindowSize(lpapp->config.size_preset, lpapp->current_dpi, &winW, &winH);

    RECT wa = {0};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    VmrRect vWa = {wa.left, wa.top, wa.right, wa.bottom};

    int margin = VmrScaleDpi(20, lpapp->current_dpi);
    int x0 = 0, y0 = 0;
    VmrComputeWindowPos(&vWa, winW, winH, margin, lpapp->config.position_preset, &x0, &y0);

    BYTE alpha = VmrOpacityToAlpha(lpapp->config.opacity_percent);
    SetLayeredWindowAttributes(hw, 0, alpha, LWA_ALPHA);

    UINT flags = SWP_NOACTIVATE;
    if (forceShow) {
        flags |= SWP_SHOWWINDOW;
    }
    SetWindowPos(hw, HWND_TOPMOST, x0, y0, winW, winH, flags);
    if (forceShow) {
        lpapp->IsShown = 1;
    }
    if (lpapp->IsShown) {
        InvalidateRect(hw, NULL, FALSE);
    }
}

static void ShowOSDWindows(T_APP_CONTEXT *lpapp, HWND hw)
{
    if (lpapp->IsShown != 0) return;
    ApplyWindowAppearance(lpapp, hw, TRUE);
}

static void HideOSDWindows(T_APP_CONTEXT *lpapp, HWND hw)
{
    if (lpapp->IsShown == 0) return;
    ShowWindow(hw, SW_HIDE);
    lpapp->IsShown = 0;
}

static void ToggleOSDWindows(T_APP_CONTEXT *lpapp, HWND hw)
{
    if (lpapp->IsShown != 0) {
        HideOSDWindows(lpapp, hw);
    } else {
        lpapp->msCounter0 = GetTickCount();
        ShowOSDWindows(lpapp, hw);
    }
}

/*--------------------------------------------------------------------------------*/
/*                            Double-Buffered Paint                               */
/*--------------------------------------------------------------------------------*/

static void RenderOsdToDC(T_APP_CONTEXT *lpapp, HWND hw, HDC dc)
{
    RECT cr = {0};
    GetClientRect(hw, &cr);
    int clientW = cr.right - cr.left;
    int clientH = cr.bottom - cr.top;
    if (clientW <= 0 || clientH <= 0) return;

    int isBus = 0, idx = 0;
    int valid = VmrDecodeChange(lpapp->nChangedDisplayed,
                                lpapp->vbvmr_nbStrip, lpapp->vbvmr_nbBus,
                                &isBus, &idx);

    float dbVal = 0.0f;
    int isMuted = 0;
    wchar_t chanName[64] = L"VMR-OSD";

    if (valid) {
        GetChannelDisplayLabelW(lpapp, isBus, idx, chanName, 64);
        if (isBus) {
            dbVal   = lpapp->ch_state.bus_gain[idx];
            isMuted = VmrIsMuted(lpapp->ch_state.bus_mute[idx]);
        } else {
            dbVal   = lpapp->ch_state.strip_gain[idx];
            isMuted = VmrIsMuted(lpapp->ch_state.strip_mute[idx]);
        }
    }

    VmrLayout lay;
    VmrComputeLayout(clientW, clientH, dbVal, lpapp->config.show_db_value, &lay);

    HDC memDC = CreateCompatibleDC(dc);
    HBITMAP memBmp = CreateCompatibleBitmap(dc, clientW, clientH);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    FillRect(memDC, &cr, lpapp->cpb_bkg.brush);
    HPEN oldPen = (HPEN)SelectObject(memDC, lpapp->cpb_border.pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
    Rectangle(memDC, 0, 0, clientW, clientH);

    SetBkMode(memDC, TRANSPARENT);

    HFONT hFontHeader = CreateFontW(
        -lay.header_font_px, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HFONT hFontValue = CreateFontW(
        -lay.value_font_px, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HFONT hFontMute = CreateFontW(
        -lay.mute_font_px, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    HFONT oldFont = (HFONT)SelectObject(memDC, hFontHeader);
    SetTextColor(memDC, RGB(230, 236, 242));
    RECT rHdr = {lay.header_rect.left, lay.header_rect.top,
                 lay.header_rect.right, lay.header_rect.bottom};
    DrawTextW(memDC, chanName, -1, &rHdr,
              DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);

    SelectObject(memDC, GetStockObject(BLACK_PEN));
    SelectObject(memDC, lpapp->cpb_slider.brush);
    Rectangle(memDC, lay.track_rect.left, lay.track_rect.top,
              lay.track_rect.right, lay.track_rect.bottom);

    SelectObject(memDC, lpapp->cpb_zero_tick.pen);
    MoveToEx(memDC, lay.track_rect.left - 5, lay.zero_db_y, NULL);
    LineTo(memDC, lay.track_rect.left - 1, lay.zero_db_y);
    MoveToEx(memDC, lay.track_rect.right + 1, lay.zero_db_y, NULL);
    LineTo(memDC, lay.track_rect.right + 5, lay.zero_db_y);

    SelectObject(memDC, GetStockObject(BLACK_PEN));
    SelectObject(memDC, isMuted ? lpapp->cpb_cursor_mute.brush : lpapp->cpb_cursor_ok.brush);
    Rectangle(memDC, lay.cursor_rect.left, lay.cursor_rect.top,
              lay.cursor_rect.right, lay.cursor_rect.bottom);

    if (lpapp->config.show_db_value) {
        char dbStrA[32];
        wchar_t dbStrW[32] = {0};
        VmrFormatDb(dbVal, dbStrA, sizeof(dbStrA));
        MultiByteToWideChar(CP_UTF8, 0, dbStrA, -1, dbStrW, 32);

        SelectObject(memDC, hFontValue);
        SetTextColor(memDC, RGB(240, 245, 250));
        RECT rDb = {lay.db_rect.left, lay.db_rect.top,
                    lay.db_rect.right, lay.db_rect.bottom};
        DrawTextW(memDC, dbStrW, -1, &rDb, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    }

    SelectObject(memDC, hFontMute);
    RECT rMute = {lay.mute_rect.left, lay.mute_rect.top,
                  lay.mute_rect.right, lay.mute_rect.bottom};
    if (isMuted) {
        SetTextColor(memDC, RGB(255, 110, 110));
        DrawTextW(memDC, L"MUTE", -1, &rMute, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    } else {
        SetTextColor(memDC, RGB(115, 220, 155));
        DrawTextW(memDC, L"UNMUTE", -1, &rMute, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    }

    BitBlt(dc, 0, 0, clientW, clientH, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldFont);
    SelectObject(memDC, oldPen);
    SelectObject(memDC, oldBrush);
    SelectObject(memDC, oldBmp);
    DeleteObject(hFontHeader);
    DeleteObject(hFontValue);
    DeleteObject(hFontMute);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

/*--------------------------------------------------------------------------------*/
/*                              Menu Handling                                     */
/*--------------------------------------------------------------------------------*/

static void ShowContextMenu(T_APP_CONTEXT *lpapp, HWND hw)
{
    POINT po;
    GetCursorPos(&po);
    if (lpapp->vbvmr_connect != 0) {
        RebuildChannelSubMenus(lpapp);
    }
    SyncMenuCheckmarks(lpapp);

    SetForegroundWindow(hw);
    TrackPopupMenu(lpapp->systray_menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN,
                   po.x, po.y, 0, hw, NULL);
    PostMessageW(hw, WM_NULL, 0, 0);
}

static void ManageMenu(T_APP_CONTEXT *lpapp, HWND hw, WPARAM wparam)
{
    UINT cmd = LOWORD(wparam);
    switch (cmd) {
        case IDT_SYSTRAY_TOGGLE:
            ToggleOSDWindows(lpapp, hw);
            return;
        case IDT_SYSTRAY_SHOW:
            lpapp->msCounter0 = GetTickCount();
            ShowOSDWindows(lpapp, hw);
            return;
        case IDT_SYSTRAY_HIDE:
            HideOSDWindows(lpapp, hw);
            return;
        case IDT_SYSTRAY_CLOSE:
            DestroyWindow(hw);
            return;

        case IDT_AUTOHIDE_1500:  lpapp->config.auto_hide_ms = 1500;  SaveSettings(lpapp); return;
        case IDT_AUTOHIDE_3000:  lpapp->config.auto_hide_ms = 3000;  SaveSettings(lpapp); return;
        case IDT_AUTOHIDE_5000:  lpapp->config.auto_hide_ms = 5000;  SaveSettings(lpapp); return;
        case IDT_AUTOHIDE_10000: lpapp->config.auto_hide_ms = 10000; SaveSettings(lpapp); return;
        case IDT_AUTOHIDE_NEVER: lpapp->config.auto_hide_ms = 0;     SaveSettings(lpapp); return;

        case IDT_SIZE_COMPACT:
            lpapp->config.size_preset = VMR_SIZE_COMPACT;
            SaveSettings(lpapp);
            ApplyWindowAppearance(lpapp, hw, FALSE);
            return;
        case IDT_SIZE_STANDARD:
            lpapp->config.size_preset = VMR_SIZE_STANDARD;
            SaveSettings(lpapp);
            ApplyWindowAppearance(lpapp, hw, FALSE);
            return;
        case IDT_SIZE_LARGE:
            lpapp->config.size_preset = VMR_SIZE_LARGE;
            SaveSettings(lpapp);
            ApplyWindowAppearance(lpapp, hw, FALSE);
            return;

        case IDT_POS_BOTTOM_RIGHT:
        case IDT_POS_BOTTOM_LEFT:
        case IDT_POS_TOP_RIGHT:
        case IDT_POS_TOP_LEFT:
            lpapp->config.position_preset = (int)(cmd - IDT_POS_BOTTOM_RIGHT);
            SaveSettings(lpapp);
            ApplyWindowAppearance(lpapp, hw, FALSE);
            return;

        case IDT_OPACITY_100: lpapp->config.opacity_percent = 100; SaveSettings(lpapp); ApplyWindowAppearance(lpapp, hw, FALSE); return;
        case IDT_OPACITY_90:  lpapp->config.opacity_percent = 90;  SaveSettings(lpapp); ApplyWindowAppearance(lpapp, hw, FALSE); return;
        case IDT_OPACITY_80:  lpapp->config.opacity_percent = 80;  SaveSettings(lpapp); ApplyWindowAppearance(lpapp, hw, FALSE); return;
        case IDT_OPACITY_65:  lpapp->config.opacity_percent = 65;  SaveSettings(lpapp); ApplyWindowAppearance(lpapp, hw, FALSE); return;

        case IDT_OPT_SHOW_DB:
            lpapp->config.show_db_value = !lpapp->config.show_db_value;
            SaveSettings(lpapp);
            if (lpapp->IsShown) InvalidateRect(hw, NULL, FALSE);
            return;
        case IDT_OPT_HIDE_VM_FG:
            lpapp->config.hide_when_vm_foreground = !lpapp->config.hide_when_vm_foreground;
            SaveSettings(lpapp);
            return;
        case IDT_OPT_AUTOSTART:
            SetAutostartEnabled(!IsAutostartEnabled());
            lpapp->autostart_enabled = IsAutostartEnabled();
            return;
    }

    if (cmd >= IDT_STRIP_ENABLE_BASE && cmd < IDT_STRIP_ENABLE_BASE + MAX_STRIP) {
        int idx = (int)(cmd - IDT_STRIP_ENABLE_BASE);
        lpapp->config.strip_osd_enabled[idx] = !lpapp->config.strip_osd_enabled[idx];
        SaveSettings(lpapp);
        CheckMenuItem(lpapp->hStripSubMenu, cmd,
                      MF_BYCOMMAND | (lpapp->config.strip_osd_enabled[idx] ? MF_CHECKED : MF_UNCHECKED));
        return;
    }

    if (cmd >= IDT_BUS_ENABLE_BASE && cmd < IDT_BUS_ENABLE_BASE + MAX_BUS) {
        int idx = (int)(cmd - IDT_BUS_ENABLE_BASE);
        lpapp->config.bus_osd_enabled[idx] = !lpapp->config.bus_osd_enabled[idx];
        SaveSettings(lpapp);
        CheckMenuItem(lpapp->hBusSubMenu, cmd,
                      MF_BYCOMMAND | (lpapp->config.bus_osd_enabled[idx] ? MF_CHECKED : MF_UNCHECKED));
        return;
    }
}

/*--------------------------------------------------------------------------------*/
/*                           Init / End Software                                  */
/*--------------------------------------------------------------------------------*/

static void EndSoftware(T_APP_CONTEXT *lpapp)
{
    if (lpapp->vmr_logged_in && iVMR.VBVMR_Logout) {
        iVMR.VBVMR_Logout();
        lpapp->vmr_logged_in = 0;
    }
    if (G_H_Module) {
        FreeLibrary(G_H_Module);
        G_H_Module = NULL;
        memset(&iVMR, 0, sizeof(T_VBVMR_INTERFACE));
    }

    DestroyColorPenBrush(&lpapp->cpb_bkg);
    DestroyColorPenBrush(&lpapp->cpb_border);
    DestroyColorPenBrush(&lpapp->cpb_slider);
    DestroyColorPenBrush(&lpapp->cpb_cursor_ok);
    DestroyColorPenBrush(&lpapp->cpb_cursor_mute);
    DestroyColorPenBrush(&lpapp->cpb_zero_tick);

    if (lpapp->systray_menu) {
        DestroyMenu(lpapp->systray_menu);
        lpapp->systray_menu     = NULL;
        lpapp->hStripSubMenu    = NULL;
        lpapp->hBusSubMenu      = NULL;
        lpapp->hAutoHideSubMenu = NULL;
        lpapp->hSizeSubMenu     = NULL;
        lpapp->hPosSubMenu      = NULL;
        lpapp->hOpacitySubMenu  = NULL;
    }
}

static BOOL InitSoftware(T_APP_CONTEXT *lpapp, HWND hw)
{
    const wchar_t *szTitle = L"VMR-OSD Init Error";
    lpapp->hwnd_MainWindow = hw;
    lpapp->current_dpi = GetWindowDpi(hw);

    CreateColorPenBrush(&lpapp->cpb_bkg,         RGB(18, 30, 40));
    CreateColorPenBrush(&lpapp->cpb_border,      RGB(58, 78, 96));
    CreateColorPenBrush(&lpapp->cpb_slider,      RGB(44, 61, 77));
    CreateColorPenBrush(&lpapp->cpb_cursor_ok,   RGB(110, 196, 152));
    CreateColorPenBrush(&lpapp->cpb_cursor_mute, RGB(225, 92, 92));
    CreateColorPenBrush(&lpapp->cpb_zero_tick,   RGB(145, 165, 180));

    LoadSettings(lpapp);

    lpapp->systray_menu     = CreatePopupMenu();
    lpapp->hStripSubMenu    = CreatePopupMenu();
    lpapp->hBusSubMenu      = CreatePopupMenu();
    lpapp->hAutoHideSubMenu = CreatePopupMenu();
    lpapp->hSizeSubMenu     = CreatePopupMenu();
    lpapp->hPosSubMenu      = CreatePopupMenu();
    lpapp->hOpacitySubMenu  = CreatePopupMenu();

    AppendMenuW(lpapp->hAutoHideSubMenu, MF_STRING, IDT_AUTOHIDE_1500,  L"1.5 Seconds");
    AppendMenuW(lpapp->hAutoHideSubMenu, MF_STRING, IDT_AUTOHIDE_3000,  L"3 Seconds");
    AppendMenuW(lpapp->hAutoHideSubMenu, MF_STRING, IDT_AUTOHIDE_5000,  L"5 Seconds");
    AppendMenuW(lpapp->hAutoHideSubMenu, MF_STRING, IDT_AUTOHIDE_10000, L"10 Seconds");
    AppendMenuW(lpapp->hAutoHideSubMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(lpapp->hAutoHideSubMenu, MF_STRING, IDT_AUTOHIDE_NEVER, L"Never Auto-Hide");

    AppendMenuW(lpapp->hSizeSubMenu, MF_STRING, IDT_SIZE_COMPACT,  L"Compact (88x240)");
    AppendMenuW(lpapp->hSizeSubMenu, MF_STRING, IDT_SIZE_STANDARD, L"Standard (108x300)");
    AppendMenuW(lpapp->hSizeSubMenu, MF_STRING, IDT_SIZE_LARGE,    L"Large (132x360)");

    AppendMenuW(lpapp->hPosSubMenu, MF_STRING, IDT_POS_BOTTOM_RIGHT, L"Bottom-Right");
    AppendMenuW(lpapp->hPosSubMenu, MF_STRING, IDT_POS_BOTTOM_LEFT,  L"Bottom-Left");
    AppendMenuW(lpapp->hPosSubMenu, MF_STRING, IDT_POS_TOP_RIGHT,    L"Top-Right");
    AppendMenuW(lpapp->hPosSubMenu, MF_STRING, IDT_POS_TOP_LEFT,     L"Top-Left");

    AppendMenuW(lpapp->hOpacitySubMenu, MF_STRING, IDT_OPACITY_100, L"100% (Opaque)");
    AppendMenuW(lpapp->hOpacitySubMenu, MF_STRING, IDT_OPACITY_90,  L"90%");
    AppendMenuW(lpapp->hOpacitySubMenu, MF_STRING, IDT_OPACITY_80,  L"80%");
    AppendMenuW(lpapp->hOpacitySubMenu, MF_STRING, IDT_OPACITY_65,  L"65%");

    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_SYSTRAY_SHOW, L"Show OSD");
    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_SYSTRAY_HIDE, L"Hide OSD");
    AppendMenuW(lpapp->systray_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hStripSubMenu, L"Strip OSD");
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hBusSubMenu,   L"Bus OSD");
    AppendMenuW(lpapp->systray_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hAutoHideSubMenu, L"Auto-Hide Delay");
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hSizeSubMenu,     L"Window Size");
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hPosSubMenu,      L"Position");
    AppendMenuW(lpapp->systray_menu, MF_POPUP, (UINT_PTR)lpapp->hOpacitySubMenu,  L"Opacity");
    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_OPT_SHOW_DB,    L"Show dB Value");
    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_OPT_HIDE_VM_FG, L"Hide When Voicemeeter Focused");
    AppendMenuW(lpapp->systray_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_OPT_AUTOSTART, L"Start with Windows");
    AppendMenuW(lpapp->systray_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(lpapp->systray_menu, MF_STRING, IDT_SYSTRAY_CLOSE, L"Exit VMR-OSD");

    RebuildChannelSubMenus(lpapp);
    SyncMenuCheckmarks(lpapp);

    long rep = InitializeDLLInterfaces();
    if (rep < 0) {
        if (rep == -100) {
            MessageBoxW(hw, L"Voicemeeter is not installed.", szTitle,
                        MB_APPLMODAL | MB_OK | MB_ICONERROR);
        } else {
            MessageBoxW(hw, L"Failed to link to VoicemeeterRemote DLL.", szTitle,
                        MB_APPLMODAL | MB_OK | MB_ICONERROR);
        }
        EndSoftware(lpapp);
        return FALSE;
    }

    rep = iVMR.VBVMR_Login();
    if (rep < 0) {
        MessageBoxW(hw, L"Failed to log in to Voicemeeter Remote API.", szTitle,
                    MB_APPLMODAL | MB_OK | MB_ICONERROR);
        EndSoftware(lpapp);
        return FALSE;
    }
    lpapp->vmr_logged_in = 1;

    if (iVMR.VBVMR_IsParametersDirty() >= 0) {
        DetectVoicemeeterType(lpapp);
    } else {
        lpapp->vbvmr_connect = 0;
    }

    ApplyWindowAppearance(lpapp, hw, FALSE);
    return TRUE;
}

/*--------------------------------------------------------------------------------*/
/*                              Window Procedure                                  */
/*--------------------------------------------------------------------------------*/

#define MYTIMERID 16489

static LRESULT CALLBACK MainWindowManageEvent(HWND hw, UINT msg, WPARAM wparam, LPARAM lparam)
{
    T_APP_CONTEXT *lpapp = &G_MainAppCtx;

    if (msg != 0 && msg == lpapp->wmTaskbarCreated) {
        TrayAddIcon(hw, SYSTRAY_ID, lpapp->hTrayIcon, L"VMR-OSD");
        return 0;
    }

    switch (msg) {
        case WM_CREATE:
            if (!InitSoftware(lpapp, hw)) {
                return -1;
            }
            lpapp->wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
            lpapp->hTrayIcon = LoadIconW(lpapp->hinstance, MAKEINTRESOURCEW(100));
            lpapp->wTimer = SetTimer(hw, MYTIMERID, 50, NULL);
            lpapp->msCounter0 = GetTickCount();
            lpapp->msCurrent  = lpapp->msCounter0;
            TrayAddIcon(hw, SYSTRAY_ID, lpapp->hTrayIcon, L"VMR-OSD");
            return 0;

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            lpapp->msCounter0 = GetTickCount();
            ShowContextMenu(lpapp, hw);
            return 0;

        case WM_COMMAND:
            ManageMenu(lpapp, hw, wparam);
            return 0;

        case SYSTRAY_ID:
            switch (LOWORD(lparam)) {
                case WM_LBUTTONUP:
                    ToggleOSDWindows(lpapp, hw);
                    break;
                case WM_RBUTTONUP:
                    ShowContextMenu(lpapp, hw);
                    break;
            }
            return 0;

        case WM_TIMER:
            if (wparam == MYTIMERID) {
                lpapp->msCurrent = GetTickCount();
                long rep = iVMR.VBVMR_IsParametersDirty();
                if (rep >= 0) {
                    if (lpapp->vbvmr_connect == 0) {
                        DetectVoicemeeterType(lpapp);
                    }
                    if (rep == 1) {
                        long nChange = UpdateOurParameters(lpapp);
                        if (nChange != 0) {
                            lpapp->nChangedDisplayed = nChange;
                            BOOL vmOnTop = lpapp->config.hide_when_vm_foreground
                                ? IsVoicemeeterOnTopScreen()
                                : FALSE;
                            if (!vmOnTop) {
                                lpapp->msCounter0 = lpapp->msCurrent;
                                ShowOSDWindows(lpapp, hw);
                            }
                            if (lpapp->IsShown) {
                                InvalidateRect(hw, NULL, FALSE);
                            }
                        }
                    } else if (lpapp->IsShown) {
                        if (VmrShouldAutoHide((uint32_t)lpapp->msCurrent,
                                              (uint32_t)lpapp->msCounter0,
                                              lpapp->config.auto_hide_ms)) {
                            HideOSDWindows(lpapp, hw);
                        }
                    }
                } else if (lpapp->vbvmr_connect != 0) {
                    lpapp->vbvmr_connect    = 0;
                    lpapp->vbvmr_nbBus      = 0;
                    lpapp->vbvmr_nbStrip    = 0;
                    lpapp->vbvmr_pBUSName   = NULL;
                    lpapp->vbvmr_pStripName = NULL;
                    HideOSDWindows(lpapp, hw);
                }
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hw, &ps);
            RenderOsdToDC(lpapp, hw, dc);
            EndPaint(hw, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_DPICHANGED:
            ApplyWindowAppearance(lpapp, hw, FALSE);
            return 0;

        case WM_CLOSE:
            DestroyWindow(hw);
            return 0;

        case WM_DESTROY:
            if (lpapp->wTimer != 0) {
                KillTimer(hw, lpapp->wTimer);
                lpapp->wTimer = 0;
            }
            TrayDelIcon(hw, SYSTRAY_ID);
            EndSoftware(lpapp);
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hw, msg, wparam, lparam);
    }
}

/*--------------------------------------------------------------------------------*/
/*                                 Entry Point                                    */
/*--------------------------------------------------------------------------------*/

int APIENTRY WinMain(HINSTANCE handle_app, HINSTANCE handle_prev,
                     LPSTR param, int com_show)
{
    (void)handle_prev;
    (void)param;
    (void)com_show;

    HANDLE hMutex = CreateMutexW(NULL, FALSE, L"Local\\VMR_OSD_SingleInstance_Mutex");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0;
    }

    memset(&G_MainAppCtx, 0, sizeof(G_MainAppCtx));
    G_MainAppCtx.hinstance = handle_app;

    InitDynamicUser32Apis();

    const wchar_t szWindowClassName[] = L"VBAudio0Example0OSD0MainWindowClass";
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = MainWindowManageEvent;
    wc.hInstance     = handle_app;
    wc.hIcon         = LoadIconW(handle_app, MAKEINTRESOURCEW(100));
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = szWindowClassName;

    ATOM regClassAtom = RegisterClassW(&wc);
    if (regClassAtom == 0) {
        MessageBoxW(NULL, L"Failed to register main window class.", L"VMR-OSD",
                    MB_APPLMODAL | MB_OK | MB_ICONERROR);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    DWORD styleEx = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED;
    DWORD style   = WS_POPUP;

    HWND hh = NULL;
    if (G_pCreateWindowInBand != NULL) {
        hh = G_pCreateWindowInBand(styleEx, regClassAtom, SZPUBLICNAMEW, style,
                                   CW_USEDEFAULT, CW_USEDEFAULT, UI_WIN_DX, UI_WIN_DY,
                                   NULL, NULL, handle_app, NULL, 1);
    }
    if (hh == NULL) {
        hh = CreateWindowExW(styleEx, szWindowClassName, SZPUBLICNAMEW, style,
                             CW_USEDEFAULT, CW_USEDEFAULT, UI_WIN_DX, UI_WIN_DY,
                             NULL, NULL, handle_app, NULL);
    }

    if (hh == NULL) {
        MessageBoxW(NULL, L"Failed to create OSD window.", L"VMR-OSD",
                    MB_APPLMODAL | MB_OK | MB_ICONERROR);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    ShowWindow(hh, SW_HIDE);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hMutex) CloseHandle(hMutex);
    return (int)msg.wParam;
}
