#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "CanvasWidget.h"
#include "GameServer.h"
#include "NetworkClient.h"

#include <QColorDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPushButton>
#include <QSlider>
#include <QTextBrowser>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_server(new GameServer(this))
    , m_client(new NetworkClient(this))
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("多人連線互動白板 - DrawGuess"));
    setFixedSize(1280, 720);

    setupUiLayout();
    connectSignals();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupUiLayout()
{

    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(8);

    // 1. 頂部連線與狀態列
    auto *topLayout = new QHBoxLayout();
    m_startGameBtn = new QPushButton(QStringLiteral("開始遊戲"), this);
    m_startGameBtn->setEnabled(false); // 只有房主建立房間後可用
    m_gameInfoLabel = new QLabel(QStringLiteral("自由白板模式"), this);
    m_gameInfoLabel->setStyleSheet("color: #f39c12; font-weight: bold;");

    topLayout->addWidget(m_startGameBtn);
    topLayout->addSpacing(8);
    topLayout->addWidget(m_gameInfoLabel);

    m_statusLabel = new QLabel(QStringLiteral("● 未連線"), this);
    m_statusLabel->setStyleSheet("color: #c0392b; font-weight: bold;");

    m_nicknameEdit = new QLineEdit(QStringLiteral("玩家"), this);
    m_nicknameEdit->setPlaceholderText(QStringLiteral("暱稱"));
    m_nicknameEdit->setFixedWidth(110);

    m_ipEdit = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    m_ipEdit->setPlaceholderText(QStringLiteral("房主 IP"));
    m_ipEdit->setFixedWidth(130);

    m_portEdit = new QLineEdit(QStringLiteral("5555"), this);
    m_portEdit->setPlaceholderText(QStringLiteral("Port"));
    m_portEdit->setFixedWidth(70);

    m_hostBtn = new QPushButton(QStringLiteral("建立房間"), this);
    m_joinBtn = new QPushButton(QStringLiteral("加入房間"), this);
    m_exportBtn = new QPushButton(QStringLiteral("匯出圖片"), this);

    topLayout->addWidget(m_statusLabel);
    topLayout->addSpacing(12);
    topLayout->addWidget(new QLabel(QStringLiteral("暱稱:"), this));
    topLayout->addWidget(m_nicknameEdit);
    topLayout->addWidget(new QLabel(QStringLiteral("IP:"), this));
    topLayout->addWidget(m_ipEdit);
    topLayout->addWidget(new QLabel(QStringLiteral("Port:"), this));
    topLayout->addWidget(m_portEdit);
    topLayout->addWidget(m_hostBtn);
    topLayout->addWidget(m_joinBtn);
    topLayout->addStretch();
    topLayout->addWidget(m_exportBtn);
    rootLayout->addLayout(topLayout);

    // 2. 主內容區（左畫布 + 右聊天室）
    auto *bodyLayout = new QHBoxLayout();
    bodyLayout->setSpacing(12);

    // 左側：畫布 + 筆刷工具列
    auto *leftLayout = new QVBoxLayout();
    m_canvas = new CanvasWidget(this);
    m_canvas->setStyleSheet("border: 1px solid #999;");
    leftLayout->addWidget(m_canvas, 0, Qt::AlignCenter);

    auto *toolLayout = new QHBoxLayout();
    const QList<QPair<QString, QColor>> colors = {
        {QStringLiteral("黑"), Qt::black},
        {QStringLiteral("紅"), Qt::red},
        {QStringLiteral("橘"), QColor(255, 140, 0)},
        {QStringLiteral("黃"), QColor(255, 200, 0)},
        {QStringLiteral("綠"), QColor(34, 150, 80)},
        {QStringLiteral("藍"), QColor(30, 120, 220)}
    };
    for (const auto &pair : colors) {
        auto *btn = new QPushButton(this);
        btn->setFixedSize(28, 28);
        btn->setStyleSheet(QString("background-color: %1; border: 1px solid #555; border-radius: 14px;")
                               .arg(pair.second.name()));
        connect(btn, &QPushButton::clicked, this, [this, c = pair.second]() {
            m_canvas->setPenColor(c);
            m_eraserBtn->setChecked(false);
        });
        toolLayout->addWidget(btn);
    }

    m_colorBtn = new QPushButton(QStringLiteral("自訂顏色..."), this);
    m_widthLabel = new QLabel(QStringLiteral("粗細 8 px"), this);
    m_widthSlider = new QSlider(Qt::Horizontal, this);
    m_widthSlider->setRange(1, 40);
    m_widthSlider->setValue(8);
    m_widthSlider->setFixedWidth(140);

    m_eraserBtn = new QPushButton(QStringLiteral("橡皮擦"), this);
    m_eraserBtn->setCheckable(true);
    m_clearBtn = new QPushButton(QStringLiteral("清空畫布"), this);

    toolLayout->addSpacing(6);
    toolLayout->addWidget(m_colorBtn);
    toolLayout->addSpacing(12);
    toolLayout->addWidget(m_widthLabel);
    toolLayout->addWidget(m_widthSlider);
    toolLayout->addStretch();
    toolLayout->addWidget(m_eraserBtn);
    toolLayout->addWidget(m_clearBtn);
    leftLayout->addLayout(toolLayout);
    bodyLayout->addLayout(leftLayout, 7);

    // 右側：在線玩家 + 聊天室
    auto *rightLayout = new QVBoxLayout();
    rightLayout->addWidget(new QLabel(QStringLiteral("在線玩家 / 計分板"), this));
    m_playerList = new QListWidget(this);
    m_playerList->setFixedHeight(200);
    rightLayout->addWidget(m_playerList);

    rightLayout->addWidget(new QLabel(QStringLiteral("聊天與搶答"), this));
    m_chatBrowser = new QTextBrowser(this);
    rightLayout->addWidget(m_chatBrowser, 1);

    auto *chatInputLayout = new QHBoxLayout();
    m_chatInput = new QLineEdit(this);
    m_chatInput->setPlaceholderText(QStringLiteral("輸入訊息按 Enter 發送..."));
    m_sendBtn = new QPushButton(QStringLiteral("發送"), this);
    chatInputLayout->addWidget(m_chatInput);
    chatInputLayout->addWidget(m_sendBtn);
    rightLayout->addLayout(chatInputLayout);

    bodyLayout->addLayout(rightLayout, 3);
    rootLayout->addLayout(bodyLayout, 1);

    setCentralWidget(central);
}

