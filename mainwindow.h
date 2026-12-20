#pragma once

#include <QMainWindow>
#include "Protocol.h"

class CanvasWidget;
class GameServer;
class NetworkClient;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QListWidget;
class QTextBrowser;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onHostClicked();
    void onJoinClicked();
    void onExportClicked();
    void onChooseColorClicked();
    void onEraserToggled(bool checked);
    void onClearClicked();
    void onSendChatClicked();

    void onConnected();
    void onDisconnected();
    void onNetworkError(const QString &msg);
    void onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players);
    void onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind);

private:
    void setupUiLayout();
    void connectSignals();
    QString localIpAddress() const;

    Ui::MainWindow *ui;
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

    // 左側畫布與工具列
    CanvasWidget *m_canvas;
    QSlider *m_widthSlider;
    QLabel *m_widthLabel;
    QPushButton *m_colorBtn;
    QPushButton *m_eraserBtn;
    QPushButton *m_clearBtn;

    // 右側玩家列表與聊天室
    QListWidget *m_playerList;
    QTextBrowser *m_chatBrowser;
    QLineEdit *m_chatInput;
    QPushButton *m_sendBtn;
    QPushButton *m_startGameBtn;
    QLabel *m_gameInfoLabel;

};
