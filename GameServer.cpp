#include "GameServer.h"
#include <QRandomGenerator>

GameServer::GameServer(QObject *parent) : QObject(parent)
{
    m_words = {"蘋果", "香蕉", "長頸鹿", "皮卡丘", "腳踏車", "珍珠奶茶", "電腦", "太陽", "雨傘", "飛機"}; // 題庫
    connect(&m_server, &QTcpServer::newConnection, this, &GameServer::onNewConnection);
    m_timer.setInterval(1000);                              // 每 1000ms（1 秒）觸發一次倒數
    connect(&m_timer, &QTimer::timeout, this, &GameServer::onTick);
}

bool GameServer::startListen(quint16 port)
{
    if (m_server.isListening()) return true;                // 已開過房就直接回傳成功
    return m_server.listen(QHostAddress::AnyIPv4, port);    // 監聽本機所有 IPv4 網卡
}

void GameServer::stop()
{
    m_timer.stop();                                         // 停止倒數計時
    m_inGame = false;                                       // 重置遊戲狀態
    m_drawer = nullptr;
    m_guessed.clear();
    m_nextId = 1;

    const QList<Player> oldPlayers = m_players;             // 先複製出來再清空，避免邊走訪邊修改
    m_players.clear();
    for (const Player &p : oldPlayers) {
        p.socket->disconnect(this);                         // 解除 signal 避免重入斷線函式
        p.socket->disconnectFromHost();                     // 通知玩家斷開連線
        p.socket->deleteLater();                            // 交給事件迴圈安全釋放記憶體
    }
    if (m_server.isListening()) m_server.close();           // 關閉伺服器並釋放 Port
}

void GameServer::startGame()
{
    if (m_inGame) return;                                   // 遊戲中再按開始不做任何事
    if (m_players.size() < 2) {                             // 至少要 2 人才能玩
        broadcast("MSG|系統：至少需要 2 位玩家才能開始遊戲！");
        return;
    }
    m_inGame = true;
    m_round = m_drawerTurn = 0;
    m_totalRounds = qMax(3, int(m_players.size()));         // 至少 3 回合，人多則每人輪一次
    for (Player &p : m_players) p.score = 0;                // 開局分數全部歸零
    startNextRound();
}

void GameServer::startNextRound()
{
    if (m_players.size() < 2 || m_round >= m_totalRounds) { // 人數不足或打完所有回合 → 結束遊戲
        m_inGame = false;
        m_timer.stop();
        m_drawer = nullptr;                                 // 清除畫家身分
        sendPlayerList();                                   // 更新計分板移除 [畫家]
        broadcast("END");                                   // 通知全員解鎖回自由白板
        broadcast(m_players.size() < 2 ? "MSG|系統：人數不足，遊戲結束。" : "MSG|系統：遊戲結束！最終分數請看右側計分板。");
        return;
    }

    m_round++;
    m_guessed.clear();                                      // 清空上一回合已猜中名單
    m_timeLeft = 60;                                        // 每回合 60 秒
    const Player &drawer = m_players[m_drawerTurn++ % m_players.size()]; // 依加入順序輪流當畫家
    m_drawer = drawer.socket;
    QString nextWord;
    do { nextWord = m_words.at(QRandomGenerator::global()->bounded(m_words.size())); }
    while (nextWord == m_word && m_words.size() > 1);       // 隨機抽題且避免連兩回合抽到同題
    m_word = nextWord;

    broadcast("CLEAR");                                     // 新回合清空全員畫布
    sendPlayerList();                                       // 更新誰是 [畫家]
    broadcast(roundStartMessage());                         // 廣播提示給所有人
    sendLine(m_drawer, "WORD|" + m_word);                   // 完整答案只私訊給畫家（防劇透）
    broadcast(QString("MSG|系統：第 %1/%2 回合開始！畫家是 %3").arg(m_round).arg(m_totalRounds).arg(drawer.name));
    m_timer.start();                                        // 啟動每秒倒數
}

QString GameServer::roundStartMessage() const
{
    const int idx = findPlayer(m_drawer);
    const int drawerId = idx >= 0 ? m_players[idx].id : 0;
    return QString("ROUND|%1|%2|%3|%4 個字|%5")             // 格式：ROUND|回合|總回合|畫家ID|提示|秒數
        .arg(m_round).arg(m_totalRounds).arg(drawerId).arg(m_word.size()).arg(m_timeLeft);
}

void GameServer::onTick()
{
    if (!m_inGame) return;
    m_timeLeft--;
    broadcast(QString("TICK|%1").arg(m_timeLeft));          // 廣播剩餘秒數
    if (m_timeLeft <= 0) {                                  // 時間到 → 公布答案並進入下一回合
        broadcast(QString("MSG|系統：時間到！答案是「%1」").arg(m_word));
        startNextRound();
    }
}

void GameServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1); // 降低 TCP 傳送延遲
        const int id = m_nextId++;                          // 分配新編號
        m_players.append({socket, id, QString("玩家%1").arg(id), 0}); // 加入玩家清單

        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            while (socket->canReadLine())                   // 收到換行 \n 才讀一整行，自動切開黏包
                handleLine(socket, QString::fromUtf8(socket->readLine()).trimmed());
        });
        connect(socket, &QTcpSocket::disconnected, this, &GameServer::onClientDisconnected);
    }
}

void GameServer::onClientDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket*>(sender());
    const int idx = findPlayer(socket);
    if (idx < 0) return;

    const bool wasDrawer = (socket == m_drawer);            // 記下離開的是不是目前畫家
    const QString name = m_players[idx].name;
    m_players.removeAt(idx);                                // 從清單移除
    m_guessed.remove(socket);                               // 從已猜中名單移除
    socket->deleteLater();                                  // 安全釋放連線物件

    broadcast(QString("MSG|系統：%1 離開了房間").arg(name));
    sendPlayerList();

    // 遊戲中若人數不足、畫家離開、或剩下的人全猜中 → 直接結束本回合
    if (m_inGame && (m_players.size() < 2 || wasDrawer || m_guessed.size() >= m_players.size() - 1)) {
        if (m_players.size() >= 2)
            broadcast(QString("MSG|系統：%1，答案是「%2」").arg(wasDrawer ? "畫家離開" : "全員猜中", m_word));
        startNextRound();
    }
}

int GameServer::findPlayer(QTcpSocket *socket) const
{
    for (int i = 0; i < m_players.size(); ++i)
        if (m_players[i].socket == socket) return i;
    return -1;
}

void GameServer::handleLine(QTcpSocket *sender, const QString &line)
{
    const int idx = findPlayer(sender);
    if (idx < 0 || line.isEmpty()) return;
    const QStringList p = line.split('|');                  // 用「|」把指令和參數切開
    const QString &cmd = p[0];

    if (cmd == "JOIN" && p.size() >= 2) {                   // 玩家報上暱稱加入
        if (!p[1].trimmed().isEmpty()) m_players[idx].name = p[1].trimmed();
        sendLine(sender, QString("ID|%1").arg(m_players[idx].id)); // 回傳分配的玩家 ID
        if (m_inGame) sendLine(sender, roundStartMessage());       // 中途加入補送目前回合資訊
        broadcast(QString("MSG|系統：%1 加入了房間").arg(m_players[idx].name));
        sendPlayerList();
    } else if (cmd == "LINE" || cmd == "CLEAR") {           // 畫線或清空指令
        if (m_inGame && sender != m_drawer) return;         // 遊戲中只有畫家能動畫布
        broadcast(line, sender);                            // 轉發給除了自己以外的所有人
    } else if (cmd == "CHAT" && p.size() >= 2) {            // 聊天或猜題
        const QString text = p[1].trimmed();
        if (text.isEmpty()) return;
        if (m_inGame) {
            if (sender == m_drawer) return;                 // 畫家不可打字（防劇透）
            if (text.contains(m_word, Qt::CaseInsensitive)) { // 只要含答案就攔截不廣播
                if (text.compare(m_word, Qt::CaseInsensitive) == 0 && !m_guessed.contains(sender)) {
                    m_guessed.insert(sender);               // 記錄已猜中避免重複得分
                    m_players[idx].score += 10;             // 猜中固定 +10 分
                    const int dIdx = findPlayer(m_drawer);
                    if (dIdx >= 0) m_players[dIdx].score += 5; // 畫家固定 +5 分
                    broadcast(QString("MSG|★ %1 猜中了答案！（+10 分）").arg(m_players[idx].name));
                    sendPlayerList();
                    if (m_guessed.size() >= m_players.size() - 1) { // 所有猜題者都猜中
                        broadcast(QString("MSG|系統：全員猜中！答案是「%1」").arg(m_word));
                        startNextRound();
                    }
                }
                return;
            }
        }
        broadcast(QString("MSG|%1：%2").arg(m_players[idx].name, text)); // 一般聊天廣播給大家
    }
}

void GameServer::sendLine(QTcpSocket *socket, const QString &msg)
{
    socket->write((msg + "\n").toUtf8());                   // 結尾補換行符號 \n 並轉成 UTF-8 送出
}

void GameServer::broadcast(const QString &msg, QTcpSocket *exclude)
{
    const QByteArray data = (msg + "\n").toUtf8();
    for (const Player &p : m_players)
        if (p.socket != exclude) p.socket->write(data);     // 依序送給除了 exclude 以外的人
}

void GameServer::sendPlayerList()
{
    QStringList items;
    for (const Player &p : m_players)                       // 整理每位玩家的顯示文字
        items << QString("%1%2 (%3 分)").arg(p.socket == m_drawer ? "[畫家] " : "", p.name).arg(p.score);
    broadcast("LIST|" + items.join('|'));                   // 格式：LIST|玩家1|玩家2|...
}
