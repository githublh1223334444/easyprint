QT       += core gui widgets network

# 条件添加 serialport 模块（如未安装开发包则跳过，串口功能将不可用）
exists(/usr/include/qt5/QtSerialPort/QSerialPort) | exists(/usr/include/x86_64-linux-gnu/qt5/QtSerialPort/QSerialPort) {
    QT += serialport
    DEFINES += HAVE_SERIALPORT
}

CONFIG += c++11

DEFINES += QT_DEPRECATED_WARNINGS

# 离线部署：运行时优先从可执行文件同级的 lib/ 目录加载 Qt 库
unix:!macx: QMAKE_RPATHDIR += $ORIGIN/lib

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    homepage.cpp \
    printerconnection.cpp \
    printcommand.cpp \
    printerprofile.cpp \
    printerconfig.cpp \
    networkscanner.cpp \
    printermanagerdialog.cpp \
    third_party/qrcodegen.cpp

HEADERS += \
    mainwindow.h \
    homepage.h \
    printerconnection.h \
    printcommand.h \
    printerprofile.h \
    printerconfig.h \
    networkscanner.h \
    printermanagerdialog.h \
    third_party/qrcodegen.hpp

FORMS += \
    mainwindow.ui \
    homepage.ui \
    printermanagerdialog.ui

RESOURCES += \
    resources.qrc

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
