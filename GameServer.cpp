#include "GameServer.h"
#include <QDataStream>
#include <QRandomGenerator>

GameServer::GameServer(QObject *parent)
    : QObject(parent)
{
    initWordBank();
    connect(&m_server, &QTcpServer::newConnection, this, &GameServer::onNewConnection);

    m_roundTimer.setInterval(1000);
    connect(&m_roundTimer, &QTimer::timeout, this, &GameServer::onTick);
}

void GameServer::initWordBank()
{
    m_wordBank = {
        {"蘋果", "水果"},
        {"香蕉", "水果"},
        {"長頸鹿", "動物"},
        {"皮卡丘", "動漫"},
        {"腳踏車", "交通工具"},
        {"珍珠奶茶", "飲料"},
        {"電腦", "3C物品"},
        {"太陽", "自然"},
        {"雨傘", "生活用品"},
        {"飛機", "交通工具"}
    };
}

bool GameServer::startListen(quint16 port)
{
    if (m_server.isListening()) return true; // 已經開過房間了
    return m_server.listen(QHostAddress::AnyIPv4, port);
}

void GameServer::startGame()
{
    if (m_inGame) return; // 遊戲進行中再按「開始遊戲」不做任何事
    if (m_clients.size() < 2) {
        broadcastChat("系統", "至少需要 2 位玩家才能開始遊戲！",
                      Protocol::ChatKind::System);
        return;
    }
    m_inGame = true;
    m_roundIndex = 0;
    m_totalRounds = qMax(3, int(m_clients.size())); // 至少 3 回合，人多就每人輪一次
    m_drawerCursor = 0;
    for (Protocol::PlayerInfo &p : m_clients) {
        p.score = 0;
    }
    startNextRound();
}

void GameServer::startNextRound()
{
    // 人數不足或回合打完：結束遊戲（兩種情況都要送 GameEnd，客戶端才會解除鎖定）
    if (m_clients.size() < 2 || m_roundIndex >= m_totalRounds) {
        m_inGame = false;
        m_inRound = false;
        m_roundTimer.stop();
        for (Protocol::PlayerInfo &p : m_clients) {
            p.isDrawer = false; // 計分板不再顯示 [畫家]
        }
        broadcastPlayerList();
        broadcast(PacketCodec::encode(Protocol::PacketType::GameEnd, {}));
        broadcastChat("系統",
                      m_clients.size() < 2 ? "人數不足，遊戲結束。"
                                           : "遊戲結束！最終分數已顯示於右側計分板。",
                      Protocol::ChatKind::System);
        return;
    }

    m_roundIndex++;
    m_guessedPlayers.clear();
    m_timeLeft = 60;
    m_inRound = true;

    // 照加入順序輪流指定畫家
    m_currentDrawer = m_order.at(m_drawerCursor % m_order.size());
    m_drawerCursor++;
    for (Protocol::PlayerInfo &p : m_clients) {
        p.isDrawer = false;
    }
    m_clients[m_currentDrawer].isDrawer = true;

    // 隨機抽題
    const int idx = QRandomGenerator::global()->bounded(m_wordBank.size());
    m_currentWord = m_wordBank.at(idx);

    // 清空畫布並廣播玩家列表
    broadcast(PacketCodec::encode(Protocol::PacketType::Clear, {}));
    broadcastPlayerList();

    // 廣播回合開始（只含提示：字數與類別）
    broadcast(roundStartPacket());

    // 只傳送完整答案給畫家（防劇透）
    QByteArray wordPayload;
    QDataStream wordOut(&wordPayload, QIODevice::WriteOnly);
    wordOut.setVersion(Protocol::kStreamVersion);
    wordOut << m_currentWord.text;
    m_currentDrawer->write(PacketCodec::encode(Protocol::PacketType::Word, wordPayload));

    broadcastChat("系統",
                  QString("第 %1/%2 回合開始！畫家是 %3")
                      .arg(m_roundIndex).arg(m_totalRounds).arg(m_clients[m_currentDrawer].nickname),
                  Protocol::ChatKind::System);

    m_roundTimer.start();
}

// 回合開始封包：回合數、總回合、畫家 id、提示、剩餘秒數
// （回合開始時廣播給全員，中途加入的玩家也會單獨收到一份）
QByteArray GameServer::roundStartPacket()
{
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_roundIndex << m_totalRounds
        << m_clients[m_currentDrawer].id
        << QString("%1 個字 / %2").arg(m_currentWord.text.size()).arg(m_currentWord.category)
        << m_timeLeft;
    return PacketCodec::encode(Protocol::PacketType::RoundStart, payload);
}

void GameServer::endCurrentRound(const QString &reason)
{
    if (!m_inRound) return;
    m_inRound = false;
    m_roundTimer.stop();

    broadcastChat("系統",
                  QString("%1！本回合答案是：「%2」").arg(reason, m_currentWord.text),
                  Protocol::ChatKind::System);
    broadcast(PacketCodec::encode(Protocol::PacketType::RoundEnd, {}));

    // 緩衝 3 秒讓大家看清楚答案，再自動進入下一回合
    QTimer::singleShot(3000, this, [this]() {
        if (m_inGame) {
            startNextRound();
        }
    });
}

