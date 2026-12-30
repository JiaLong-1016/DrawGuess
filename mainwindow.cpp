#include "mainwindow.h"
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

// 題目大字框的三種樣式：待機、猜題者提示、畫家高對比題目
static const char *kWordIdle   = "font-size:18px; color:#7f8c8d; background:#f5f6f7; border:1px dashed #cfd4d8; border-radius:8px; padding:6px 20px;";
static const char *kWordHint   = "font-size:24px; font-weight:bold; color:#2c3e50; background:#ecf0f1; border:2px solid #bdc3c7; border-radius:8px; padding:6px 20px; letter-spacing:3px;";
static const char *kWordDrawer = "font-size:26px; font-weight:bold; color:#fff; background:#2c3e50; border:2px solid #f39c12; border-radius:8px; padding:6px 20px; letter-spacing:2px;";

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_server(new GameServer(this)), m_client(new NetworkClient(this))
{
    setWindowTitle("多人連線互動白板 - DrawGuess");
    setMinimumSize(1140, 690);                               // 視窗最小尺寸，避免元件被壓縮
    resize(1240, 720);
    setupUi();                                               // 建立畫面元件
    connectSignals();                                        // 綁定所有事件
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(10, 10, 10, 10);

    // 1. 頂部連線與操作列
    auto *top = new QHBoxLayout();
    m_startGameBtn = new QPushButton("開始遊戲", this);
    m_startGameBtn->setEnabled(false);                       // 僅房主連上後可用
    m_statusLabel = new QLabel("● 未連線", this);
    m_statusLabel->setStyleSheet("color:#c0392b; font-weight:bold;");
    m_nicknameEdit = new QLineEdit("玩家", this);     m_nicknameEdit->setFixedWidth(100);
    m_ipEdit = new QLineEdit("127.0.0.1", this);     m_ipEdit->setFixedWidth(120);
    m_portEdit = new QLineEdit("5555", this);        m_portEdit->setFixedWidth(65);
    m_hostBtn = new QPushButton("建立房間", this);
    m_joinBtn = new QPushButton("加入房間", this);
    m_leaveBtn = new QPushButton("離開房間", this);
    m_leaveBtn->setEnabled(false);                           // 連線進房間後才可點擊離開
    m_exportBtn = new QPushButton("匯出圖片", this);

    top->addWidget(m_startGameBtn);
    top->addWidget(m_statusLabel);
    top->addWidget(new QLabel("暱稱:", this)); top->addWidget(m_nicknameEdit);
    top->addWidget(new QLabel("IP:", this));   top->addWidget(m_ipEdit);
    top->addWidget(new QLabel("Port:", this)); top->addWidget(m_portEdit);
    top->addWidget(m_hostBtn);
    top->addWidget(m_joinBtn);
    top->addWidget(m_leaveBtn);
    top->addStretch();
    top->addWidget(m_exportBtn);
    root->addLayout(top);

    // 2. 主內容區：左側（題目列 + 畫布 + 工具列）＋ 右側（玩家計分板 + 聊天室）
    auto *body = new QHBoxLayout();
    auto *left = new QVBoxLayout();

    // 回合資訊列：左回合數、中大字題目、右倒數秒數
    auto *info = new QHBoxLayout();
    m_gameInfoLabel = new QLabel("自由白板", this);
    m_gameInfoLabel->setStyleSheet("color:#f39c12; font-size:15px; font-weight:bold;");
    m_wordLabel = new QLabel("自由白板模式（尚未開始遊戲）", this);
    m_wordLabel->setAlignment(Qt::AlignCenter);
    m_wordLabel->setMinimumHeight(46);
    m_wordLabel->setStyleSheet(kWordIdle);
    m_timerLabel = new QLabel(this);
    m_timerLabel->setMinimumWidth(90);
    m_timerLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_timerLabel->setStyleSheet("color:#c0392b; font-size:22px; font-weight:bold;");
    info->addWidget(m_gameInfoLabel); info->addStretch();
    info->addWidget(m_wordLabel);     info->addStretch();
    info->addWidget(m_timerLabel);
    left->addLayout(info);

    // 畫布本體
    m_canvas = new CanvasWidget(this);
    m_canvas->setStyleSheet("border:1px solid #999;");
    left->addWidget(m_canvas, 0, Qt::AlignCenter);

    // 畫筆工具列（6 個快速色圓點 + 自訂顏色 + 粗細 + 復原 + 橡皮擦 + 清空）
    auto *tools = new QHBoxLayout();
    const QList<QColor> colors = { Qt::black, Qt::red, QColor(255,140,0), QColor(255,200,0), QColor(34,150,80), QColor(30,120,220) };
    for (const QColor &c : colors) {
        auto *btn = new QPushButton(this);
        btn->setFixedSize(28, 28);
        btn->setStyleSheet(QString("background:%1; border:1px solid #555; border-radius:14px;").arg(c.name()));
        connect(btn, &QPushButton::clicked, this, [this, c]() { m_canvas->setPenColor(c); m_eraserBtn->setChecked(false); });
        tools->addWidget(btn);
    }
    m_colorBtn = new QPushButton("自訂顏色...", this);
    m_widthLabel = new QLabel("粗細 8 px", this);
    m_widthSlider = new QSlider(Qt::Horizontal, this);
    m_widthSlider->setRange(1, 40); m_widthSlider->setValue(8); m_widthSlider->setFixedWidth(130);
    m_undoBtn = new QPushButton("← 復原", this);
    m_undoBtn->setShortcut(QKeySequence::Undo);              // 支援 Ctrl+Z 快捷鍵
    m_undoBtn->setEnabled(false);
    m_eraserBtn = new QPushButton("橡皮擦", this);           m_eraserBtn->setCheckable(true);
    m_clearBtn = new QPushButton("清空畫布", this);

    tools->addWidget(m_colorBtn); tools->addWidget(m_widthLabel); tools->addWidget(m_widthSlider);
    tools->addStretch();
    tools->addWidget(m_undoBtn); tools->addWidget(m_eraserBtn); tools->addWidget(m_clearBtn);
    left->addLayout(tools);
    left->addStretch();
    body->addLayout(left, 7);

    // 右側：在線玩家列表與聊天猜題區
    auto *right = new QVBoxLayout();
    right->addWidget(new QLabel("在線玩家 / 計分板", this));
    m_playerList = new QListWidget(this); m_playerList->setFixedHeight(200);
    right->addWidget(m_playerList);
    right->addWidget(new QLabel("聊天與搶答", this));
    m_chatBrowser = new QTextBrowser(this);
    right->addWidget(m_chatBrowser, 1);

    auto *chatRow = new QHBoxLayout();
    m_chatInput = new QLineEdit(this); m_chatInput->setPlaceholderText("輸入訊息按 Enter 發送...");
    m_sendBtn = new QPushButton("發送", this);
    chatRow->addWidget(m_chatInput); chatRow->addWidget(m_sendBtn);
    right->addLayout(chatRow);

    body->addLayout(right, 3);
    root->addLayout(body, 1);
    setCentralWidget(central);
}

