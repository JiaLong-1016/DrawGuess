#pragma once

// 網路客戶端（每位玩家各有一個，房主也用它連到本機）：負責收發封包並轉成 Qt signal 通知主視窗

#include "PacketCodec.h"
#include "Protocol.h"
#include <QColor>
#include <QObject>
#include <QTcpSocket>

class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject *parent = nullptr);

    void connectToServer(const QString &host, quint16 port, const QString &nickname); // 連線加入房間
    void disconnectFromServer();                                                      // 主動離開房間斷線
    bool isConnected() const { return m_socket.state() == QAbstractSocket::ConnectedState; }
    quint32 playerId() const { return m_playerId; }                                   // 取得伺服器分配的 ID

    void sendStrokes(const QVector<Protocol::Segment> &segments,
                     const QColor &color, int width, bool eraser, bool strokeEnd);    // 送出一批筆畫線段
    void sendClear();                                                                 // 送出清空畫布指令
    void sendUndo();                                                                  // 送出復原上一筆指令
    void sendChat(const QString &text);                                               // 送出聊天或猜題文字

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &msg);
    void playerListReceived(const QVector<Protocol::PlayerInfo> &players);
    void strokeReceived(quint32 ownerId, const QVector<Protocol::Segment> &segments,
                        const QColor &color, int width, bool eraser, bool strokeEnd);
    void clearReceived();
    void undoReceived(quint32 ownerId);
    void chatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind);
    void roundStarted(int round, int total, quint32 drawerId, const QString &hint, int timeLeft);
    void wordReceived(const QString &word);
    void tickReceived(int timeLeft);
    void roundEnded();
    void gameEnded();

private slots:
    void onSocketConnected();
    void onPacketReady(Protocol::PacketType type, const QByteArray &payload);

private:
    QTcpSocket m_socket;    // 與伺服器溝通的 TCP 連線
    PacketCodec m_codec;    // 負責封包拆包
    QString m_nickname;     // 玩家輸入的暱稱
    quint32 m_playerId = 0; // 伺服器分配的編號（未收到 JoinAck 前為 0）
};
