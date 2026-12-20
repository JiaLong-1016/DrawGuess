#pragma once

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
    void disconnectFromServer();
    bool isConnected() const { return m_socket.state() == QAbstractSocket::ConnectedState; }
    quint32 playerId() const { return m_playerId; }

    void sendStrokes(const QVector<Protocol::Segment> &segments,
                     const QColor &color, int width, bool eraser);
    void sendClear();
    void sendChat(const QString &text);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &msg);

    void playerListReceived(const QVector<Protocol::PlayerInfo> &players);
    void strokeReceived(const QVector<Protocol::Segment> &segments,
                        const QColor &color, int width, bool eraser);
    void clearReceived();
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