void MainWindow::connectSignals()
{
    connect(m_startGameBtn, &QPushButton::clicked, m_server, &GameServer::startGame);

    connect(m_client, &NetworkClient::roundStarted, this,
            [this](int round, int total, quint32 drawerId, const QString &hint, int timeLeft) {
                const bool isDrawer = (drawerId == m_client->playerId());
                m_canvas->setDrawingEnabled(isDrawer);
                m_clearBtn->setEnabled(isDrawer);
                m_chatInput->setEnabled(!isDrawer);
                m_chatInput->setPlaceholderText(isDrawer ? QStringLiteral("畫家不可輸入答案")
                                                         : QStringLiteral("輸入你的答案..."));
                // 秒數只顯示在視窗標題（每秒更新），這裡不放秒數以免顯示舊的數字
                m_gameInfoLabel->setText(QStringLiteral("第 %1/%2 回合 | 提示：%3")
                                             .arg(round).arg(total).arg(hint));
                setWindowTitle(QStringLiteral("你畫我猜 - 剩餘 %1 秒").arg(timeLeft));
            });

    connect(m_client, &NetworkClient::wordReceived, this, [this](const QString &word) {
        // 接在回合資訊後面，不要蓋掉
        m_gameInfoLabel->setText(m_gameInfoLabel->text() + QStringLiteral(" | 【你是畫家】題目：%1").arg(word));
    });

    connect(m_client, &NetworkClient::tickReceived, this, [this](int timeLeft) {
        // 更新視窗標題顯示秒數，簡單清楚不閃爍
        setWindowTitle(QStringLiteral("你畫我猜 - 剩餘 %1 秒").arg(timeLeft));
    });

    // 回合結束到下一回合開始的 3 秒內，誰都不能畫
    connect(m_client, &NetworkClient::roundEnded, this, [this]() {
        m_canvas->setDrawingEnabled(false);
        m_clearBtn->setEnabled(false);
    });

    connect(m_client, &NetworkClient::gameEnded, this, [this]() {
        m_canvas->setDrawingEnabled(true);
        m_clearBtn->setEnabled(true);
        m_chatInput->setEnabled(true);
        m_gameInfoLabel->setText(QStringLiteral("遊戲結束（自由白板）"));
        setWindowTitle(QStringLiteral("多人連線互動白板 - DrawGuess"));
    });

    connect(m_hostBtn, &QPushButton::clicked, this, &MainWindow::onHostClicked);
    connect(m_joinBtn, &QPushButton::clicked, this, &MainWindow::onJoinClicked);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    connect(m_colorBtn, &QPushButton::clicked, this, &MainWindow::onChooseColorClicked);
    connect(m_eraserBtn, &QPushButton::toggled, this, &MainWindow::onEraserToggled);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearClicked);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSendChatClicked);
    connect(m_chatInput, &QLineEdit::returnPressed, this, &MainWindow::onSendChatClicked);

    connect(m_widthSlider, &QSlider::valueChanged, this, [this](int val) {
        m_widthLabel->setText(QStringLiteral("粗細 %1 px").arg(val));
        m_canvas->setPenWidth(val);
    });

    // 畫布 <-> 網路同步
    connect(m_canvas, &CanvasWidget::strokesReady, m_client, &NetworkClient::sendStrokes);
    connect(m_client, &NetworkClient::strokeReceived, m_canvas, &CanvasWidget::applyRemoteSegments);
    connect(m_client, &NetworkClient::clearReceived, m_canvas, &CanvasWidget::clearCanvas);

    // 連線與聊天狀態
    connect(m_client, &NetworkClient::connected, this, &MainWindow::onConnected);
    connect(m_client, &NetworkClient::disconnected, this, &MainWindow::onDisconnected);
    connect(m_client, &NetworkClient::errorOccurred, this, &MainWindow::onNetworkError);
    connect(m_client, &NetworkClient::playerListReceived, this, &MainWindow::onPlayerListReceived);
    connect(m_client, &NetworkClient::chatReceived, this, &MainWindow::onChatReceived);
}

