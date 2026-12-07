#include "mainwindow.h"
#include "theme.h"

#include <QApplication>
#include <QStyleFactory>
#include <QFont>
#include <QSettings>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // QSettings 存储位置标识
    QApplication::setOrganizationName(QStringLiteral("HeartBeat"));
    QApplication::setApplicationName(QStringLiteral("HeartBeat_Bluetooth"));
    QApplication::setApplicationVersion(QStringLiteral("2.1"));

    // 统一 Fusion 风格；日间/夜间沿用上次的选择
    QSettings st;
    Theme::setMode(st.value("ui/dark", true).toBool() ? Theme::Mode::Dark
                                                     : Theme::Mode::Light);

    a.setStyle(QStyleFactory::create("Fusion"));
    a.setStyleSheet(Theme::styleSheet());

    // 全局中文字体
    QFont f = a.font();
    f.setFamily(QStringLiteral("Microsoft YaHei UI"));
    f.setPointSize(10);
    a.setFont(f);

    MainWindow w;
    w.show();
    return a.exec();
}