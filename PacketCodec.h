#pragma once

#include "Protocol.h"
#include <QByteArray>
#include <QObject>

class PacketCodec : public QObject {
    Q_OBJECT
public:
    explicit PacketCodec(QObject *parent = nullptr);

    // 靜態打包函式：產生 [4-byte 大端長度][1-byte type][payload]
    static QByteArray encode(Protocol::PacketType type, const QByteArray &payload = {});

    // 餵入 TCP 收到的原始位元組；湊滿一包就會 emit packetReady
    void feed(const QByteArray &data);

    // 清空內部緩衝區（斷線或重置時使用）
    void reset();

signals:
    void packetReady(Protocol::PacketType type, const QByteArray &payload);
    void protocolError(const QString &reason);

private:
    QByteArray m_buffer;
};
