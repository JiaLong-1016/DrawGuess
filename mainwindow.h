#pragma once

// 主視窗：排版所有介面元件，並把「按鈕 / 畫布 / 網路」三者用 signal-slot 接起來。
// 房主按「建立房間」時，同一個程式會同時啟動 GameServer，並用 NetworkClient 連到自己。

#include <QMainWindow>
#include "Protocol.h"

class CanvasWidget;
class GameServer;
class NetworkClient;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QListWidget;
class QTextBrowser;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onHostClicked();
    void onJoinClicked();
    void onExportClicked();
    void onChooseColorClicked();
    void onEraserToggled(bool checked);
    void onClearClicked();
    void onUndoClicked();
    void onToggleFullScreen();
    void onSendChatClicked();

    void onConnected();
    void onDisconnected();
    void onNetworkError(const QString &msg);
    void onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players);
    void onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind);

    // 遊戲流程（伺服器送來的通知）
    void onRoundStarted(int round, int total, quint32 drawerId, const QString &hint, int timeLeft);
    void onWordReceived(const QString &word);
    void onTick(int timeLeft);
    void onRoundEnded();
    void onGameEnded();

protected:
    // F11 切換全螢幕、Esc 離開全螢幕
    void keyPressEvent(QKeyEvent *event) override;

private:
    void setupUiLayout();
    void connectSignals();
    void updateUndoButton();
    QString localIpAddress() const;

    GameServer *m_server;
    NetworkClient *m_client;

    // 頂部連線列
    QLabel *m_statusLabel;
    QLineEdit *m_nicknameEdit;
    QLineEdit *m_ipEdit;
    QLineEdit *m_portEdit;
    QPushButton *m_hostBtn;
    QPushButton *m_joinBtn;
    QPushButton *m_exportBtn;
    QPushButton *m_fullscreenBtn;

    // 回合資訊列（題目要夠大、一眼就看得到）
    QLabel *m_wordLabel;
    QLabel *m_timerLabel;

    // 左側畫布與工具列
    CanvasWidget *m_canvas;
    QSlider *m_widthSlider;
    QLabel *m_widthLabel;
    QPushButton *m_colorBtn;
    QPushButton *m_eraserBtn;
    QPushButton *m_undoBtn;
    QPushButton *m_clearBtn;
    bool m_undoAvailable = false; // 畫布上還有沒有自己的筆畫可以退

    // 右側玩家列表與聊天室
    QListWidget *m_playerList;
    QTextBrowser *m_chatBrowser;
    QLineEdit *m_chatInput;
    QPushButton *m_sendBtn;
    QPushButton *m_startGameBtn;
    QLabel *m_gameInfoLabel;

};
