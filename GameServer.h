#pragma once

// 遊戲伺服器（僅在房主電腦執行）：負責房間連線、轉發筆畫與聊天、輪流抽題、倒數與計分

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

    bool startListen(quint16 port = 5555); // 開啟房間監聽指定 Port
    void stop();                           // 關閉房間並斷開所有玩家（房主離開時呼叫）
    void startGame();                      // 房主點擊「開始遊戲」時啟動回合制

private slots:
    void onNewConnection();                // 處理新玩家連入
    void onClientDisconnected();           // 處理玩家斷線或離開房間
    void onTick();                         // 每秒倒數一次

private:
    struct WordItem { QString text, category; }; // 題庫項目（題目文字 + 類別提示）

    void handlePacket(QTcpSocket *sender, Protocol::PacketType type, const QByteArray &payload);
    void broadcast(const QByteArray &packet, QTcpSocket *exclude = nullptr); // 廣播封包給所有玩家
    void broadcastPlayerList();                                              // 同步計分板
    void broadcastChat(const QString &name, const QString &text, Protocol::ChatKind kind);

    void startNextRound();                 // 進入下一回合，或人數不足／打完時結束遊戲
    void endCurrentRound(const QString &reason); // 結束本回合，3 秒後進入下一回合
    QByteArray makeRoundStartPacket();     // 組裝回合開始封包（新回合與中途加入共用）

    QTcpServer m_server;                           // TCP 監聽伺服器
    QHash<QTcpSocket*, Protocol::PlayerInfo> m_clients; // 連線 -> 玩家資訊
    QList<QTcpSocket*> m_order;                    // 玩家加入順序（決定輪流當畫家與計分板順序）
    quint32 m_nextPlayerId = 1;                    // 下一個分配的玩家 ID

    bool m_inGame = false;                         // 是否正在遊戲中（false 為自由白板）
    bool m_inRound = false;                        // 是否在某回合的作畫時間內
    int m_roundIndex = 0, m_totalRounds = 3, m_timeLeft = 60, m_drawerCursor = 0;
    QTcpSocket *m_currentDrawer = nullptr;         // 目前畫家的連線指標
    WordItem m_currentWord;                        // 本回合抽中的題目
    QSet<QTcpSocket*> m_guessedPlayers;            // 本回合已猜中的玩家集合
    QVector<WordItem> m_wordBank;                  // 內建題庫
    QTimer m_roundTimer;                           // 每秒倒數計時器
    QTimer m_nextRoundTimer;                       // 回合結束後的 3 秒緩衝計時器
};
