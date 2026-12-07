#ifndef WINOVERLAY_H
#define WINOVERLAY_H

// ============================================================================
//  winoverlay.h  ——  Windows 悬浮层底层能力（解决「抢界面 / 全屏不可用」）
//
//  三个核心能力：
//    1) setClickThrough —— 鼠标穿透 + 不抢焦点，鼠标滑过不再把游戏切出去
//    2) foregroundIsFullscreen —— 判断前台是不是全屏游戏
//    3) forceBorderlessFullscreen —— 把独占全屏游戏改成无边框全屏，好叠加
//
//  用 void* 表示 HWND，头文件不引 windows.h，避免污染其它编译单元。
// ============================================================================

#include <QString>

namespace WinOverlay {

// 切换鼠标穿透：on=true 时窗口对鼠标完全透明且不激活（游戏叠加用）。
void setClickThrough(void *hwnd, bool on);

// 让悬浮窗不出现在 Alt-Tab / 任务栏，并禁止被激活（初始化时调用一次即可）。
void makeOverlayWindow(void *hwnd);

// 前台窗口是否是一个（几乎）铺满整屏的窗口。selfHwnd 会被排除。
bool foregroundIsFullscreen(void *selfHwnd = nullptr);

// 把当前前台全屏窗口去掉标题栏与边框，铺满所在显示器（无边框全屏）。
// 返回是否执行成功。
bool forceBorderlessFullscreen();

// 当前前台窗口标题（用于在界面上告诉用户"已处理哪个游戏"）。
QString foregroundWindowTitle();

} // namespace WinOverlay

#endif // WINOVERLAY_H
