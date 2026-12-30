#pragma once

// 封包編解碼器：格式為 [4 bytes 長度][1 byte 種類][內容]，用來解決 TCP 半包與黏包

#include "Protocol.h"
#include <QByteArray>
#include <QObject>

class PacketCodec : public QObject {
    Q_OBJECT
public:
    explicit PacketCodec(QObject *parent = nullptr) : QObject(parent) {}

    static QByteArray encode(Protocol::PacketType type, const QByteArray &payload = {}); // 打包成完整封包
    void feed(const QByteArray &data); // 餵入 TCP 原始位元組，湊滿一包就發出 signal
    void reset() { m_buffer.clear(); } // 清空殘留緩衝區（重連或斷線時用）

signals:
    void packetReady(Protocol::PacketType type, const QByteArray &payload); // 拆出一包完整資料時觸發

private:
    QByteArray m_buffer; // 暫存尚未湊滿一整包的資料
};
