#include "mainwindow.h"
#include "CanvasWidget.h"
#include "GameServer.h"
#include "NetworkClient.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_server(new GameServer(this)), m_client(new NetworkClient(this))
{
    setWindowTitle("你畫我猜 - DrawGuess");
    setMinimumSize(1120, 680);
    resize(1200, 700);
    setupUi();                                              // 建立視窗介面
    connectSignals();                                       // 綁定所有事件
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);

    // 1. 頂部連線列
    auto *top = new QHBoxLayout();
    m_startBtn = new QPushButton("開始遊戲", this);         m_startBtn->setEnabled(false); // 僅房主可用
    m_statusLabel = new QLabel("● 未連線", this);
    m_statusLabel->setStyleSheet("color:#c0392b; font-weight:bold;");
    m_nameEdit = new QLineEdit("玩家", this);               m_nameEdit->setFixedWidth(100);
    m_ipEdit   = new QLineEdit("127.0.0.1", this);          m_ipEdit->setFixedWidth(120);
    m_portEdit = new QLineEdit("5555", this);               m_portEdit->setFixedWidth(65);
    m_hostBtn  = new QPushButton("建立房間", this);
    m_joinBtn  = new QPushButton("加入房間", this);
    m_leaveBtn = new QPushButton("離開房間", this);         m_leaveBtn->setEnabled(false); // 連線後可用

    top->addWidget(m_startBtn);
    top->addWidget(m_statusLabel);
    top->addWidget(new QLabel("暱稱:", this)); top->addWidget(m_nameEdit);
    top->addWidget(new QLabel("IP:", this));   top->addWidget(m_ipEdit);
    top->addWidget(new QLabel("Port:", this)); top->addWidget(m_portEdit);
    top->addWidget(m_hostBtn);
    top->addWidget(m_joinBtn);
    top->addWidget(m_leaveBtn);
    top->addStretch();
    root->addLayout(top);

    // 2. 主畫面：左側（題目列 + 畫布 + 工具列）＋ 右側（玩家計分板 + 聊天室）
    auto *body = new QHBoxLayout();
    auto *left = new QVBoxLayout();

    // 畫布上方：回合數 + 大字題目框 + 倒數秒數
    auto *info = new QHBoxLayout();
    m_roundLabel = new QLabel("自由白板", this);
    m_roundLabel->setStyleSheet("color:#e67e22; font-size:15px; font-weight:bold;");
    m_wordLabel = new QLabel("自由白板模式（尚未開始遊戲）", this);
    m_wordLabel->setAlignment(Qt::AlignCenter);
    m_wordLabel->setStyleSheet("font-size:22px; font-weight:bold; color:#2c3e50; background:#ecf0f1; border-radius:8px; padding:6px 18px;");
    m_timerLabel = new QLabel(this);
    m_timerLabel->setMinimumWidth(80);
    m_timerLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_timerLabel->setStyleSheet("color:#c0392b; font-size:20px; font-weight:bold;");
    info->addWidget(m_roundLabel); info->addStretch();
    info->addWidget(m_wordLabel);  info->addStretch();
    info->addWidget(m_timerLabel);
    left->addLayout(info);

    // 繪圖畫布
    m_canvas = new CanvasWidget(this);
    m_canvas->setStyleSheet("border:1px solid #999;");
    left->addWidget(m_canvas, 0, Qt::AlignCenter);

    // 畫筆工具列（7 個基本顏色 + 橡皮擦 + 清空畫布）
    auto *tools = new QHBoxLayout();
    const QList<QPair<QString, QColor>> colors = {
        {"黑", Qt::black}, {"紅", Qt::red}, {"橘", QColor(255,140,0)}, {"黃", QColor(235,190,0)},
        {"綠", QColor(34,150,80)}, {"藍", QColor(30,120,220)}, {"紫", QColor(142,68,173)}
    };
    for (const auto &item : colors) {
        auto *btn = new QPushButton(item.first, this);      // 建立 7 個基本顏色按鈕
        btn->setFixedWidth(44);
        btn->setStyleSheet(QString("background:%1; color:%2; font-weight:bold;")
                               .arg(item.second.name(), item.first == "黃" ? "black" : "white")); // 黃底配黑字較清晰
        connect(btn, &QPushButton::clicked, this, [this, c = item.second]() { m_canvas->setPen(c, 6); });
        tools->addWidget(btn);
    }
    auto *eraserBtn = new QPushButton("橡皮擦", this);      // 橡皮擦 = 白色 20px 粗筆
    connect(eraserBtn, &QPushButton::clicked, this, [this]() { m_canvas->setPen(Qt::white, 20); });
    m_clearBtn = new QPushButton("清空畫布", this);
    tools->addWidget(eraserBtn);
    tools->addStretch();
    tools->addWidget(m_clearBtn);
    left->addLayout(tools);
    left->addStretch();
    body->addLayout(left, 7);

    // 右側：玩家列表與聊天室
    auto *right = new QVBoxLayout();
    right->addWidget(new QLabel("在線玩家 / 計分板", this));
    m_playerList = new QListWidget(this); m_playerList->setFixedHeight(200);
    right->addWidget(m_playerList);
    right->addWidget(new QLabel("聊天與搶答", this));
    m_chatBox = new QTextBrowser(this);
    right->addWidget(m_chatBox, 1);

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
    // 介面按鈕事件
    connect(m_startBtn, &QPushButton::clicked, m_server, &GameServer::startGame);
    connect(m_hostBtn,  &QPushButton::clicked, this, &MainWindow::onHostClicked);
    connect(m_joinBtn,  &QPushButton::clicked, this, &MainWindow::onJoinClicked);
    connect(m_leaveBtn, &QPushButton::clicked, this, &MainWindow::onLeaveClicked);
    connect(m_clearBtn, &QPushButton::clicked, this, [this]() { m_canvas->clearCanvas(); m_client->sendClear(); });
    connect(m_sendBtn,  &QPushButton::clicked, this, &MainWindow::onSendChatClicked);
    connect(m_chatInput, &QLineEdit::returnPressed, this, &MainWindow::onSendChatClicked);

    // 畫布 <-> 網路同步
    connect(m_canvas, &CanvasWidget::lineDrawn, m_client, &NetworkClient::sendLine);
    connect(m_client, &NetworkClient::lineReceived, m_canvas, &CanvasWidget::drawLine);
    connect(m_client, &NetworkClient::clearReceived, m_canvas, &CanvasWidget::clearCanvas);

    // 連線狀態、聊天與遊戲流程
    connect(m_client, &NetworkClient::connected, this, &MainWindow::onConnected);
    connect(m_client, &NetworkClient::disconnected, this, &MainWindow::onDisconnected);
    connect(m_client, &NetworkClient::errorOccurred, this, [this](const QString &msg) { m_chatBox->append("[連線錯誤] " + msg); });
    connect(m_client, &NetworkClient::playerListReceived, this, [this](const QStringList &list) {
        m_playerList->clear(); m_playerList->addItems(list); // 直接顯示伺服器整理好的計分板
    });
    connect(m_client, &NetworkClient::messageReceived, m_chatBox, &QTextBrowser::append);
    connect(m_client, &NetworkClient::roundStarted, this, &MainWindow::onRoundStarted);
    connect(m_client, &NetworkClient::wordReceived, this, [this](const QString &word) {
        m_wordLabel->setStyleSheet("font-size:24px; font-weight:bold; color:#fff; background:#2c3e50; border:2px solid #f39c12; border-radius:8px; padding:6px 18px;");
        m_wordLabel->setText("✏ 你是畫家　題目：" + word); // 只有畫家看到完整題目
    });
    connect(m_client, &NetworkClient::tickReceived, this, [this](int sec) { m_timerLabel->setText(QString("%1 秒").arg(sec)); });
    connect(m_client, &NetworkClient::gameEnded, this, [this]() { resetToIdle("遊戲結束（自由白板模式）"); });
}