void MainWindow::connectSignals()
{
    // 按鈕與輸入控制
    connect(m_startGameBtn, &QPushButton::clicked, m_server, &GameServer::startGame);
    connect(m_hostBtn, &QPushButton::clicked, this, &MainWindow::onHostClicked);
    connect(m_joinBtn, &QPushButton::clicked, this, &MainWindow::onJoinClicked);
    connect(m_leaveBtn, &QPushButton::clicked, this, &MainWindow::onLeaveClicked);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    connect(m_colorBtn, &QPushButton::clicked, this, &MainWindow::onChooseColorClicked);
    connect(m_eraserBtn, &QPushButton::toggled, m_canvas, &CanvasWidget::setEraserMode);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearClicked);
    connect(m_undoBtn, &QPushButton::clicked, this, &MainWindow::onUndoClicked);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSendChatClicked);
    connect(m_chatInput, &QLineEdit::returnPressed, this, &MainWindow::onSendChatClicked);
    connect(m_widthSlider, &QSlider::valueChanged, this, [this](int v) {
        m_widthLabel->setText(QString("粗細 %1 px").arg(v)); m_canvas->setPenWidth(v);
    });

    // 畫布 <-> 網路同步
    connect(m_canvas, &CanvasWidget::strokesReady, m_client, &NetworkClient::sendStrokes);
    connect(m_client, &NetworkClient::strokeReceived, m_canvas, &CanvasWidget::applyRemoteSegments);
    connect(m_client, &NetworkClient::clearReceived, m_canvas, &CanvasWidget::clearCanvas);
    connect(m_client, &NetworkClient::undoReceived, m_canvas, &CanvasWidget::undoStrokeBy);
    connect(m_canvas, &CanvasWidget::undoAvailabilityChanged, this, [this](bool ok) {
        m_undoAvailable = ok; updateUndoButton();
    });

    // 連線狀態與遊戲流程事件
    connect(m_client, &NetworkClient::connected, this, &MainWindow::onConnected);
    connect(m_client, &NetworkClient::disconnected, this, &MainWindow::onDisconnected);
    connect(m_client, &NetworkClient::errorOccurred, this, [this](const QString &msg) {
        m_chatBrowser->append(QString("<i style='color:#c0392b;'>[連線錯誤] %1</i>").arg(msg));
    });
    connect(m_client, &NetworkClient::playerListReceived, this, &MainWindow::onPlayerListReceived);
    connect(m_client, &NetworkClient::chatReceived, this, &MainWindow::onChatReceived);
    connect(m_client, &NetworkClient::roundStarted, this, &MainWindow::onRoundStarted);
    connect(m_client, &NetworkClient::wordReceived, this, &MainWindow::onWordReceived);
    connect(m_client, &NetworkClient::tickReceived, this, [this](int sec) {
        m_timerLabel->setText(QString("%1 秒").arg(sec));
        setWindowTitle(QString("你畫我猜 - 剩餘 %1 秒").arg(sec));
    });
    connect(m_client, &NetworkClient::roundEnded, this, &MainWindow::onRoundEnded);
    connect(m_client, &NetworkClient::gameEnded, this, &MainWindow::onGameEnded);
}

