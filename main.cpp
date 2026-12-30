#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv); // 建立 Qt 應用程式與事件迴圈
    MainWindow w;                 // 建立主視窗
    w.show();                     // 顯示視窗
    return QApplication::exec();  // 啟動事件迴圈直到關閉視窗
}
