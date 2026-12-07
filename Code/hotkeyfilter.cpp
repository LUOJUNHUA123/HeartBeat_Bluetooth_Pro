#include "hotkeyfilter.h"

#include <QDebug>
#include <QStringList>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// ===========================================================================
//  虚拟键码 ↔ 显示文本
// ===========================================================================
namespace {

constexpr quint32 kVkF1 = 0x70;   // VK_F1，避免非 Windows 平台缺少 windows.h

QString keyName(quint32 vk)
{
    if (vk >= 'A' && vk <= 'Z')
        return QChar(static_cast<ushort>(vk));
    if (vk >= '0' && vk <= '9')
        return QChar(static_cast<ushort>(vk));
    if (vk >= kVkF1 && vk <= kVkF1 + 11)
        return QStringLiteral("F%1").arg(vk - kVkF1 + 1);
    switch (vk) {
    case 0x20: return QStringLiteral("Space");
    case 0x21: return QStringLiteral("PageUp");
    case 0x22: return QStringLiteral("PageDown");
    case 0x23: return QStringLiteral("End");
    case 0x24: return QStringLiteral("Home");
    case 0x2D: return QStringLiteral("Insert");
    case 0x2E: return QStringLiteral("Delete");
    case 0xBA: return QStringLiteral(";");
    case 0xBB: return QStringLiteral("=");
    case 0xBC: return QStringLiteral(",");
    case 0xBD: return QStringLiteral("-");
    case 0xBE: return QStringLiteral(".");
    case 0xBF: return QStringLiteral("/");
    case 0xC0: return QStringLiteral("`");
    case 0xDB: return QStringLiteral("[");
    case 0xDC: return QStringLiteral("\\");
    case 0xDD: return QStringLiteral("]");
    case 0xDE: return QStringLiteral("'");
    default:   break;
    }
    return QStringLiteral("键%1").arg(vk, 0, 16).toUpper();
}

quint32 keyVkFromName(const QString &name, bool *ok)
{
    *ok = true;
    if (name.size() == 1) {
        const QChar c = name.at(0).toUpper();
        if ((c >= QLatin1Char('A') && c <= QLatin1Char('Z'))
            || (c >= QLatin1Char('0') && c <= QLatin1Char('9')))
            return c.unicode();
    }
    if (name.size() >= 2 && (name.at(0) == QLatin1Char('F') || name.at(0) == QLatin1Char('f'))) {
        bool numOk = false;
        const int n = name.mid(1).toInt(&numOk);
        if (numOk && n >= 1 && n <= 12)
            return kVkF1 + static_cast<quint32>(n - 1);
    }
    static const struct { const char *n; quint32 vk; } table[] = {
        {"Space", 0x20}, {"PageUp", 0x21}, {"PageDown", 0x22},
        {"End", 0x23},   {"Home", 0x24},   {"Insert", 0x2D},
        {"Delete", 0x2E}, {";", 0xBA},     {"=", 0xBB},
        {",", 0xBC},     {"-", 0xBD},      {".", 0xBE},
        {"/", 0xBF},     {"`", 0xC0},      {"[", 0xDB},
        {"\\", 0xDC},    {"]", 0xDD},      {"'", 0xDE},
    };
    for (const auto &t : table) {
        if (name.compare(QLatin1String(t.n), Qt::CaseInsensitive) == 0)
            return t.vk;
    }
    *ok = false;
    return 0;
}

} // namespace

QString hotkeyText(quint32 mods, quint32 vk)
{
    QStringList parts;
    if (mods & HotkeyConst::ModControl) parts << QStringLiteral("Ctrl");
    if (mods & HotkeyConst::ModAlt)     parts << QStringLiteral("Alt");
    if (mods & HotkeyConst::ModShift)   parts << QStringLiteral("Shift");
    if (!(mods & (HotkeyConst::ModControl | HotkeyConst::ModAlt | HotkeyConst::ModShift)))
        parts << QStringLiteral("无修饰");
    if (vk)
        parts << keyName(vk);
    return parts.join(QLatin1Char('+'));
}

quint32 hotkeyVkFromText(const QString &text, quint32 *modsOut)
{
    quint32 mods = 0;
    QString last;
    const QStringList parts = text.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    for (const QString &raw : parts) {
        const QString p = raw.trimmed();
        if (p.compare(QLatin1String("Ctrl"), Qt::CaseInsensitive) == 0
            || p.compare(QLatin1String("Control"), Qt::CaseInsensitive) == 0)
            mods |= HotkeyConst::ModControl;
        else if (p.compare(QLatin1String("Alt"), Qt::CaseInsensitive) == 0)
            mods |= HotkeyConst::ModAlt;
        else if (p.compare(QLatin1String("Shift"), Qt::CaseInsensitive) == 0)
            mods |= HotkeyConst::ModShift;
        else
            last = p;
    }
    if (modsOut)
        *modsOut = mods;
    if (last.isEmpty())
        return 0;
    bool ok = false;
    const quint32 vk = keyVkFromName(last, &ok);
    return ok ? vk : 0;
}

