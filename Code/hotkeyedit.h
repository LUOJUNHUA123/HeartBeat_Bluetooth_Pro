#ifndef HOTKEYEDIT_H
#define HOTKEYEDIT_H

// ============================================================================
//  hotkeyedit.h  ——  热键录制输入框
//
//  点进来即进入录制态（占位文字提示），按下带修饰键的组合键即记录：
//  · 单独的修饰键 / 无修饰键的普通键 / Esc 都不算有效组合
//  · 主键取 Windows 虚拟键码（QKeyEvent::nativeVirtualKey），与钩子同一套编码
//  · 录制成功会 emit hotkeyChanged(mods, vk)
// ============================================================================

#include <QLineEdit>

class QFocusEvent;
class QKeyEvent;

class HotkeyEdit : public QLineEdit
{
    Q_OBJECT
public:
    explicit HotkeyEdit(QWidget *parent = nullptr);

    void setHotkey(quint32 mods, quint32 vk);
    quint32 hotkeyMods() const { return m_mods; }
    quint32 hotkeyVk() const { return m_vk; }

signals:
    void hotkeyChanged(quint32 mods, quint32 vk);
    void recordingFinished();

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;

private:
    void updateText();
    quint32 m_mods = 0;
    quint32 m_vk = 0;
    bool    m_recording = false;
};

#endif // HOTKEYEDIT_H