QString MainWindow::localIp() const
{
    QStringList ips;
    for (const QNetworkInterface &ni : QNetworkInterface::allInterfaces()) {
        if (!ni.flags().testFlag(QNetworkInterface::IsUp) || ni.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;                                       // 只看已啟用且非 127.0.0.1 的網卡
        for (const QNetworkAddressEntry &e : ni.addressEntries()) {
            const QString ip = e.ip().toString();
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !ip.startsWith("169.254."))
                ip.startsWith("192.168.") ? ips.prepend(ip) : ips.append(ip); // 區網 192.168 優先放前面
        }
    }
    return ips.isEmpty() ? "127.0.0.1" : ips.join(" / ");
}

void MainWindow::onHostClicked()
{
    const quint16 port = m_portEdit->text().toUShort();
    if (port == 0 || !m_server->startListen(port)) {        // 啟動本機伺服器
        QMessageBox::critical(this, "錯誤", "無法啟動伺服器（請檢查 Port）！");
        return;
    }
    m_isHost = true;                                        // 標記自己是房主
    m_client->connectToServer("127.0.0.1", port, m_nameEdit->text()); // 房主連到本機伺服器
    m_chatBox->append(QString("系統：房間已建立，本機 IP：%1（Port %2）").arg(localIp()).arg(port));
}

