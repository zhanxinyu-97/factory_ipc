#include "mainwindow.h"
#include <QApplication>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 设置应用程序属性
    app.setApplicationName("RTSP多路显示服务器");
    app.setApplicationVersion("1.0");

    // 创建并显示主窗口
    MainWindow window;
    window.show();

    return app.exec();
}