QList<HotkeyBinding> defaultHotkeyBindings()
{
    QList<HotkeyBinding> list;
    list.append({ HotkeyConst::IdToggleLock,    'L', HotkeyConst::ModControl | HotkeyConst::ModAlt });
    list.append({ HotkeyConst::IdToggleVisible, 'H', HotkeyConst::ModControl | HotkeyConst::ModAlt });
    return list;
}

// ===========================================================================
//  HotkeyFilter
// ===========================================================================
HotkeyFilter::HotkeyFilter(QObject *parent)
    : QObject(parent)
{
    m_bindings = defaultHotkeyBindings();
}

HotkeyFilter::~HotkeyFilter()
{
    uninstallKeyboardHook();
}

bool HotkeyFilter::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType)
    Q_UNUSED(message)
    Q_UNUSED(result)
    return false;
}

void HotkeyFilter::setBindings(const QList<HotkeyBinding> &list)
{
    m_bindings = list;
}

// ===========================================================================
//  低级键盘钩子（WH_KEYBOARD_LL）
//  回调在安装线程（GUI 主线程）的消息循环里执行，因此可以直接读 m_bindings。
// ===========================================================================
#ifdef Q_OS_WIN
namespace {

HotkeyFilter *g_hkSelf = nullptr;
HHOOK          g_hkHook = nullptr;

struct LastFire { int id; DWORD tick; };
LastFire g_hkLast[8] = {};
int      g_hkLastCount = 0;

bool modsPressed(quint32 mods)
{
    if ((mods & HotkeyConst::ModControl) && !(GetAsyncKeyState(VK_CONTROL) & 0x8000))
        return false;
    if ((mods & HotkeyConst::ModAlt) && !(GetAsyncKeyState(VK_MENU) & 0x8000))
        return false;
    if ((mods & HotkeyConst::ModShift) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000))
        return false;
    return true;
}

bool recentlyFired(int id, DWORD now)
{
    for (int i = 0; i < g_hkLastCount; ++i) {
        if (g_hkLast[i].id == id && (now - g_hkLast[i].tick) <= 250)
            return true;
    }
    return false;
}

void markFired(int id, DWORD now)
{
    for (int i = 0; i < g_hkLastCount; ++i)
        if (g_hkLast[i].id == id) { g_hkLast[i].tick = now; return; }
    if (g_hkLastCount < 8) {
        g_hkLast[g_hkLastCount].id = id;
        g_hkLast[g_hkLastCount].tick = now;
        ++g_hkLastCount;
    }
}

LRESULT CALLBACK hkProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION && g_hkSelf
        && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        const KBDLLHOOKSTRUCT *k = reinterpret_cast<KBDLLHOOKSTRUCT *>(lParam);
        if (k) {
            const QList<HotkeyBinding> list = g_hkSelf->bindings();
            for (const HotkeyBinding &b : list) {
                if (b.vk == k->vkCode && modsPressed(b.mods)) {
                    const DWORD now = GetTickCount();
                    if (!recentlyFired(b.id, now)) {
                        markFired(b.id, now);
                        QMetaObject::invokeMethod(g_hkSelf, "hotkeyPressed",
                                                  Qt::QueuedConnection,
                                                  Q_ARG(int, b.id));
                    }
                    break;
                }
            }
        }
    }
    return CallNextHookEx(g_hkHook, code, wParam, lParam);
}

} // namespace
#endif

bool HotkeyFilter::installKeyboardHook()
{
#ifdef Q_OS_WIN
    if (m_hookInstalled)
        return true;
    g_hkSelf = this;
    g_hkLastCount = 0;
    g_hkHook = SetWindowsHookExW(WH_KEYBOARD_LL, hkProc,
                                 GetModuleHandleW(nullptr), 0);
    m_hookInstalled = (g_hkHook != nullptr);
    return m_hookInstalled;
#else
    return false;
#endif
}

void HotkeyFilter::uninstallKeyboardHook()
{
#ifdef Q_OS_WIN
    if (g_hkHook) {
        UnhookWindowsHookEx(g_hkHook);
        g_hkHook = nullptr;
    }
    g_hkSelf = nullptr;
    m_hookInstalled = false;
#endif
}
