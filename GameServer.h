#pragma once

#include "PacketCodec.h"
#include "Protocol.h"
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QVector>

class GameServer : public QObject {
    Q_OBJECT
public:
    explicit GameServer(QObject *parent = nullptr);

    bool startListen(quint16 port = 5555);
    void stop();
    bool isRunning() const { return m_server.isListening(); }

    // 房主點擊「開始遊戲」時呼叫
    void startGame();

signals:
    void serverLog(const QString &msg);

private slots:
    void onNewConnection();
    void onClientDisconnected();
    void onTick();

private:
    struct ClientInfo {
        quint32 id = 0;
        QString nickname;
        int score = 0;
        bool isDrawer = false;
        PacketCodec *codec = nullptr;
    };

    struct WordItem {
        QString text;
        QString category;
    };

    void handlePacket(QTcpSocket *sender, Protocol::PacketType type, const QByteArray &payload);
    void broadcast(const QByteArray &packet, QTcpSocket *exclude = nullptr);
    void broadcastPlayerList();
    void broadcastChat(const QString &senderName, const QString &text, Protocol::ChatKind kind);

    // 遊戲流程控制
    void initWordBank();
    void startNextRound();
    void endCurrentRound(const QString &reason);
    QByteArray roundStartPacket();

    QTcpServer m_server;
    QHash<QTcpSocket*, ClientInfo> m_clients;
    QList<QTcpSocket*> m_order; // 記錄加入順序，用於輪替畫家
    quint32 m_nextPlayerId = 1;

    // 遊戲狀態
    bool m_inGame = false;
    bool m_inRound = false;
    int m_roundIndex = 0;
    int m_totalRounds = 3;
    int m_timeLeft = 60;
    int m_drawerCursor = 0;
    QTcpSocket *m_currentDrawer = nullptr;
    WordItem m_currentWord;
    QSet<QTcpSocket*> m_guessedPlayers;
    QVector<WordItem> m_wordBank;
    QTimer m_roundTimer;
};
