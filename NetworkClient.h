#pragma once

// 網路客戶端（每個玩家都有一個，房主也是）
// 負責：連線到伺服器、把畫筆 / 聊天打包送出，並把收到的封包轉成 signal 通知主視窗。

#include "PacketCodec.h"
#include "Protocol.h"
#include <QColor>
#include <QObject>
#include <QTcpSocket>

class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject *parent = nullptr);

    void connectToServer(const QString &host, quint16 port, const QString &nickname);
    bool isConnected() const { return m_socket.state() == QAbstractSocket::ConnectedState; }
    quint32 playerId() const { return m_playerId; }

    void sendStrokes(const QVector<Protocol::Segment> &segments,
                     const QColor &color, int width, bool eraser, bool strokeEnd);
    void sendClear();
    void sendUndo();
    void sendChat(const QString &text);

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

    void roundStarted(int round, int totalRounds, quint32 drawerId, const QString &hint, int timeLeft);
    void wordReceived(const QString &word);
    void tickReceived(int timeLeft);
    void roundEnded();
    void gameEnded();

private slots:
    void onSocketConnected();
    void onReadyRead();
    void onPacketReady(Protocol::PacketType type, const QByteArray &payload);

private:
    QTcpSocket m_socket;
    PacketCodec m_codec;
    QString m_nickname;
    quint32 m_playerId = 0;
};