void MainWindow::onJoinClicked()
{
    const quint16 port = m_portEdit->text().toUShort();
    if (port == 0) { QMessageBox::warning(this, "錯誤", "請輸入正確的 Port（1～65535）！"); return; }
    m_isHost = false;                                       // 一般加入為房客
    m_client->connectToServer(m_ipEdit->text().trimmed(), port, m_nameEdit->text());
}

void MainWindow::onLeaveClicked()
{
    m_client->disconnectFromServer();                       // 斷開自己的連線
    m_server->stop();                                       // 若為房主則關閉房間伺服器
}

void MainWindow::onSendChatClicked()
{
    const QString text = m_chatInput->text().trimmed();
    if (text.isEmpty()) return;
    m_client->sendChat(text);
    m_chatInput->clear();
}

void MainWindow::onConnected()
{
    const QString mainIp = localIp().section(" / ", 0, 0);  // 頂部只顯示主要區網 IP，避免多網卡爆版
    m_statusLabel->setText(m_isHost ? QString("● 房主 (%1:%2)").arg(mainIp, m_portEdit->text()) : "● 已連線");
    m_statusLabel->setStyleSheet("color:#27ae60; font-weight:bold;");
    m_hostBtn->setEnabled(false);                           // 連線後停用建房與加房
    m_joinBtn->setEnabled(false);
    m_leaveBtn->setEnabled(true);                           // 啟用離開房間按鈕
    m_startBtn->setEnabled(m_isHost);                       // 只有房主能開始遊戲
    m_canvas->clearCanvas();                                // 進房清空舊塗鴉，確保全員畫布一致
}

void MainWindow::onDisconnected()
{
    m_statusLabel->setText("● 未連線");
    m_statusLabel->setStyleSheet("color:#c0392b; font-weight:bold;");
    m_isHost = false;
    m_hostBtn->setEnabled(true);                            // 恢復可建房或加房
    m_joinBtn->setEnabled(true);
    m_leaveBtn->setEnabled(false);
    m_startBtn->setEnabled(false);
    m_playerList->clear();                                  // 清空玩家列表
    m_canvas->clearCanvas();                                // 清空畫布
    resetToIdle("自由白板模式（尚未開始遊戲）");
    m_chatBox->append("系統：已離開房間或與伺服器斷線");
}

void MainWindow::onRoundStarted(int round, int total, int drawerId, const QString &hint, int sec)
{
    const bool isDrawer = (drawerId == m_client->playerId()); // 判斷本回合自己是不是畫家
    m_canvas->setPen(Qt::black, 6);                         // 每回合預設切回黑筆，避免還停在橡皮擦
    m_canvas->setDrawingEnabled(isDrawer);                  // 只有畫家能畫與清空
    m_clearBtn->setEnabled(isDrawer);
    m_chatInput->setEnabled(!isDrawer);                     // 畫家不可打字（防劇透）
    m_chatInput->setPlaceholderText(isDrawer ? "畫家不可輸入答案" : "輸入你的答案...");
    m_roundLabel->setText(QString("第 %1 / %2 回合").arg(round).arg(total));
    m_wordLabel->setStyleSheet("font-size:22px; font-weight:bold; color:#2c3e50; background:#ecf0f1; border-radius:8px; padding:6px 18px;");
    m_wordLabel->setText("提示：" + hint);                  // 猜題者只看得到字數提示
    m_timerLabel->setText(QString("%1 秒").arg(sec));
}

void MainWindow::resetToIdle(const QString &banner)
{
    m_canvas->setDrawingEnabled(true);                      // 解鎖畫布與聊天輸入
    m_clearBtn->setEnabled(true);
    m_chatInput->setEnabled(true);
    m_chatInput->setPlaceholderText("輸入訊息按 Enter 發送...");
    m_roundLabel->setText("自由白板");
    m_wordLabel->setStyleSheet("font-size:22px; font-weight:bold; color:#2c3e50; background:#ecf0f1; border-radius:8px; padding:6px 18px;");
    m_wordLabel->setText(banner);
    m_timerLabel->clear();
}
