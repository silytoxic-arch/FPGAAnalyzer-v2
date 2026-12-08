#pragma once

#include <QGuiApplication>
#include <QWidget>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fpga::gui {

// Synchronizes the native Windows 10/11 title bar color (light/dark) with the
// application's appearance mode via DWMWA_USE_IMMERSIVE_DARK_MODE.
inline void applyNativeWindowTheme(QWidget* widget, bool dark) {
#ifdef _WIN32
    if (!widget || !widget->isWindow()) return;
    if (QGuiApplication::platformName() != QLatin1String("windows")) return;
    const auto hwnd = reinterpret_cast<HWND>(widget->winId());
    if (!hwnd) return;
    HMODULE dwmapi = GetModuleHandleW(L"dwmapi.dll");
    if (!dwmapi) dwmapi = LoadLibraryW(L"dwmapi.dll");
    if (!dwmapi) return;
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto setAttr = reinterpret_cast<DwmSetWindowAttributeFn>(
        GetProcAddress(dwmapi, "DwmSetWindowAttribute"));
    if (!setAttr) return;
    const BOOL useDark = dark ? TRUE : FALSE;
    // Attribute 20: Windows 10 20H1+ / Windows 11; attribute 19: Windows 10 1903/1909 fallback.
    constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
    constexpr DWORD kDwmwaUseImmersiveDarkModeLegacy = 19;
    if (FAILED(setAttr(hwnd, kDwmwaUseImmersiveDarkMode, &useDark, sizeof(useDark)))) {
        setAttr(hwnd, kDwmwaUseImmersiveDarkModeLegacy, &useDark, sizeof(useDark));
    }
#else
    static_cast<void>(widget);
    static_cast<void>(dark);
#endif
}

} // namespace fpga::gui
