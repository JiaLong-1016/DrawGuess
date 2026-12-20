#pragma once

// 遊戲伺服器（只在房主的電腦上執行）
// 負責：接受玩家連線、轉發筆畫與聊天、輪流指定畫家、計時、判斷答案與計分。
// 所有遊戲規則都由伺服器決定，客戶端只負責顯示，這樣玩家就無法作弊。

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

    // 房主點擊「開始遊戲」時呼叫
    void startGame();

private slots:
    void onNewConnection();
    void onClientDisconnected();
    void onTick();

private:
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
    QHash<QTcpSocket*, Protocol::PlayerInfo> m_clients; // 每條連線對應的玩家資料
    QList<QTcpSocket*> m_order; // 記錄加入順序，用於輪替畫家與計分板排序
    quint32 m_nextPlayerId = 1;

    // 遊戲狀態
    bool m_inGame = false;   // 是否在「你畫我猜」遊戲中（false = 自由白板）
    bool m_inRound = false;  // 是否在某一回合的作畫時間內
    int m_roundIndex = 0;
    int m_totalRounds = 3;
    int m_timeLeft = 60;
    int m_drawerCursor = 0;
    QTcpSocket *m_currentDrawer = nullptr;
    WordItem m_currentWord;
    QSet<QTcpSocket*> m_guessedPlayers; // 本回合已經猜中的人
    QVector<WordItem> m_wordBank;
    QTimer m_roundTimer;
};
