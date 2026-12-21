#include "mainwindow.h"
#include "CanvasWidget.h"
#include "GameServer.h"
#include "NetworkClient.h"

#include <QColorDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPushButton>
#include <QSlider>
#include <QTextBrowser>
#include <QVBoxLayout>

// 題目框的三種樣式：沒在遊戲中、你是猜題的人（只看得到提示）、你是畫家（看得到答案）
static const char *kWordStyleIdle =
    "font-size:18px; color:#95a5a6; background:#f5f6f7;"
    "border:1px dashed #cfd4d8; border-radius:8px; padding:6px 20px;";
static const char *kWordStyleHint =
    "font-size:24px; font-weight:bold; color:#2c3e50; background:#ecf0f1;"
    "border:2px solid #bdc3c7; border-radius:8px; padding:6px 20px; letter-spacing:3px;";
static const char *kWordStyleDrawer =
    "font-size:26px; font-weight:bold; color:#ffffff; background:#2c3e50;"
    "border:2px solid #f39c12; border-radius:8px; padding:6px 20px; letter-spacing:2px;";

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_server(new GameServer(this))
    , m_client(new NetworkClient(this))
{
    setWindowTitle("多人連線互動白板 - DrawGuess");
    // 不能用 setFixedSize，否則視窗沒辦法放大，也就進不了全螢幕
    setMinimumSize(1120, 680);
    resize(1280, 720);

    setupUiLayout();
    connectSignals();
}

