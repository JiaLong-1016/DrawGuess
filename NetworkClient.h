#pragma once

// 網路客戶端（每位玩家各有一個，房主也連自己）：用純文字「指令|參數\n」收發並轉成 signal

#include <QColor>
#include <QObject>
#include <QStringList>
#include <QTcpSocket>

class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject *parent = nullptr);

    void connectToServer(const QString &host, quint16 port, const QString &nickname); // 連線加入房間
    void disconnectFromServer();                                                      // 主動離開房間斷線
    int playerId() const { return m_playerId; }                                       // 取得自己的編號

    void sendLine(int x1, int y1, int x2, int y2, const QColor &color, int width);    // 送出一條線段
    void sendClear();                                                                 // 送出清空畫布
    void sendChat(const QString &text);                                               // 送出聊天或猜題

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &msg);
    void playerListReceived(const QStringList &players);    // 收到最新計分板清單
    void lineReceived(int x1, int y1, int x2, int y2, const QColor &color, int width);
    void clearReceived();
    void messageReceived(const QString &text);              // 收到一則聊天或系統訊息
    void roundStarted(int round, int total, int drawerId, const QString &hint, int sec);
    void wordReceived(const QString &word);                 // 畫家收到完整題目
    void tickReceived(int sec);                             // 收到倒數秒數
    void gameEnded();                                       // 遊戲結束

private:
    void sendRaw(const QString &msg);                       // 送出單行指令（自動補 \n）
    void handleLine(const QString &line);                   // 解析伺服器送來的一行指令

    QTcpSocket m_socket;                                    // 與伺服器溝通的 TCP 連線
    QString m_nickname;                                     // 玩家輸入的暱稱
    int m_playerId = 0;                                     // 伺服器分配的玩家編號
};
