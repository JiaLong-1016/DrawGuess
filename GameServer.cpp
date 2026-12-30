#include "GameServer.h"
#include <QDataStream>
#include <QIODevice>
#include <QRandomGenerator>

GameServer::GameServer(QObject *parent) : QObject(parent)
{
    m_wordBank = {                                               // 內建 10 道題目與分類
        {"蘋果", "水果"}, {"香蕉", "水果"}, {"長頸鹿", "動物"}, {"皮卡丘", "動漫"},
        {"腳踏車", "交通工具"}, {"珍珠奶茶", "飲料"}, {"電腦", "3C物品"},
        {"太陽", "自然"}, {"雨傘", "生活用品"}, {"飛機", "交通工具"}
    };
    connect(&m_server, &QTcpServer::newConnection, this, &GameServer::onNewConnection);
    m_roundTimer.setInterval(1000);                              // 每 1000ms（1 秒）觸發一次倒數
    connect(&m_roundTimer, &QTimer::timeout, this, &GameServer::onTick);
    m_nextRoundTimer.setSingleShot(true);                        // 單次計時器：回合結束緩衝 3 秒
    connect(&m_nextRoundTimer, &QTimer::timeout, this, [this]() { if (m_inGame) startNextRound(); });
}

bool GameServer::startListen(quint16 port)
{
    if (m_server.isListening()) return true;                     // 已在監聽就直接回傳成功
    return m_server.listen(QHostAddress::AnyIPv4, port);         // 監聽本機所有 IPv4 網卡
}

void GameServer::stop()
{
    m_roundTimer.stop();                                         // 停止倒數計時
    m_nextRoundTimer.stop();                                     // 取消等待下一回合的計時
    m_inGame = m_inRound = false;                                // 重置遊戲狀態
    m_currentDrawer = nullptr;
    m_guessedPlayers.clear();
    m_nextPlayerId = 1;

    const QList<QTcpSocket*> sockets = m_order;                  // 先取出全部連線再清空容器
    m_order.clear();
    m_clients.clear();
    for (QTcpSocket *s : sockets) {
        s->disconnect(this);                                     // 避免關閉過程重入 onClientDisconnected
        s->disconnectFromHost();                                 // 通知各玩家斷線
        s->deleteLater();                                        // 交給事件迴圈安全釋放記憶體
    }
    if (m_server.isListening()) m_server.close();                // 停止監聽 Port，釋放埠號
}

void GameServer::startGame()
{
    if (m_inGame) return;                                        // 避免遊戲中重複開始
    if (m_clients.size() < 2) {                                  // 至少 2 人才能玩你畫我猜
        broadcastChat("系統", "至少需要 2 位玩家才能開始遊戲！", Protocol::ChatKind::System);
        return;
    }
    m_inGame = true;
    m_roundIndex = m_drawerCursor = 0;
    m_totalRounds = qMax(3, int(m_clients.size()));              // 至少 3 回合，人多則每人輪一次
    for (Protocol::PlayerInfo &p : m_clients) p.score = 0;       // 開局清空所有人分數
    startNextRound();
}

