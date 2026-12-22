#include "mainwindow.h"

#include <QApplication>
#include <QFile>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

    QApplication a(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("easyprint"));
    QApplication::setApplicationName(QStringLiteral("easyprint"));
    QApplication::setApplicationDisplayName(QStringLiteral("易印 EasyPrint"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/resources/icon.svg")));

    MainWindow w;

    // 在窗口创建后加载全局样式表，确保动态属性选择器（如 variant）正确生效
    QFile styleFile(QStringLiteral(":/resources/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        a.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    }

    w.show();
    return a.exec();
}
