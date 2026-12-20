#pragma once

// 封包的打包與拆包
// 每個封包的格式：[4 bytes 長度][1 byte 種類][內容]
// 有了「長度」，收資料的一方才知道一包到哪裡結束，用來解決 TCP 的半包 / 黏包問題。

#include "Protocol.h"
#include <QByteArray>
#include <QObject>

class PacketCodec : public QObject {
    Q_OBJECT
public:
    explicit PacketCodec(QObject *parent = nullptr);

    // 打包：把種類和內容組成一個完整封包（static：不需要建立物件就能用）
    static QByteArray encode(Protocol::PacketType type, const QByteArray &payload = {});

    // 拆包：餵入 TCP 收到的原始資料；每湊滿一包就 emit packetReady
    void feed(const QByteArray &data);

    // 清空緩衝區（重新連線時使用）
    void reset();

signals:
    void packetReady(Protocol::PacketType type, const QByteArray &payload);

private:
    QByteArray m_buffer; // 還沒湊成完整一包的資料
};
