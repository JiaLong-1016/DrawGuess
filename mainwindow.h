#pragma once

// 主視窗：排版所有介面元件，並透過 signal / slot 把按鈕、畫布、伺服器與客戶端接起來

#include <QMainWindow>

class CanvasWidget;
class GameServer;
class NetworkClient;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTextBrowser;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onHostClicked();                                   // 建立房間（啟動伺服器並連自己）
    void onJoinClicked();                                   // 加入別人的房間
    void onLeaveClicked();                                  // 離開房間（房主會同時關閉伺服器）
    void onSendChatClicked();                               // 送出聊天或猜題
    void onConnected();                                     // 連上房間後更新按鈕
    void onDisconnected();                                  // 離開或斷線後重設介面
    void onRoundStarted(int round, int total, int drawerId, const QString &hint, int sec);

private:
    void setupUi();                                         // 建立畫面排版
    void connectSignals();                                  // 串接所有元件的 signal 與 slot
    void resetToIdle(const QString &banner);                // 恢復為自由白板狀態
    QString localIp() const;                                // 取得本機區網 IPv4（方便朋友加入）

    GameServer *m_server;                                   // 本機伺服器（房主開房用）
    NetworkClient *m_client;                                // 網路客戶端（所有人都用）
    bool m_isHost = false;                                  // 自己是否為目前房間的房主

    QLabel *m_statusLabel, *m_roundLabel, *m_wordLabel, *m_timerLabel;
    QLineEdit *m_nameEdit, *m_ipEdit, *m_portEdit, *m_chatInput;
    QPushButton *m_startBtn, *m_hostBtn, *m_joinBtn, *m_leaveBtn, *m_clearBtn, *m_sendBtn;
    CanvasWidget *m_canvas;                                 // 繪圖畫布
    QListWidget *m_playerList;                              // 右上計分板
    QTextBrowser *m_chatBox;                                // 右下聊天室
};
