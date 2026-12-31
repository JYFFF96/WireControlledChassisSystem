QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    batteryvoltagewidget.cpp \
    batterywidget.cpp \
    can.cpp \
    canframetablemodel.cpp \
    canthread.cpp \
    canworker.cpp \
    common.cpp \
    errortablemodel.cpp \
    gaugewidget.cpp \
    gaugewithslider.cpp \
    lightitemwidget.cpp \
    main.cpp \
    mainwindow.cpp \
    stablecheckbutton.cpp \
    steeringwheelwidget.cpp \
    steeringwheelwithslider.cpp \
    switchbutton.cpp

HEADERS += \
    ControlCAN.h \
    ECanVci.h \
    HexInputFilter.h \
    batteryvoltagewidget.h \
    batterywidget.h \
    can.h \
    canframetablemodel.h \
    canthread.h \
    canworker.h \
    common.h \
    errortablemodel.h \
    gaugewidget.h \
    gaugewithslider.h \
    lightitemwidget.h \
    mainwindow.h \
    stablecheckbutton.h \
    steeringwheelwidget.h \
    steeringwheelwithslider.h \
    switchbutton.h

FORMS += \
    mainwindow.ui

# 假设你的 DLL 文件在项目的 thirdparty 目录下
DLL_PATH = $$PWD/libs/ECanVci64.dll
DLL_PATH = $$PWD/libs/ControlCAN.dll
LIBS += -L$$PWD/libs/ -lControlCAN

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    resource.qrc

# 指定构建目录
DESTDIR = $$OUT_PWD/output

# 定义需要复制的文件夹
RESOURCES_DIR = $$PWD/config

# 确定构建目标目录
win32 {
    DESTDIR_DEBUG = $$OUT_PWD/debug
    DESTDIR_RELEASE = $$OUT_PWD/release
} else {
    DESTDIR_DEBUG = $$OUT_PWD
    DESTDIR_RELEASE = $$OUT_PWD
}

# 在 Debug 和 Release 构建后复制文件夹
CONFIG(debug, debug|release) {
    QMAKE_POST_LINK += $$QMAKE_COPY $$shell_path($$DLL_PATH) $$shell_path($$DESTDIR) $$escape_expand(\\n)
    QMAKE_POST_LINK += robocopy "$$PWD/config" "$$OUT_PWD/output/config" /E /NFL /NDL /NJH /NJS /NC /NS /NP > nul & exit 0
}
CONFIG(release, debug|release) {
    QMAKE_POST_LINK += $$QMAKE_COPY $$shell_path($$DLL_PATH) $$shell_path($$DESTDIR) $$escape_expand(\\n)
    QMAKE_POST_LINK += robocopy "$$PWD/config" "$$OUT_PWD/output/config" /E /NFL /NDL /NJH /NJS /NC /NS /NP > nul & exit 0
}

RC_FILE = logo.rc
