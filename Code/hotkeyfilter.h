#ifndef HOTKEYFILTER_H
#define HOTKEYFILTER_H

// ============================================================================
//  hotkeyfilter.h  ——  全局热键（游戏里无需切出即可控制悬浮窗）
//
//  实现方式：Windows 低级键盘钩子 WH_KEYBOARD_LL。
//  · 不占用系统热键槽位，组合键被别的软件注册了也照样能用
//  · 组合键完全可配置（HotkeyBinding 列表，主界面里录制）
//  · 只观察不吞键（CallNextHookEx 照常下发），游戏输入零干扰
//
//  非 Windows 平台 installKeyboardHook() 返回 false，程序照常运行。
// ============================================================================

#include <QObject>
#include <QList>
#include <QString>
#include <QAbstractNativeEventFilter>

namespace HotkeyConst {
// 与 windows.h 中 MOD_* 保持一致，header 不引 windows.h
constexpr unsigned int ModAlt     = 0x0001;
constexpr unsigned int ModControl = 0x0002;
constexpr unsigned int ModShift   = 0x0004;

constexpr int IdToggleVisible = 0x4201;  // 显示/隐藏
constexpr int IdToggleLock    = 0x4202;  // 锁定(穿透)/解锁
}

// 一条热键绑定：功能 id + 主键虚拟码 + 修饰键位掩码
struct HotkeyBinding
{
    int     id   = 0;
    quint32 vk   = 0;   // Windows 虚拟键码，如 'L' = 0x4C
    quint32 mods = 0;   // HotkeyConst::Mod* 的组合

    bool operator==(const HotkeyBinding &o) const
    { return id == o.id && vk == o.vk && mods == o.mods; }
};

// ---- 虚拟键码 ↔ 显示文本 ------------------------------------------------
QString hotkeyText(quint32 mods, quint32 vk);
quint32 hotkeyVkFromText(const QString &text, quint32 *modsOut = nullptr);
// 默认绑定：Ctrl+Alt+L 锁定、Ctrl+Alt+H 显隐
QList<HotkeyBinding> defaultHotkeyBindings();

class HotkeyFilter : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    explicit HotkeyFilter(QObject *parent = nullptr);
    ~HotkeyFilter() override;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

    // ---- 可配置绑定 ----
    void setBindings(const QList<HotkeyBinding> &list);
    QList<HotkeyBinding> bindings() const { return m_bindings; }

    // ---- 低级键盘钩子 ----
    bool installKeyboardHook();
    void uninstallKeyboardHook();
    bool hookActive() const { return m_hookInstalled; }

signals:
    void hotkeyPressed(int id);

private:
    QList<HotkeyBinding> m_bindings;
    bool                 m_hookInstalled = false;
};

#endif // HOTKEYFILTER_H
