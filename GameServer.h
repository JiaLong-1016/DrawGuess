#pragma once

// 遊戲伺服器（房主電腦執行）：用純文字「指令|參數\n」管理連線、轉發筆畫與執行你畫我猜規則

#include <QList>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

class GameServer : public QObject {
    Q_OBJECT
public:
    explicit GameServer(QObject *parent = nullptr);

    bool startListen(quint16 port = 5555);                  // 開啟房間監聽指定 Port
    void stop();                                            // 關閉房間並斷開所有玩家（房主離開時）
    void startGame();                                       // 房主按「開始遊戲」啟動回合

private slots:
    void onNewConnection();                                 // 接收新玩家連線
    void onClientDisconnected();                            // 處理玩家離開或斷線
    void onTick();                                          // 每秒倒數計時

private:
    struct Player {                                         // 每位在線玩家的資料
        QTcpSocket *socket = nullptr;                       // 玩家的 TCP 連線
        int id = 0;                                         // 唯一編號（從 1 起算）
        QString name;                                       // 暱稱
        int score = 0;                                      // 分數
    };

    int findPlayer(QTcpSocket *socket) const;               // 依連線找出該玩家在清單中的索引
    void handleLine(QTcpSocket *sender, const QString &line); // 解析並處理一則文字指令
    void sendLine(QTcpSocket *socket, const QString &msg);  // 單獨送出一行指令（自動補 \n）
    void broadcast(const QString &msg, QTcpSocket *exclude = nullptr); // 廣播給所有玩家
    void sendPlayerList();                                  // 廣播最新計分板
    void startNextRound();                                  // 進入下一回合，或人數不足／打完結束遊戲
    QString roundStartMessage() const;                      // 組裝 ROUND 開局指令

    QTcpServer m_server;                                    // TCP 伺服器
    QList<Player> m_players;                                // 所有玩家（依加入順序排列）
    int m_nextId = 1;                                       // 下一個分配的玩家編號

    bool m_inGame = false;                                  // 是否在遊戲中（false = 自由白板）
    int m_round = 0, m_totalRounds = 3, m_timeLeft = 60, m_drawerTurn = 0;
    QTcpSocket *m_drawer = nullptr;                         // 本回合畫家的連線
    QString m_word;                                         // 本回合題目答案
    QSet<QTcpSocket*> m_guessed;                            // 本回合已猜中的玩家
    QStringList m_words;                                    // 內建題庫
    QTimer m_timer;                                         // 每秒倒數計時器
};
