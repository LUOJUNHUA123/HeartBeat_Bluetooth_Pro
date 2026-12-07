#include "setupwizard.h"

#include <QWizardPage>
#include <QVBoxLayout>
#include <QLabel>

namespace {
QWizardPage *makePage(const QString &title, const QString &html)
{
    auto *page = new QWizardPage;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);

    auto *t = new QLabel(title, page);
    t->setStyleSheet(QStringLiteral("font-size:20px; font-weight:700; color:#E8EEF7;"));

    auto *b = new QLabel(page);
    b->setWordWrap(true);
    b->setTextFormat(Qt::RichText);
    b->setStyleSheet(QStringLiteral("font-size:13px; color:#AEBACB;"));
    b->setText(html);

    lay->addWidget(t);
    lay->addWidget(b);
    lay->addStretch(1);
    return page;
}
} // namespace

SetupWizard::SetupWizard(QWidget *parent)
    : QWizard(parent)
{
    setWindowTitle(QStringLiteral("使用向导 · 心率悬浮窗"));
    setWizardStyle(QWizard::ClassicStyle);
    resize(600, 440);
    setOption(QWizard::NoBackButtonOnStartPage, true);

    setButtonText(QWizard::NextButton, QStringLiteral("下一步"));
    setButtonText(QWizard::BackButton, QStringLiteral("上一步"));
    setButtonText(QWizard::FinishButton, QStringLiteral("开始使用"));
    setButtonText(QWizard::CancelButton, QStringLiteral("跳过"));

    addPage(makePage(
        QStringLiteral("欢迎使用 · 心率悬浮窗"),
        QStringLiteral(
            "这是一款把蓝牙手环的心率 <b>实时叠加到屏幕上</b>（包括游戏画面）的小工具。<br><br>"
            "特点：<br>"
            "· 心率大数字 + 中文心率阶段（冷静 / 紧张 / 高压 …）<br>"
            "· 实时滚动波形图<br>"
            "· 游戏模式：鼠标穿透、不抢焦点，鼠标滑过也不会切出游戏<br><br>"
            "接下来用 1 分钟完成设置 →")));

    addPage(makePage(
        QStringLiteral("第 1 步 · 准备手环"),
        QStringLiteral(
            "以小米手环为例：<br><br>"
            "① 打开手环 <b>设置 → 心率广播</b>（不同型号叫法略有差异，确保开启）<br>"
            "② 确认电脑 <b>蓝牙已打开</b>，且允许本程序使用蓝牙<br>"
            "③ 保证手环已佩戴、贴紧手腕，心率数据才有效<br><br>"
            "只要设备支持标准蓝牙心率服务（0x180D）都能用。")));

    addPage(makePage(
        QStringLiteral("第 2 步 · 扫描并创建"),
        QStringLiteral(
            "回到主界面：<br><br>"
            "① 点 <b>「扫描」</b>，等待约 5 秒<br>"
            "② 在下拉框里选中你的手环<br>"
            "③ 点 <b>「创建心率悬浮窗」</b>，屏幕上就会出现悬浮层<br><br>"
            "悬浮层先处于 <b>编辑模式</b>：可以拖动到任意位置、点右上角关闭。")));

    addPage(makePage(
        QStringLiteral("第 3 步 · 游戏模式"),
        QStringLiteral(
            "摆好位置后，点悬浮层右上角 <b>「🔒 锁定」</b> 进入游戏模式：<br><br>"
            "· 鼠标 <b>穿透</b>：滑过心率浮窗不会再把游戏切出去<br>"
            "· 不抢焦点：点它也不影响游戏操作<br><br>"
            "<b>热键（随时可用）：</b><br>"
            "· <b>Ctrl + Alt + M</b>：锁定 / 编辑 切换<br>"
            "· <b>Ctrl + Alt + H</b>：显示 / 隐藏 悬浮窗<br><br>"
            "如果是 <b>独占全屏</b> 游戏盖住了浮窗，用主界面的"
            "「把前台游戏转为无边框全屏」一键处理。")));

    addPage(makePage(
        QStringLiteral("准备好了！"),
        QStringLiteral(
            "点击「开始使用」进入主界面。<br><br>"
            "祝你玩得开心：冷静时波形平缓，高压时数字会红色呼吸闪烁，"
            "配上恐怖游戏或 FPS 刚刚好 🎮💓<br><br>"
            "<span style='color:#6C7A8C;'>提示：随时可以点主界面底部"
            "「打开使用向导」再次查看本说明。</span>")));
}