void MainWindow::setupUiLayout()
{
    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(10, 10, 10, 10);
    rootLayout->setSpacing(8);

    // 1. 頂部連線與狀態列
    auto *topLayout = new QHBoxLayout();
    m_startGameBtn = new QPushButton("開始遊戲", this);
    m_startGameBtn->setEnabled(false); // 只有房主建立房間後可用
    // 回合編號改放到畫布上方的資訊列，和題目擺在一起
    m_gameInfoLabel = new QLabel("自由白板", this);
    m_gameInfoLabel->setStyleSheet("color:#f39c12; font-size:15px; font-weight:bold;");

    topLayout->addWidget(m_startGameBtn);
    topLayout->addSpacing(8);

    m_statusLabel = new QLabel("● 未連線", this);
    m_statusLabel->setStyleSheet("color: #c0392b; font-weight: bold;");

    m_nicknameEdit = new QLineEdit("玩家", this);
    m_nicknameEdit->setPlaceholderText("暱稱");
    m_nicknameEdit->setFixedWidth(110);

    m_ipEdit = new QLineEdit("127.0.0.1", this);
    m_ipEdit->setPlaceholderText("房主 IP");
    m_ipEdit->setFixedWidth(130);

    m_portEdit = new QLineEdit("5555", this);
    m_portEdit->setPlaceholderText("Port");
    m_portEdit->setFixedWidth(70);

    m_hostBtn = new QPushButton("建立房間", this);
    m_joinBtn = new QPushButton("加入房間", this);
    m_exportBtn = new QPushButton("匯出圖片", this);
    m_fullscreenBtn = new QPushButton("全螢幕 (F11)", this);

    topLayout->addWidget(m_statusLabel);
    topLayout->addSpacing(12);
    topLayout->addWidget(new QLabel("暱稱:", this));
    topLayout->addWidget(m_nicknameEdit);
    topLayout->addWidget(new QLabel("IP:", this));
    topLayout->addWidget(m_ipEdit);
    topLayout->addWidget(new QLabel("Port:", this));
    topLayout->addWidget(m_portEdit);
    topLayout->addWidget(m_hostBtn);
    topLayout->addWidget(m_joinBtn);
    topLayout->addStretch();
    topLayout->addWidget(m_fullscreenBtn);
    topLayout->addWidget(m_exportBtn);
    rootLayout->addLayout(topLayout);

    // 2. 主內容區（左畫布 + 右聊天室）
    auto *bodyLayout = new QHBoxLayout();
    bodyLayout->setSpacing(12);

    // 左側：回合資訊列 + 畫布 + 筆刷工具列
    auto *leftLayout = new QVBoxLayout();

    // 回合資訊列：左邊第幾回合、中間題目（大字）、右邊倒數秒數
    auto *infoLayout = new QHBoxLayout();
    m_wordLabel = new QLabel("自由白板模式（尚未開始遊戲）", this);
    m_wordLabel->setAlignment(Qt::AlignCenter);
    m_wordLabel->setMinimumHeight(48);
    m_wordLabel->setStyleSheet(kWordStyleIdle);

    m_timerLabel = new QLabel(QString(), this);
    m_timerLabel->setMinimumWidth(96);
    m_timerLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_timerLabel->setStyleSheet("color:#c0392b; font-size:22px; font-weight:bold;");

    infoLayout->addWidget(m_gameInfoLabel);
    infoLayout->addStretch();
    infoLayout->addWidget(m_wordLabel);
    infoLayout->addStretch();
    infoLayout->addWidget(m_timerLabel);
    leftLayout->addLayout(infoLayout);

    m_canvas = new CanvasWidget(this);
    m_canvas->setStyleSheet("border: 1px solid #999;");
    leftLayout->addWidget(m_canvas, 0, Qt::AlignCenter);

    auto *toolLayout = new QHBoxLayout();
    const QList<QPair<QString, QColor>> colors = {
        {"黑", Qt::black},
        {"紅", Qt::red},
        {"橘", QColor(255, 140, 0)},
        {"黃", QColor(255, 200, 0)},
        {"綠", QColor(34, 150, 80)},
        {"藍", QColor(30, 120, 220)}
    };
    for (const QPair<QString, QColor> &pair : colors) {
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

    m_colorBtn = new QPushButton("自訂顏色...", this);
    m_widthLabel = new QLabel("粗細 8 px", this);
    m_widthSlider = new QSlider(Qt::Horizontal, this);
    m_widthSlider->setRange(1, 40);
    m_widthSlider->setValue(8);
    m_widthSlider->setFixedWidth(140);

    m_eraserBtn = new QPushButton("橡皮擦", this);
    m_eraserBtn->setCheckable(true);
    m_undoBtn = new QPushButton("← 復原", this);
    m_undoBtn->setShortcut(QKeySequence::Undo); // Ctrl+Z
    m_undoBtn->setToolTip("退回上一筆（Ctrl+Z）");
    m_undoBtn->setEnabled(false);
    m_clearBtn = new QPushButton("清空畫布", this);

    toolLayout->addSpacing(6);
    toolLayout->addWidget(m_colorBtn);
    toolLayout->addSpacing(12);
    toolLayout->addWidget(m_widthLabel);
    toolLayout->addWidget(m_widthSlider);
    toolLayout->addStretch();
    toolLayout->addWidget(m_undoBtn);
    toolLayout->addWidget(m_eraserBtn);
    toolLayout->addWidget(m_clearBtn);
    leftLayout->addLayout(toolLayout);
    // 視窗放大 / 全螢幕時，多出來的高度留在下面，畫布和工具列維持在上方
    leftLayout->addStretch();
    bodyLayout->addLayout(leftLayout, 7);

    // 右側：在線玩家 + 聊天室
    auto *rightLayout = new QVBoxLayout();
    rightLayout->addWidget(new QLabel("在線玩家 / 計分板", this));
    m_playerList = new QListWidget(this);
    m_playerList->setFixedHeight(200);
    rightLayout->addWidget(m_playerList);

    rightLayout->addWidget(new QLabel("聊天與搶答", this));
    m_chatBrowser = new QTextBrowser(this);
    rightLayout->addWidget(m_chatBrowser, 1);

    auto *chatInputLayout = new QHBoxLayout();
    m_chatInput = new QLineEdit(this);
    m_chatInput->setPlaceholderText("輸入訊息按 Enter 發送...");
    m_sendBtn = new QPushButton("發送", this);
    chatInputLayout->addWidget(m_chatInput);
    chatInputLayout->addWidget(m_sendBtn);
    rightLayout->addLayout(chatInputLayout);

    bodyLayout->addLayout(rightLayout, 3);
    rootLayout->addLayout(bodyLayout, 1);

    setCentralWidget(central);
}

void MainWindow::connectSignals()
{
    // 按鈕與輸入框
    connect(m_startGameBtn, &QPushButton::clicked, m_server, &GameServer::startGame);
    connect(m_hostBtn, &QPushButton::clicked, this, &MainWindow::onHostClicked);
    connect(m_joinBtn, &QPushButton::clicked, this, &MainWindow::onJoinClicked);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    connect(m_colorBtn, &QPushButton::clicked, this, &MainWindow::onChooseColorClicked);
    connect(m_eraserBtn, &QPushButton::toggled, this, &MainWindow::onEraserToggled);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearClicked);
    connect(m_undoBtn, &QPushButton::clicked, this, &MainWindow::onUndoClicked);
    connect(m_fullscreenBtn, &QPushButton::clicked, this, &MainWindow::onToggleFullScreen);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSendChatClicked);
    connect(m_chatInput, &QLineEdit::returnPressed, this, &MainWindow::onSendChatClicked);

    connect(m_widthSlider, &QSlider::valueChanged, this, [this](int val) {
        m_widthLabel->setText(QString("粗細 %1 px").arg(val));
        m_canvas->setPenWidth(val);
    });

    // 畫布 <-> 網路同步
    connect(m_canvas, &CanvasWidget::strokesReady, m_client, &NetworkClient::sendStrokes);
    connect(m_client, &NetworkClient::strokeReceived, m_canvas, &CanvasWidget::applyRemoteSegments);
    connect(m_client, &NetworkClient::clearReceived, m_canvas, &CanvasWidget::clearCanvas);
    connect(m_client, &NetworkClient::undoReceived, m_canvas, &CanvasWidget::undoStrokeBy);
    connect(m_canvas, &CanvasWidget::undoAvailabilityChanged, this, [this](bool canUndo) {
        m_undoAvailable = canUndo;
        updateUndoButton();
    });

    // 連線與聊天狀態
    connect(m_client, &NetworkClient::connected, this, &MainWindow::onConnected);
    connect(m_client, &NetworkClient::disconnected, this, &MainWindow::onDisconnected);
    connect(m_client, &NetworkClient::errorOccurred, this, &MainWindow::onNetworkError);
    connect(m_client, &NetworkClient::playerListReceived, this, &MainWindow::onPlayerListReceived);
    connect(m_client, &NetworkClient::chatReceived, this, &MainWindow::onChatReceived);

    // 遊戲流程（伺服器通知 → 更新畫面）
    connect(m_client, &NetworkClient::roundStarted, this, &MainWindow::onRoundStarted);
    connect(m_client, &NetworkClient::wordReceived, this, &MainWindow::onWordReceived);
    connect(m_client, &NetworkClient::tickReceived, this, &MainWindow::onTick);
    connect(m_client, &NetworkClient::roundEnded, this, &MainWindow::onRoundEnded);
    connect(m_client, &NetworkClient::gameEnded, this, &MainWindow::onGameEnded);
}

