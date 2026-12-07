# ============================================================================
#  HeartBeat_Bluetooth  ·  优化版工程文件
#  基于原作者 hqy1433 / HeartBeat_Bluetooth 重构（Qt6 + MSVC2022）
#
#  说明：本项目已去掉 .ui 设计器文件，全部界面用纯代码构建，
#        方便定制、无 uic 依赖、避免 Designer 与代码不同步。
# ============================================================================

QT += core gui widgets bluetooth network

CONFIG += c++17
CONFIG -= app_bundle

TARGET   = HeartBeat_Bluetooth
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    heartrateclient.cpp \
    heartwavewidget.cpp \
    overlaywindow.cpp \
    waveoverlay.cpp \
    setupwizard.cpp \
    winoverlay.cpp \
    hotkeyfilter.cpp \
    hotkeyedit.cpp \
    heartratehttpserver.cpp

HEADERS += \
    mainwindow.h \
    theme.h \
    heartratezones.h \
    heartrateclient.h \
    heartwavewidget.h \
    overlaywindow.h \
    waveoverlay.h \
    setupwizard.h \
    winoverlay.h \
    hotkeyfilter.h \
    hotkeyedit.h \
    heartratehttpserver.h

RESOURCES += \
    res.qrc

# Windows 平台需要 user32（点击穿透 / 无边框全屏 / 全局热键）
win32: LIBS += -luser32

# 默认部署规则
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
