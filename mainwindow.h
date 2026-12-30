#pragma once

// 主視窗：負責介面排版，並透過 signal / slot 把按鈕、畫布、伺服器與客戶端串起來

#include "Protocol.h"
#include <QMainWindow>

class CanvasWidget;
class GameServer;
class NetworkClient;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QTextBrowser;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onHostClicked();        // 建立房間（啟動伺服器並讓自己連進去）
    void onJoinClicked();        // 加入別人開的房間
    void onLeaveClicked();       // 離開房間（房主同時會關閉伺服器）
    void onExportClicked();      // 匯出畫布圖片
    void onChooseColorClicked(); // 開啟自訂顏色選取器
    void onClearClicked();       // 清空畫布並通知所有人
    void onUndoClicked();        // 復原自己的上一筆並通知所有人
    void onSendChatClicked();    // 發送聊天或猜題答案

    void onConnected();          // 連線成功後更新介面按鈕
    void onDisconnected();       // 離開房間或斷線後重設回初始介面
    void onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players);
    void onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind);

    // 伺服器送來的遊戲流程通知
    void onRoundStarted(int round, int total, quint32 drawerId, const QString &hint, int timeLeft);
    void onWordReceived(const QString &word);
    void onRoundEnded();
    void onGameEnded();

private:
    void setupUi();                                // 建立視窗元件與版面配置
    void connectSignals();                         // 連接所有 signal 與 slot
    void resetToIdle(const QString &wordBanner);   // 重設回自由白板狀態（遊戲結束與離房共用）
    void updateUndoButton();                       // 同步更新復原按鈕是否可點
    QString localIpAddress() const;                // 取得本機區域網路 IPv4（方便朋友連線）

    GameServer *m_server;                          // 本機伺服器（開房時啟用）
    NetworkClient *m_client;                       // 網路客戶端（房主與房客皆使用）
    bool m_isHost = false;                         // 自己是否為目前房間的房主
    bool m_undoAvailable = false;                  // 畫布上是否有自己的筆畫可復原

    // 頂部連線列
    QLabel *m_statusLabel, *m_gameInfoLabel, *m_wordLabel, *m_timerLabel, *m_widthLabel;
    QLineEdit *m_nicknameEdit, *m_ipEdit, *m_portEdit, *m_chatInput;
    QPushButton *m_startGameBtn, *m_hostBtn, *m_joinBtn, *m_leaveBtn, *m_exportBtn;
    QPushButton *m_colorBtn, *m_eraserBtn, *m_undoBtn, *m_clearBtn, *m_sendBtn;
    CanvasWidget *m_canvas;                        // 中央繪圖白板
    QSlider *m_widthSlider;                        // 筆刷粗細拉桿
    QListWidget *m_playerList;                     // 右上在線玩家與分數列表
    QTextBrowser *m_chatBrowser;                   // 右下聊天室與系統訊息
};