QString MainWindow::localIpAddress() const
{
    for (const auto &addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            return addr.toString();
        }
    }
    return QStringLiteral("127.0.0.1");
}

void MainWindow::onHostClicked()
{
    const quint16 port = m_portEdit->text().toUShort();
    if (!m_server->startListen(port)) {
        QMessageBox::critical(this, QStringLiteral("錯誤"), QStringLiteral("無法啟動伺服器！"));
        return;
    }
    m_client->connectToServer(QStringLiteral("127.0.0.1"), port, m_nicknameEdit->text());
    m_chatBrowser->append(QStringLiteral("<i style='color:gray;'>[本機 IP] %1 : %2</i>")
                              .arg(localIpAddress()).arg(port));
    m_startGameBtn->setEnabled(true);

}

void MainWindow::onJoinClicked()
{
    const QString ip = m_ipEdit->text().trimmed();
    const quint16 port = m_portEdit->text().toUShort();
    m_client->connectToServer(ip, port, m_nicknameEdit->text());
}

void MainWindow::onExportClicked()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("匯出畫作"), QStringLiteral("drawguess.png"),
        QStringLiteral("PNG 圖片 (*.png);;JPEG 圖片 (*.jpg)"));
    if (!path.isEmpty()) {
        if (!m_canvas->saveImage(path)) {
            QMessageBox::warning(this, QStringLiteral("失敗"), QStringLiteral("儲存圖片失敗"));
        }
    }
}

void MainWindow::onChooseColorClicked()
{
    const QColor c = QColorDialog::getColor(Qt::black, this, QStringLiteral("選擇畫筆顏色"));
    if (c.isValid()) {
        m_canvas->setPenColor(c);
        m_eraserBtn->setChecked(false);
    }
}

void MainWindow::onEraserToggled(bool checked)
{
    m_canvas->setEraserMode(checked);
}

void MainWindow::onClearClicked()
{
    m_canvas->clearCanvas();
    m_client->sendClear();
}

void MainWindow::onSendChatClicked()
{
    const QString text = m_chatInput->text().trimmed();
    if (text.isEmpty()) {
        return;
    }
    m_client->sendChat(text);
    m_chatInput->clear();
}

void MainWindow::onConnected()
{
    m_statusLabel->setText(QStringLiteral("● 已連線"));
    m_statusLabel->setStyleSheet("color: #27ae60; font-weight: bold;");
    m_hostBtn->setEnabled(false);
    m_joinBtn->setEnabled(false);
}

void MainWindow::onDisconnected()
{
    m_statusLabel->setText(QStringLiteral("● 已斷線"));
    m_statusLabel->setStyleSheet("color: #c0392b; font-weight: bold;");
    m_hostBtn->setEnabled(true);
    m_joinBtn->setEnabled(true);
}

void MainWindow::onNetworkError(const QString &msg)
{
    m_chatBrowser->append(QStringLiteral("<i style='color:#c0392b;'>[連線錯誤] %1</i>").arg(msg));
}

void MainWindow::onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players)
{
    m_playerList->clear();
    for (const auto &p : players) {
        QString line = QStringLiteral("%1 （%2 分）").arg(p.nickname).arg(p.score);
        if (p.isDrawer) {
            line.prepend(QStringLiteral("[畫家] "));
        }
        m_playerList->addItem(line);
    }
}

void MainWindow::onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind)
{
    switch (kind) {
    case Protocol::ChatKind::System:
        m_chatBrowser->append(QStringLiteral("<i style='color:#666;'>%1：%2</i>")
                                  .arg(sender.toHtmlEscaped(), text.toHtmlEscaped()));
        break;
    case Protocol::ChatKind::Correct:
        m_chatBrowser->append(QStringLiteral("<b style='color:#27ae60;'>★ %1</b>")
                                  .arg(text.toHtmlEscaped()));
        break;
    default:
        m_chatBrowser->append(QStringLiteral("<b>%1：</b>%2")
                                  .arg(sender.toHtmlEscaped(), text.toHtmlEscaped()));
        break;
    }
}