void GameServer::startNextRound()
{
    // 人數不足或回合打完：結束遊戲並通知客戶端解鎖回自由白板
    if (m_clients.size() < 2 || m_roundIndex >= m_totalRounds) {
        m_inGame = m_inRound = false;
        m_roundTimer.stop();
        for (Protocol::PlayerInfo &p : m_clients) p.isDrawer = false; // 清除畫家標記
        broadcastPlayerList();
        broadcast(PacketCodec::encode(Protocol::PacketType::GameEnd));
        broadcastChat("系統", m_clients.size() < 2 ? "人數不足，遊戲結束。" : "遊戲結束！最終分數已顯示於右側計分板。",
                      Protocol::ChatKind::System);
        return;
    }

    m_roundIndex++;
    m_guessedPlayers.clear();
    m_timeLeft = 60;                                             // 每回合固定 60 秒
    m_inRound = true;

    m_currentDrawer = m_order.at(m_drawerCursor++ % m_order.size()); // 依加入順序輪流當畫家
    for (Protocol::PlayerInfo &p : m_clients) p.isDrawer = false;
    m_clients[m_currentDrawer].isDrawer = true;

    m_currentWord = m_wordBank.at(QRandomGenerator::global()->bounded(m_wordBank.size())); // 隨機抽題
    broadcast(PacketCodec::encode(Protocol::PacketType::Clear)); // 新回合開始前清空所有人的畫布
    broadcastPlayerList();
    broadcast(makeRoundStartPacket());                           // 廣播提示給所有人

    QByteArray wordBuf;                                          // 完整答案只私訊給畫家（防劇透）
    QDataStream out(&wordBuf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_currentWord.text;
    m_currentDrawer->write(PacketCodec::encode(Protocol::PacketType::Word, wordBuf));

    broadcastChat("系統", QString("第 %1/%2 回合開始！畫家是 %3")
                      .arg(m_roundIndex).arg(m_totalRounds).arg(m_clients[m_currentDrawer].nickname),
                  Protocol::ChatKind::System);
    m_roundTimer.start();                                        // 開始每秒倒數
}

QByteArray GameServer::makeRoundStartPacket()
{
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_roundIndex << m_totalRounds << m_clients[m_currentDrawer].id
        << QString("%1 個字 / %2").arg(m_currentWord.text.size()).arg(m_currentWord.category)
        << m_timeLeft;                                           // 打包回合數、畫家 ID、提示與秒數
    return PacketCodec::encode(Protocol::PacketType::RoundStart, buf);
}

void GameServer::endCurrentRound(const QString &reason)
{
    if (!m_inRound) return;
    m_inRound = false;
    m_roundTimer.stop();
    broadcastChat("系統", QString("%1！本回合答案是：「%2」").arg(reason, m_currentWord.text), Protocol::ChatKind::System);
    broadcast(PacketCodec::encode(Protocol::PacketType::RoundEnd));
    m_nextRoundTimer.start(3000);                                // 停頓 3 秒看答案，再進下一回合
}

void GameServer::onTick()
{
    if (!m_inRound) return;
    m_timeLeft--;
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_timeLeft;
    broadcast(PacketCodec::encode(Protocol::PacketType::Tick, buf)); // 廣播剩餘秒數
    if (m_timeLeft <= 0) endCurrentRound("時間到");
}

void GameServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1); // 關閉 Nagle 演算法降低畫筆延遲
        auto *codec = new PacketCodec(socket);                   // 設為 socket 子物件，斷線時自動一起釋放

        Protocol::PlayerInfo info;
        info.id = m_nextPlayerId++;                              // 分配唯一 ID（從 1 開始）
        info.nickname = QString("玩家%1").arg(info.id);           // 預設暱稱，收到 Join 後會替換
        m_clients.insert(socket, info);
        m_order.append(socket);

        connect(socket, &QTcpSocket::readyRead, this, [socket, codec]() { codec->feed(socket->readAll()); });
        connect(codec, &PacketCodec::packetReady, this, [this, socket](Protocol::PacketType t, const QByteArray &p) {
            handlePacket(socket, t, p);                          // 拆出完整封包後交給 handlePacket
        });
        connect(socket, &QTcpSocket::disconnected, this, &GameServer::onClientDisconnected);
    }
}

void GameServer::onClientDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket || !m_clients.contains(socket)) return;

    const bool wasDrawer = (socket == m_currentDrawer);          // 記錄離開的是不是畫家
    const Protocol::PlayerInfo info = m_clients.take(socket);    // 移除玩家資料
    m_order.removeAll(socket);                                   // 從輪流順序移除
    m_guessedPlayers.remove(socket);                             // 避免已刪除指標留在集合裡
    socket->deleteLater();                                       // 安全釋放 socket（含子物件 codec）

    broadcastChat("系統", QString("%1 離開了房間").arg(info.nickname), Protocol::ChatKind::System);
    broadcastPlayerList();

    // 若回合進行中且畫家離開，或剩下猜題者都已猜中 → 提前結束本回合
    if (m_inRound && (wasDrawer || m_guessedPlayers.size() >= m_clients.size() - 1))
        endCurrentRound(wasDrawer ? "畫家離線" : "玩家離線");
}

