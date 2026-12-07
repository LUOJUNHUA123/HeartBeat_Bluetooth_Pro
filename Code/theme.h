#ifndef THEME_H
#define THEME_H

// ============================================================================
//  theme.h  ——  全局配色与样式表
//  深色科技风：暗底 + 青绿主色，长时间盯心率不刺眼，适合游戏场景叠加。
// ============================================================================

#include <QString>
#include <QVector>
#include <QPair>

namespace Theme {

// ---- 界面的日间 / 夜间模式（只影响主界面与向导，悬浮窗始终透明叠在游戏上）----
enum class Mode { Dark, Light };

inline Mode &modeRef()
{
    static Mode m = Mode::Dark;
    return m;
}
inline Mode mode()            { return modeRef(); }
inline void setMode(Mode m)   { modeRef() = m; }
inline bool isDark()          { return modeRef() == Mode::Dark; }

// ---- 调色板（十六进制字符串，QSS 与 QColor 通用）----
inline const char *BG0        = "#0B0E13";  // 窗口底色
inline const char *BG1        = "#11151D";  // 次级底色
inline const char *CARD       = "#161B25";  // 卡片
inline const char *CARD_HOVER = "#1C2230";
inline const char *BORDER     = "#232B3A";
inline const char *TEXT       = "#E8EEF7";  // 主文字
inline const char *TEXT_DIM   = "#8A97AB";  // 次要文字
inline const char *ACCENT     = "#33D6C0";  // 主色（青绿）
inline const char *ACCENT_DIM = "#1F8F80";
inline const char *DANGER     = "#FF5C6C";

// ---- 全局样式表 ----
// 深色是主模板；浅色把下面这张映射表逐条替换即可，不用维护两份 QSS。
inline QString styleSheet(Mode m)
{
    QString qss = QStringLiteral(R"QSS(
* {
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI", "PingFang SC", sans-serif;
}
QWidget { color: #E8EEF7; }
QMainWindow, QDialog, QWizard, QWizardPage { background: #0B0E13; }

/* 滚动区：不要白底，滚动条做成细的深色 */
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical {
    background: transparent; width: 10px; margin: 2px 0;
}
QScrollBar::handle:vertical {
    background: #2C3648; border-radius: 5px; min-height: 28px;
}
QScrollBar::handle:vertical:hover { background: #3A4760; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }

QFrame#Card {
    background: #161B25;
    border: 1px solid #232B3A;
    border-radius: 14px;
}
QFrame#Card:hover { border-color: #2C3849; }

QLabel { background: transparent; }
QLabel#Title       { font-size: 21px; font-weight: 700; color: #E8EEF7; }
QLabel#Subtitle    { font-size: 12px; color: #8A97AB; }
QLabel#SectionLabel{ font-size: 12px; font-weight: 600; color: #AEBACB; letter-spacing: 1px; }
QLabel#Hint        { font-size: 12px; color: #8A97AB; }

QPushButton {
    background: #1C2230;
    border: 1px solid #2C3648;
    border-radius: 10px;
    padding: 9px 16px;
    font-size: 13px;
    color: #E8EEF7;
}
QPushButton:hover   { background: #232C3E; border-color: #3A4760; }
QPushButton:pressed { background: #151A24; }
QPushButton:disabled{ color: #5A6578; background: #141922; border-color: #1E2531; }

QPushButton#Primary {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2AD0B6, stop:1 #23B7C9);
    border: none;
    color: #06231E;
    font-weight: 700;
}
QPushButton#Primary:hover   { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #3AE0C6, stop:1 #2FC7D9); }
QPushButton#Primary:pressed { background: #21BBA5; }
QPushButton#Primary:disabled{ background: #1B2A2E; color: #4E6663; }

QPushButton#Ghost {
    background: transparent;
    border: 1px solid #2C3648;
    color: #AEBACB;
}
QPushButton#Ghost:hover { background: #161B25; border-color: #3A4760; color: #E8EEF7; }

QLineEdit {
    background: #10151E;
    border: 1px solid #2C3648;
    border-radius: 10px;
    padding: 8px 10px;
    color: #E8EEF7;
    selection-background-color: #1F8F80;
    selection-color: #EAFBFF;
}
QLineEdit:hover { border-color: #3A4760; }
QLineEdit:focus { border-color: #33D6C0; }
QLineEdit:read-only { color: #D6DFEC; }

QComboBox {
    background: #10151E;
    border: 1px solid #2C3648;
    border-radius: 10px;
    padding: 9px 12px;
    min-height: 18px;
}
QComboBox:hover { border-color: #3A4760; }
QComboBox:focus { border-color: #33D6C0; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox::down-arrow {
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid #8A97AB;
    width: 0; height: 0;
    margin-right: 8px;
}
QComboBox QAbstractItemView {
    background: #141A24;
    border: 1px solid #2C3648;
    border-radius: 8px;
    selection-background-color: #1F8F80;
    selection-color: #EAFBFF;
    outline: 0;
    padding: 4px;
}

QProgressBar {
    background: #10151E;
    border: 1px solid #222B3A;
    border-radius: 7px;
    max-height: 12px;
    text-align: center;
    color: transparent;
}
QProgressBar::chunk {
    border-radius: 6px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2AD0B6, stop:1 #35B0FF);
}

QStatusBar { background: #0B0E13; color: #8A97AB; }
QStatusBar::item { border: none; }

QToolTip {
    background: #161B25; color: #E8EEF7;
    border: 1px solid #2C3648; border-radius: 6px; padding: 4px 8px;
}

QMenu {
    background: #141A24; border: 1px solid #2C3648; border-radius: 8px; padding: 6px;
}
QMenu::item { padding: 7px 22px; border-radius: 6px; color: #D6DFEC; }
QMenu::item:selected { background: #1F8F80; color: #EAFBFF; }
QMenu::separator { height: 1px; background: #232B3A; margin: 5px 8px; }

QCheckBox { color: #C6D0DE; spacing: 8px; }
QCheckBox::indicator {
    width: 16px; height: 16px; border-radius: 5px;
    border: 1px solid #3A4760; background: #10151E;
}
QCheckBox::indicator:checked {
    background: #2AD0B6; border-color: #2AD0B6;
}

QSlider { background: transparent; }
QSlider::groove:horizontal {
    height: 4px; background: #202A38; border-radius: 2px;
}
QSlider::sub-page:horizontal {
    background: #2AD0B6; border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #E8EEF7;
    width: 13px; margin: -6px 0; border-radius: 7px;
}
QSlider::handle:horizontal:hover { background: #33D6C0; }
)QSS");

    if (m == Mode::Dark)
        return qss;

    // 深色值 → 浅色值（整串 6 位色码，互不包含，替换顺序无关）
    static const QVector<QPair<const char *, const char *>> lightMap = {
        { "#0B0E13", "#F3F6FB" },   // 窗口底
        { "#11151D", "#FFFFFF" },
        { "#161B25", "#FFFFFF" },   // 卡片
        { "#1C2230", "#EFF4FA" },   // 按钮
        { "#232B3A", "#E1E7F1" },   // 边框
        { "#E8EEF7", "#18222F" },   // 主文字
        { "#8A97AB", "#6A7A90" },   // 次文字
        { "#33D6C0", "#0EA391" },   // 主色（浅底上压深）
        { "#1F8F80", "#0C8577" },
        { "#FF5C6C", "#DD4355" },
        { "#10151E", "#F7FAFD" },   // 输入框
        { "#141A24", "#FFFFFF" },   // 菜单
        { "#2C3648", "#D3DCE8" },
        { "#3A4760", "#B3C1D4" },
        { "#232C3E", "#E6EDF7" },   // hover
        { "#151A24", "#E3EBF5" },   // pressed
        { "#5A6578", "#98A6B8" },   // 禁用文字
        { "#141922", "#EEF3F9" },
        { "#1E2531", "#E1E7F1" },
        { "#1B2A2E", "#E6F4F1" },
        { "#4E6663", "#4C8B85" },
        { "#AEBACB", "#46566C" },   // 强调次文字
        { "#D6DFEC", "#26313F" },   // 菜单文字
        { "#C6D0DE", "#39465A" },   // 复选框文字
        { "#202A38", "#DAE3EF" },   // 滑轨
        { "#222B3A", "#E1E7F1" },
        { "#EAFBFF", "#052722" },   // 选中文字
        { "#2AD0B6", "#12AFA0" },
        { "#23B7C9", "#12A2C0" },
        { "#3AE0C6", "#22C4B4" },
        { "#2FC7D9", "#1EB6CB" },
        { "#21BBA5", "#0F9D8F" }
    };
    for (const auto &kv : lightMap)
        qss.replace(QString::fromLatin1(kv.first), QString::fromLatin1(kv.second));

    return qss;
}

inline QString styleSheet()
{
    return styleSheet(modeRef());
}

} // namespace Theme

#endif // THEME_H
