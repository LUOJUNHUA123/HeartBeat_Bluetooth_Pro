#include "hotkeyedit.h"
#include "hotkeyfilter.h"

#include <QKeyEvent>
#include <QFocusEvent>

HotkeyEdit::HotkeyEdit(QWidget *parent)
    : QLineEdit(parent)
{
    setReadOnly(true);
    setCursor(Qt::PointingHandCursor);
    setAlignment(Qt::AlignCenter);
    setMaximumWidth(150);
    setMinimumWidth(130);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip(QStringLiteral("点一下，然后按下你想要的组合键（至少要带 Ctrl / Alt / Shift 之一）"));
}

void HotkeyEdit::setHotkey(quint32 mods, quint32 vk)
{
    m_mods = mods;
    m_vk = vk;
    updateText();
}

void HotkeyEdit::updateText()
{
    if (m_recording) {
        setText(QStringLiteral("按下组合键…"));
        return;
    }
    setText(m_vk ? hotkeyText(m_mods, m_vk) : QStringLiteral("未设置"));
}

void HotkeyEdit::focusInEvent(QFocusEvent *e)
{
    QLineEdit::focusInEvent(e);
    m_recording = true;
    updateText();
}

void HotkeyEdit::focusOutEvent(QFocusEvent *e)
{
    QLineEdit::focusOutEvent(e);
    if (m_recording) {
        m_recording = false;
        updateText();
        emit recordingFinished();
    }
}

void HotkeyEdit::keyPressEvent(QKeyEvent *e)
{
    if (!m_recording) {
        QLineEdit::keyPressEvent(e);
        return;
    }

    if (e->key() == Qt::Key_Escape) {
        m_recording = false;
        updateText();
        clearFocus();
        emit recordingFinished();
        return;
    }

    // 单独的修饰键不算
    if (e->key() == Qt::Key_Control || e->key() == Qt::Key_Alt
        || e->key() == Qt::Key_Shift || e->key() == Qt::Key_Meta
        || e->key() == Qt::Key_AltGr) {
        e->accept();
        return;
    }

    quint32 mods = 0;
    const Qt::KeyboardModifiers m = e->modifiers();
    if (m & Qt::ControlModifier) mods |= HotkeyConst::ModControl;
    if (m & Qt::AltModifier)     mods |= HotkeyConst::ModAlt;
    if (m & Qt::ShiftModifier)   mods |= HotkeyConst::ModShift;

    const quint32 vk = static_cast<quint32>(e->nativeVirtualKey());

    if (mods == 0 || vk == 0) {
        setText(QStringLiteral("要带修饰键"));
        e->accept();
        return;
    }

    m_mods = mods;
    m_vk = vk;
    m_recording = false;
    updateText();
    emit hotkeyChanged(m_mods, m_vk);
    emit recordingFinished();
    clearFocus();
    e->accept();
}