void GameServer::onTick()
{
    if (!m_inRound) return;
    m_timeLeft--;

    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_timeLeft;
    broadcast(PacketCodec::encode(Protocol::PacketType::Tick, payload));

    if (m_timeLeft <= 0) {
        endCurrentRound("時間到");
    }
}

void GameServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);

        // codec 設成 socket 的子物件：socket 被刪除時，Qt 會自動把 codec 一起刪掉
        auto *codec = new PacketCodec(socket);

        Protocol::PlayerInfo info;
        info.id = m_nextPlayerId++;
        info.nickname = QString("玩家%1").arg(info.id); // 收到 Join 後會換成玩家自己的暱稱
        m_clients.insert(socket, info);
        m_order.append(socket);

        connect(socket, &QTcpSocket::readyRead, this, [this, socket, codec]() {
            codec->feed(socket->readAll());
        });
        connect(codec, &PacketCodec::packetReady, this,
                [this, socket](Protocol::PacketType type, const QByteArray &payload) {
                    handlePacket(socket, type, payload);
                });
        connect(socket, &QTcpSocket::disconnected, this, &GameServer::onClientDisconnected);
    }
}

void GameServer::onClientDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket || !m_clients.contains(socket)) return;

    const bool wasDrawer = (socket == m_currentDrawer);
    const Protocol::PlayerInfo info = m_clients.take(socket);
    m_order.removeAll(socket);
    m_guessedPlayers.remove(socket); // 避免留下已刪除的 socket 指標
    socket->deleteLater();           // 它的子物件 codec 也會一起被刪除

    broadcastChat("系統", QString("%1 離開了房間").arg(info.nickname),
                  Protocol::ChatKind::System);
    broadcastPlayerList();

    // 畫家離開，或剩下的人都已經猜中 → 結束本回合
    if (m_inRound && (wasDrawer || m_guessedPlayers.size() >= m_clients.size() - 1)) {
        endCurrentRound(wasDrawer ? "畫家離線" : "玩家離線");
    }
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
        if (!nick.trimmed().isEmpty()) info.nickname = nick.trimmed();

        QByteArray ack;
        QDataStream out(&ack, QIODevice::WriteOnly);
        out.setVersion(Protocol::kStreamVersion);
        out << info.id;
        sender->write(PacketCodec::encode(Protocol::PacketType::JoinAck, ack));
        if (m_inRound) sender->write(roundStartPacket()); // 中途加入：告訴他現在是誰在畫

        broadcastChat("系統", QString("%1 加入了房間").arg(info.nickname),
                      Protocol::ChatKind::System);
        broadcastPlayerList();
        break;
    }
    case Protocol::PacketType::Stroke:
    case Protocol::PacketType::Clear:
    case Protocol::PacketType::Undo:
        // 遊戲中只有「回合進行中的畫家」能畫（回合之間的 3 秒誰都不能畫）
        if (m_inGame && !(m_inRound && sender == m_currentDrawer)) return;
        // 轉發給其他人；送出的人自己已經畫好 / 清空了
        broadcast(PacketCodec::encode(type, payload), sender);
        break;
    case Protocol::PacketType::Chat: {
        QString text;
        in >> text;
        text = text.trimmed();
        if (text.isEmpty()) return;

        if (m_inRound) {
            // 畫家在作畫中不可在聊天室打字透露答案
            if (sender == m_currentDrawer) return;

            // 含有答案的訊息一律不轉發（防劇透，包括已經猜中的人再打一次）
            if (text.contains(m_currentWord.text, Qt::CaseInsensitive)) {
                // 完全猜中、而且之前還沒猜中過 → 加分
                if (text.compare(m_currentWord.text, Qt::CaseInsensitive) == 0
                    && !m_guessedPlayers.contains(sender)) {
                    m_guessedPlayers.insert(sender);
                    const int guessScore = 50 + (50 * m_timeLeft) / 60;
                    info.score += guessScore;
                    m_clients[m_currentDrawer].score += 20;
                    broadcastChat("系統",
                                  QString("%1 猜中了答案！（+%2 分）").arg(info.nickname).arg(guessScore),
                                  Protocol::ChatKind::Correct);
                    broadcastPlayerList();

                    // 如果非畫家全員都猜中，提前結束回合
                    if (m_guessedPlayers.size() >= m_clients.size() - 1) {
                        endCurrentRound("全員猜中");
                    }
                }
                return;
            }
        }

        broadcastChat(info.nickname, text, Protocol::ChatKind::Normal);
        break;
    }
    default:
        break;
    }
}

void GameServer::broadcast(const QByteArray &packet, QTcpSocket *exclude)
{
    for (QTcpSocket *s : m_order) {
        if (s != exclude) {
            s->write(packet);
        }
    }
}

void GameServer::broadcastPlayerList()
{
    QVector<Protocol::PlayerInfo> list;
    for (QTcpSocket *s : m_order) { // 照加入順序排，計分板才不會亂跳
        list.append(m_clients[s]);
    }
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << list;
    broadcast(PacketCodec::encode(Protocol::PacketType::PlayerList, payload));
}

void GameServer::broadcastChat(const QString &senderName, const QString &text, Protocol::ChatKind kind)
{
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << senderName << text << quint8(kind);
    broadcast(PacketCodec::encode(Protocol::PacketType::ChatBroadcast, payload));
}
