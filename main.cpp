#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv); // 建立 Qt 應用程式核心與事件迴圈
    MainWindow w;                 // 建立主視窗
    w.show();                     // 顯示主視窗
    return QApplication::exec();  // 進入事件迴圈直到關閉視窗
}
