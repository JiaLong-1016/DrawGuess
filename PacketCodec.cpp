#include "PacketCodec.h"
#include <QtEndian>

PacketCodec::PacketCodec(QObject *parent)
    : QObject(parent)
{
}

QByteArray PacketCodec::encode(Protocol::PacketType type, const QByteArray &payload)
{
    const quint32 bodySize = static_cast<quint32>(1 + payload.size());

    QByteArray packet;
    packet.resize(4 + bodySize);

    // 前 4 bytes 寫入大端序長度（type + payload）
    qToBigEndian<quint32>(bodySize, packet.data());

    // 第 5 byte 寫入訊息類型
    packet[4] = static_cast<char>(static_cast<quint8>(type));

    // 後面複製 payload
    if (!payload.isEmpty()) {
        std::copy(payload.constBegin(), payload.constEnd(), packet.begin() + 5);
    }

    return packet;
}

void PacketCodec::feed(const QByteArray &data)
{
    m_buffer.append(data);

    while (true) {
        // 連 4-byte 長度標頭都不夠，等下一批資料
        if (m_buffer.size() < 4) {
            return;
        }

        const quint32 bodySize = qFromBigEndian<quint32>(m_buffer.constData());

        // 防呆：異常長度直接視為壞包並清空
        if (bodySize < 1 || bodySize > Protocol::kMaxPacketSize) {
            m_buffer.clear();
            emit protocolError(QStringLiteral("收到異常封包長度：%1").arg(bodySize));
            return;
        }

        // 還沒收齊完整一包，等下一批資料
        if (m_buffer.size() < static_cast<qsizetype>(4 + bodySize)) {
            return;
        }

        const auto type = static_cast<Protocol::PacketType>(
            static_cast<quint8>(m_buffer[4]));
        const QByteArray payload = m_buffer.mid(5, static_cast<qsizetype>(bodySize - 1));

        // 從緩衝區移除已解析的封包
        m_buffer.remove(0, static_cast<qsizetype>(4 + bodySize));

        emit packetReady(type, payload);
    }
}

void PacketCodec::reset()
{
    m_buffer.clear();
}