QString MainWindow::localIpAddress() const
{
    for (const QHostAddress &addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            return addr.toString();
        }
    }
    return "127.0.0.1";
}

void MainWindow::onHostClicked()
{
    const quint16 port = m_portEdit->text().toUShort();
    if (!m_server->startListen(port)) {
        QMessageBox::critical(this, "錯誤", "無法啟動伺服器！");
        return;
    }
    m_client->connectToServer("127.0.0.1", port, m_nicknameEdit->text());
    m_chatBrowser->append(QString("<i style='color:gray;'>[本機 IP] %1 : %2</i>")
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
        this, "匯出畫作", "drawguess.png",
        "PNG 圖片 (*.png);;JPEG 圖片 (*.jpg)");
    if (!path.isEmpty()) {
        if (!m_canvas->saveImage(path)) {
            QMessageBox::warning(this, "失敗", "儲存圖片失敗");
        }
    }
}

void MainWindow::onChooseColorClicked()
{
    const QColor c = QColorDialog::getColor(Qt::black, this, "選擇畫筆顏色");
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

void MainWindow::onUndoClicked()
{
    // 自己先退一筆；真的有退掉才通知其他人，避免送出沒意義的封包
    if (m_canvas->undoLocalStroke()) {
        m_client->sendUndo();
    }
}

void MainWindow::onToggleFullScreen()
{
    if (isFullScreen()) {
        showNormal();
        m_fullscreenBtn->setText("全螢幕 (F11)");
    } else {
        showFullScreen();
        m_fullscreenBtn->setText("離開全螢幕 (Esc)");
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F11) {
        onToggleFullScreen();
        return;
    }
    if (event->key() == Qt::Key_Escape && isFullScreen()) {
        onToggleFullScreen();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::updateUndoButton()
{
    // 能不能復原 = 現在輪到你畫（和「清空畫布」同一個條件）而且畫布上還有你的筆畫
    m_undoBtn->setEnabled(m_clearBtn->isEnabled() && m_undoAvailable);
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
    m_statusLabel->setText("● 已連線");
    m_statusLabel->setStyleSheet("color: #27ae60; font-weight: bold;");
    m_hostBtn->setEnabled(false);
    m_joinBtn->setEnabled(false);
}

void MainWindow::onDisconnected()
{
    m_statusLabel->setText("● 已斷線");
    m_statusLabel->setStyleSheet("color: #c0392b; font-weight: bold;");
    m_hostBtn->setEnabled(true);
    m_joinBtn->setEnabled(true);
}

void MainWindow::onNetworkError(const QString &msg)
{
    m_chatBrowser->append(QString("<i style='color:#c0392b;'>[連線錯誤] %1</i>").arg(msg));
}

void MainWindow::onPlayerListReceived(const QVector<Protocol::PlayerInfo> &players)
{
    m_playerList->clear();
    for (const Protocol::PlayerInfo &p : players) {
        QString line = QString("%1 （%2 分）").arg(p.nickname).arg(p.score);
        if (p.isDrawer) {
            line.prepend("[畫家] ");
        }
        m_playerList->addItem(line);
    }
}

void MainWindow::onChatReceived(const QString &sender, const QString &text, Protocol::ChatKind kind)
{
    switch (kind) {
    case Protocol::ChatKind::System:
        m_chatBrowser->append(QString("<i style='color:#666;'>%1：%2</i>")
                                  .arg(sender.toHtmlEscaped(), text.toHtmlEscaped()));
        break;
    case Protocol::ChatKind::Correct:
        m_chatBrowser->append(QString("<b style='color:#27ae60;'>★ %1</b>")
                                  .arg(text.toHtmlEscaped()));
        break;
    default:
        m_chatBrowser->append(QString("<b>%1：</b>%2")
                                  .arg(sender.toHtmlEscaped(), text.toHtmlEscaped()));
        break;
    }
}

// ===== 遊戲流程：伺服器送來的通知 =====

void MainWindow::onRoundStarted(int round, int total, quint32 drawerId, const QString &hint, int timeLeft)
{
    // 只有畫家能畫圖、清空；畫家不能在聊天室打字
    const bool isDrawer = (drawerId == m_client->playerId());
    m_canvas->setDrawingEnabled(isDrawer);
    m_clearBtn->setEnabled(isDrawer);
    updateUndoButton();
    m_chatInput->setEnabled(!isDrawer);
    m_chatInput->setPlaceholderText(isDrawer ? "畫家不可輸入答案" : "輸入你的答案...");

    m_gameInfoLabel->setText(QString("第 %1 / %2 回合").arg(round).arg(total));
    // 猜題的人先看到提示；如果你是畫家，緊接著的 Word 封包會換成完整題目
    m_wordLabel->setStyleSheet(kWordStyleHint);
    m_wordLabel->setText(QString("提示：%1").arg(hint));
    m_timerLabel->setText(QString("%1 秒").arg(timeLeft));
    setWindowTitle(QString("你畫我猜 - 剩餘 %1 秒").arg(timeLeft));
}

void MainWindow::onWordReceived(const QString &word)
{
    // 只有畫家會收到題目：整個框換成高對比的大字，一眼就看得到
    m_wordLabel->setStyleSheet(kWordStyleDrawer);
    m_wordLabel->setText(QString("✏ 你是畫家　題目：%1").arg(word));
}

void MainWindow::onTick(int timeLeft)
{
    m_timerLabel->setText(QString("%1 秒").arg(timeLeft));
    setWindowTitle(QString("你畫我猜 - 剩餘 %1 秒").arg(timeLeft));
}

void MainWindow::onRoundEnded()
{
    // 回合結束到下一回合開始的 3 秒內，誰都不能畫
    m_canvas->setDrawingEnabled(false);
    m_clearBtn->setEnabled(false);
    updateUndoButton();
    m_timerLabel->clear();
}

void MainWindow::onGameEnded()
{
    // 回到自由白板：大家都能畫、都能聊天
    m_canvas->setDrawingEnabled(true);
    m_clearBtn->setEnabled(true);
    updateUndoButton();
    m_chatInput->setEnabled(true);
    m_chatInput->setPlaceholderText("輸入訊息按 Enter 發送...");
    m_gameInfoLabel->setText("自由白板");
    m_wordLabel->setStyleSheet(kWordStyleIdle);
    m_wordLabel->setText("遊戲結束（自由白板模式）");
    m_timerLabel->clear();
    setWindowTitle("多人連線互動白板 - DrawGuess");
}
