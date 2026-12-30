#include "PacketCodec.h"
#include <QDataStream>
#include <QIODevice>

// 打包成 [4 bytes 長度][1 byte 種類][內容]，QDataStream 預設使用網路大端序
QByteArray PacketCodec::encode(Protocol::PacketType type, const QByteArray &payload)
{
    QByteArray packet;
    QDataStream out(&packet, QIODevice::WriteOnly);
    out << quint32(1 + payload.size()) << quint8(type);      // 寫入長度（種類 + 內容）與種類
    out.writeRawData(payload.constData(), payload.size());   // 接上原始內容位元組
    return packet;
}

// 拆包：解決 TCP 資料流的半包（沒收齊）與黏包（多包黏一起）問題
void PacketCodec::feed(const QByteArray &data)
{
    m_buffer.append(data);                                   // 把新收到的資料接到緩衝區尾端
    while (m_buffer.size() >= 4) {                           // 至少 4 bytes 才讀得到長度欄位
        QDataStream in(m_buffer);
        quint32 bodySize = 0;
        in >> bodySize;                                      // 讀出封包主體長度

        if (bodySize < 1 || bodySize > Protocol::kMaxPacketSize) {
            m_buffer.clear();                                // 長度異常代表資料損壞，清空緩衝區
            return;
        }
        if (m_buffer.size() < 4 + int(bodySize)) return;     // 半包：還沒收齊，等下次資料進來

        const auto type = Protocol::PacketType(quint8(m_buffer[4])); // 第 5 個位元組是封包種類
        const QByteArray payload = m_buffer.mid(5, bodySize - 1);    // 取出內容區塊
        m_buffer.remove(0, 4 + bodySize);                            // 從緩衝區移除已處理的這一包
        emit packetReady(type, payload);                             // 通知上層處理封包
    }
}