QString MainWindow::localIpAddress() const
{
    for (const QHostAddress &addr : QNetworkInterface::allAddresses())
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) return addr.toString();
    return "127.0.0.1";
}

void MainWindow::onHostClicked()
{
    const quint16 port = m_portEdit->text().toUShort();
    if (port == 0 || !m_server->startListen(port)) {         // 檢查埠號並啟動本機伺服器
        QMessageBox::critical(this, "錯誤", "無法啟動伺服器（請檢查 Port 是否正確或已被占用）！");
        return;
    }
    m_isHost = true;                                         // 標記自己為房主
    m_client->connectToServer("127.0.0.1", port, m_nicknameEdit->text()); // 房主連到自己的伺服器
    m_chatBrowser->append(QString("<i style='color:gray;'>[本機 IP] %1 : %2</i>").arg(localIpAddress()).arg(port));
}

void MainWindow::onJoinClicked()
{
    m_isHost = false;                                        // 一般加入房間為房客身分
    m_client->connectToServer(m_ipEdit->text().trimmed(), m_portEdit->text().toUShort(), m_nicknameEdit->text());
}

void MainWindow::onLeaveClicked()
{
    m_client->disconnectFromServer();                        // 斷開自己的 TCP 連線
    m_server->stop();                                        // 若身為房主，順便關閉房間伺服器
}

void MainWindow::onExportClicked()
{
    const QString path = QFileDialog::getSaveFileName(this, "匯出畫作", "drawguess.png", "PNG (*.png);;JPEG (*.jpg)");
    if (!path.isEmpty() && !m_canvas->saveImage(path)) QMessageBox::warning(this, "失敗", "儲存圖片失敗");
}

void MainWindow::onChooseColorClicked()
{
    const QColor c = QColorDialog::getColor(Qt::black, this, "選擇畫筆顏色");
    if (c.isValid()) { m_canvas->setPenColor(c); m_eraserBtn->setChecked(false); }
}

void MainWindow::onClearClicked() { m_canvas->clearCanvas(); m_client->sendClear(); } // 先清本機再通知他人

void MainWindow::onUndoClicked() { if (m_canvas->undoLocalStroke()) m_client->sendUndo(); } // 真的有退掉才廣播

void MainWindow::onSendChatClicked()
{
    const QString text = m_chatInput->text().trimmed();
    if (text.isEmpty()) return;
    m_client->sendChat(text);
    m_chatInput->clear();
}

void MainWindow::onConnected()
{
    m_statusLabel->setText("● 已連線");
    m_statusLabel->setStyleSheet("color:#27ae60; font-weight:bold;");
    m_hostBtn->setEnabled(false);                            // 已在房間內不可重複建房或加房
    m_joinBtn->setEnabled(false);
    m_leaveBtn->setEnabled(true);                            // 啟用離開房間按鈕
    m_startGameBtn->setEnabled(m_isHost);                    // 只有房主能按「開始遊戲」
}

