#include "PacketCodec.h"
#include <QDataStream>
#include <QIODevice>

PacketCodec::PacketCodec(QObject *parent)
    : QObject(parent)
{
}

// 打包成 [4 bytes 長度][1 byte 種類][內容]，長度 = 1（種類）+ 內容的位元組數
// QDataStream 寫整數預設就是大端序（網路上的標準順序）
QByteArray PacketCodec::encode(Protocol::PacketType type, const QByteArray &payload)
{
    QByteArray packet;
    QDataStream out(&packet, QIODevice::WriteOnly);
    out << quint32(1 + payload.size()) << quint8(type);
    out.writeRawData(payload.constData(), payload.size());
    return packet;
}

// TCP 是「資料流」：一次收到的資料可能只有半包，也可能好幾包黏在一起（黏包）。
// 所以先把資料存進 m_buffer，每湊滿一整包就切出來 emit packetReady。
void PacketCodec::feed(const QByteArray &data)
{
    m_buffer.append(data);

    while (m_buffer.size() >= 4) { // 至少要有 4 bytes 才讀得到長度
        QDataStream in(m_buffer);
        quint32 bodySize = 0;
        in >> bodySize;

        // 防呆：長度不合理代表資料壞掉了，整個緩衝區丟掉
        if (bodySize < 1 || bodySize > Protocol::kMaxPacketSize) {
            m_buffer.clear();
            return;
        }

        // 還沒收齊完整一包，等下一批資料
        if (m_buffer.size() < 4 + bodySize) {
            return;
        }

        const Protocol::PacketType type = Protocol::PacketType(quint8(m_buffer[4]));
        const QByteArray payload = m_buffer.mid(5, bodySize - 1);
        m_buffer.remove(0, 4 + bodySize); // 從緩衝區移除這一包

        emit packetReady(type, payload);
    }
}

void PacketCodec::reset()
{
    m_buffer.clear();
}
