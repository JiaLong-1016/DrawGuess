#include "mainwindow.h"
#include "PacketCodec.h"

#include <QApplication>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 快速測試 PacketCodec 黏包處理
    PacketCodec codec;
    QObject::connect(&codec, &PacketCodec::packetReady,
                     [](Protocol::PacketType type, const QByteArray &payload) {
                         qDebug() << "收到封包 type =" << static_cast<int>(type)
                                 << "內容 =" << payload;
                     });
    QByteArray p1 = PacketCodec::encode(Protocol::PacketType::Join, "林佳隆");
    QByteArray p2 = PacketCodec::encode(Protocol::PacketType::Chat, "蘋果");
    codec.feed(p1 + p2);

    MainWindow w;
    w.show();
    return QApplication::exec();
}