void MainWindow::onDisconnected()
{
    m_statusLabel->setText("● 未連線");
    m_statusLabel->setStyleSheet("color:#c0392b; font-weight:bold;");
    m_isHost = false;
    m_hostBtn->setEnabled(true);                             // 恢復可重新建立或加入房間
    m_joinBtn->setEnabled(true);
    m_leaveBtn->setEnabled(false);
    m_startGameBtn->setEnabled(false);
    m_playerList->clear();                                   // 清空上一間房的玩家清單
    m_canvas->clearCanvas();                                 // 清空畫布避免殘留舊圖
    resetToIdle("自由白板模式（尚未開始遊戲）");
    m_chatBrowser->append("<i style='color:#666;'>系統：已離開房間或與伺服器斷線</i>");
}

void MainWindow::onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players)
{
    m_playerList->clear();
    for (const Protocol::PlayerInfo &p : players)
        m_playerList->addItem(QString("%1%2 （%3 分）").arg(p.isDrawer ? "[畫家] " : "", p.nickname).arg(p.score));
}

void MainWindow::onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind)
{
    const QString s = sender.toHtmlEscaped(), t = text.toHtmlEscaped(); // 跳脫 HTML 防止格式錯亂
    if (kind == Protocol::ChatKind::System)       m_chatBrowser->append(QString("<i style='color:#666;'>%1：%2</i>").arg(s, t));
    else if (kind == Protocol::ChatKind::Correct) m_chatBrowser->append(QString("<b style='color:#27ae60;'>★ %1</b>").arg(t));
    else                                          m_chatBrowser->append(QString("<b>%1：</b>%2").arg(s, t));
}

void MainWindow::onRoundStarted(int round, int total, quint32 drawerId, const QString &hint, int timeLeft)
{
    const bool isDrawer = (drawerId == m_client->playerId()); // 比對 ID 判斷本回合自己是不是畫家
    m_canvas->setDrawingEnabled(isDrawer);                    // 只有畫家能畫圖與清空
    m_clearBtn->setEnabled(isDrawer);
    updateUndoButton();
    m_chatInput->setEnabled(!isDrawer);                       // 畫家不可打字（防劇透）
    m_chatInput->setPlaceholderText(isDrawer ? "畫家不可輸入答案" : "輸入你的答案...");

    m_gameInfoLabel->setText(QString("第 %1 / %2 回合").arg(round).arg(total));
    m_wordLabel->setStyleSheet(kWordHint);                    // 猜題者顯示字數與類別提示
    m_wordLabel->setText(QString("提示：%1").arg(hint));
    m_timerLabel->setText(QString("%1 秒").arg(timeLeft));
    setWindowTitle(QString("你畫我猜 - 剩餘 %1 秒").arg(timeLeft));
}

void MainWindow::onWordReceived(const QString &word)
{
    m_wordLabel->setStyleSheet(kWordDrawer);                  // 畫家專屬高對比大字題目框
    m_wordLabel->setText(QString("✏ 你是畫家　題目：%1").arg(word));
}

void MainWindow::onRoundEnded()
{
    m_canvas->setDrawingEnabled(false);                       // 回合結束後 3 秒緩衝內全員鎖畫
    m_clearBtn->setEnabled(false);
    updateUndoButton();
    m_timerLabel->clear();
}

void MainWindow::onGameEnded() { resetToIdle("遊戲結束（自由白板模式）"); }

void MainWindow::resetToIdle(const QString &wordBanner)
{
    m_canvas->setDrawingEnabled(true);                        // 解鎖畫布回自由白板
    m_clearBtn->setEnabled(true);
    updateUndoButton();
    m_chatInput->setEnabled(true);                            // 解鎖聊天輸入
    m_chatInput->setPlaceholderText("輸入訊息按 Enter 發送...");
    m_gameInfoLabel->setText("自由白板");
    m_wordLabel->setStyleSheet(kWordIdle);
    m_wordLabel->setText(wordBanner);
    m_timerLabel->clear();
    setWindowTitle("多人連線互動白板 - DrawGuess");
}

void MainWindow::updateUndoButton()
{
    m_undoBtn->setEnabled(m_clearBtn->isEnabled() && m_undoAvailable); // 能畫畫且有自己的筆畫才啟用復原
}
