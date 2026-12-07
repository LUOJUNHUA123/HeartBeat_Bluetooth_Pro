#include "winoverlay.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace WinOverlay {

void makeOverlayWindow(void *hwndRaw)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(hwndRaw);
    if (!hwnd)
        return;
    LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
    // 工具窗口（不进任务栏/Alt-Tab）+ 分层 + 不激活
    ex |= WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE;
    SetWindowLongPtr(hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
#else
    Q_UNUSED(hwndRaw)
#endif
}

void setClickThrough(void *hwndRaw, bool on)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(hwndRaw);
    if (!hwnd)
        return;
    LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);

    if (on) {
        // 穿透：完全不吃鼠标、不激活
        ex |= (WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
    } else {
        // 编辑模式：可以接收鼠标拖动/点击，但仍然不激活、不进任务栏
        ex &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
        ex |= (WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
    }
    SetWindowLongPtr(hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
#else
    Q_UNUSED(hwndRaw)
    Q_UNUSED(on)
#endif
}

bool foregroundIsFullscreen(void *selfHwndRaw)
{
#ifdef Q_OS_WIN
    HWND hwnd = GetForegroundWindow();
    if (!hwnd)
        return false;
    if (selfHwndRaw && hwnd == reinterpret_cast<HWND>(selfHwndRaw))
        return false;

    RECT r;
    if (!GetWindowRect(hwnd, &r))
        return false;

    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(MONITORINFO);
    if (!GetMonitorInfo(mon, &mi))
        return false;

    const RECT &m = mi.rcMonitor;
    return (r.left <= m.left && r.top <= m.top &&
            r.right >= m.right && r.bottom >= m.bottom);
#else
    Q_UNUSED(selfHwndRaw)
    return false;
#endif
}

bool forceBorderlessFullscreen()
{
#ifdef Q_OS_WIN
    HWND hwnd = GetForegroundWindow();
    if (!hwnd)
        return false;

    // 不处理自己的窗口
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId())
        return false;

    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(MONITORINFO);
    if (!GetMonitorInfo(mon, &mi))
        return false;

    LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
    style |= (WS_POPUP | WS_VISIBLE);
    SetWindowLongPtr(hwnd, GWL_STYLE, style);

    const RECT &m = mi.rcMonitor;
    SetWindowPos(hwnd, HWND_TOP,
                 m.left, m.top,
                 m.right - m.left, m.bottom - m.top,
                 SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    return true;
#else
    return false;
#endif
}

QString foregroundWindowTitle()
{
#ifdef Q_OS_WIN
    HWND hwnd = GetForegroundWindow();
    if (!hwnd)
        return QString();
    wchar_t buf[512] = {0};
    int n = GetWindowTextW(hwnd, buf, 512);
    if (n <= 0)
        return QString();
    return QString::fromWCharArray(buf, n);
#else
    return QString();
#endif
}

} // namespace WinOverlay