void GameServer::handlePacket(QTcpSocket *sender, Protocol::PacketType type, const QByteArray &payload)
{
    if (!m_clients.contains(sender)) return;
    Protocol::PlayerInfo &info = m_clients[sender];
    QDataStream in(payload);
    in.setVersion(Protocol::kStreamVersion);

    switch (type) {
    case Protocol::PacketType::Join: {
        QString nick;
        in >> nick;
        if (!nick.trimmed().isEmpty()) info.nickname = nick.trimmed(); // 更新玩家自訂暱稱

        QByteArray ack;
        QDataStream out(&ack, QIODevice::WriteOnly);
        out.setVersion(Protocol::kStreamVersion);
        out << info.id;
        sender->write(PacketCodec::encode(Protocol::PacketType::JoinAck, ack)); // 回傳玩家 ID
        if (m_inRound) sender->write(makeRoundStartPacket());                   // 中途加入時補送回合狀態
        broadcastChat("系統", QString("%1 加入了房間").arg(info.nickname), Protocol::ChatKind::System);
        broadcastPlayerList();
        break;
    }
    case Protocol::PacketType::Stroke:
    case Protocol::PacketType::Clear:
    case Protocol::PacketType::Undo:
        if (m_inGame && !(m_inRound && sender == m_currentDrawer)) return; // 遊戲中僅作畫中的畫家能動畫布
        broadcast(PacketCodec::encode(type, payload), sender);             // 轉發給除了本人以外的所有人
        break;
    case Protocol::PacketType::Chat: {
        QString text;
        in >> text;
        text = text.trimmed();
        if (text.isEmpty()) return;

        if (m_inRound) {
            if (sender == m_currentDrawer) return;                         // 畫家回合中不能聊天（防劇透）
            if (text.contains(m_currentWord.text, Qt::CaseInsensitive)) {  // 含答案的訊息一律攔截不廣播
                if (text.compare(m_currentWord.text, Qt::CaseInsensitive) == 0 && !m_guessedPlayers.contains(sender)) {
                    m_guessedPlayers.insert(sender);                       // 記錄已猜中，避免重複刷分
                    const int gain = 50 + (50 * m_timeLeft) / 60;          // 越早猜中越高分（50~100 分）
                    info.score += gain;
                    m_clients[m_currentDrawer].score += 20;                // 有人猜中，畫家 +20 分
                    broadcastChat("系統", QString("%1 猜中了答案！（+%2 分）").arg(info.nickname).arg(gain),
                                  Protocol::ChatKind::Correct);
                    broadcastPlayerList();
                    if (m_guessedPlayers.size() >= m_clients.size() - 1) endCurrentRound("全員猜中");
                }
                return;
            }
        }
        broadcastChat(info.nickname, text, Protocol::ChatKind::Normal);    // 一般聊天直接廣播
        break;
    }
    default: break;
    }
}

void GameServer::broadcast(const QByteArray &packet, QTcpSocket *exclude)
{
    for (QTcpSocket *s : m_order) if (s != exclude) s->write(packet); // 依序送給除了 exclude 外的所有人
}

void GameServer::broadcastPlayerList()
{
    QVector<Protocol::PlayerInfo> list;
    for (QTcpSocket *s : m_order) list.append(m_clients[s]); // 依加入順序整理列表，計分板才不會亂跳
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << list;
    broadcast(PacketCodec::encode(Protocol::PacketType::PlayerList, buf));
}

void GameServer::broadcastChat(const QString &name, const QString &text, Protocol::ChatKind kind)
{
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << name << text << quint8(kind);
    broadcast(PacketCodec::encode(Protocol::PacketType::ChatBroadcast, buf));
}
