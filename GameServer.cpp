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
        {QStringLiteral("蘋果"), QStringLiteral("水果")},
        {QStringLiteral("香蕉"), QStringLiteral("水果")},
        {QStringLiteral("長頸鹿"), QStringLiteral("動物")},
        {QStringLiteral("皮卡丘"), QStringLiteral("動漫")},
        {QStringLiteral("腳踏車"), QStringLiteral("交通工具")},
        {QStringLiteral("珍珠奶茶"), QStringLiteral("飲料")},
        {QStringLiteral("電腦"), QStringLiteral("3C物品")},
        {QStringLiteral("太陽"), QStringLiteral("自然")},
        {QStringLiteral("雨傘"), QStringLiteral("生活用品")},
        {QStringLiteral("飛機"), QStringLiteral("交通工具")}
    };
}

bool GameServer::startListen(quint16 port)
{
    if (m_server.isListening()) return true;
    const bool ok = m_server.listen(QHostAddress::AnyIPv4, port);
    emit serverLog(ok ? QStringLiteral("伺服器啟動，監聽 Port %1").arg(port)
                      : QStringLiteral("伺服器啟動失敗：%1").arg(m_server.errorString()));
    return ok;
}

void GameServer::stop()
{
    m_roundTimer.stop();
    m_inGame = false;
    m_inRound = false;
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
        it.key()->disconnectFromHost();
        it.key()->deleteLater();
        it.value().codec->deleteLater();
    }
    m_clients.clear();
    m_order.clear();
    m_server.close();
}

void GameServer::startGame()
{
    if (m_clients.size() < 2) {
        broadcastChat(QStringLiteral("系統"), QStringLiteral("至少需要 2 位玩家才能開始遊戲！"),
                      Protocol::ChatKind::System);
        return;
    }
    m_inGame = true;
    m_roundIndex = 0;
    m_totalRounds = qMax(3, static_cast<int>(m_clients.size()));
    m_drawerCursor = 0;
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
        it.value().score = 0;
    }
    startNextRound();
}

void GameServer::startNextRound()
{
    if (m_clients.size() < 2) {
        m_inGame = false;
        m_inRound = false;
        broadcastChat(QStringLiteral("系統"), QStringLiteral("人數不足，遊戲結束。"),
                      Protocol::ChatKind::System);
        return;
    }
    if (m_roundIndex >= m_totalRounds) {
        m_inGame = false;
        m_inRound = false;
        m_roundTimer.stop();
        broadcast(PacketCodec::encode(Protocol::PacketType::GameEnd, {}));
        broadcastChat(QStringLiteral("系統"), QStringLiteral("遊戲結束！最終分數已顯示於右側計分板。"),
                      Protocol::ChatKind::System);
        return;
    }

    m_roundIndex++;
    m_guessedPlayers.clear();
    m_timeLeft = 60;
    m_inRound = true;

    // 指定畫家
    m_currentDrawer = m_order.at(m_drawerCursor % m_order.size());
    m_drawerCursor++;
    for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
        it.value().isDrawer = (it.key() == m_currentDrawer);
    }

    // 隨機抽題
    const int idx = QRandomGenerator::global()->bounded(m_wordBank.size());
    m_currentWord = m_wordBank.at(idx);

    // 清空畫布並廣播玩家列表
    broadcast(PacketCodec::encode(Protocol::PacketType::Clear, {}));
    broadcastPlayerList();

    // 廣播回合開始（只含提示：字數與類別）
    QByteArray startPayload;
    QDataStream out(&startPayload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_roundIndex << m_totalRounds
        << m_clients[m_currentDrawer].id
        << QStringLiteral("%1 個字 / %2").arg(m_currentWord.text.size()).arg(m_currentWord.category)
        << m_timeLeft;
    broadcast(PacketCodec::encode(Protocol::PacketType::RoundStart, startPayload));

    // 只傳送完整答案給畫家（防劇透）
    QByteArray wordPayload;
    QDataStream wordOut(&wordPayload, QIODevice::WriteOnly);
    wordOut.setVersion(Protocol::kStreamVersion);
    wordOut << m_currentWord.text;
    m_currentDrawer->write(PacketCodec::encode(Protocol::PacketType::Word, wordPayload));

    broadcastChat(QStringLiteral("系統"),
                  QStringLiteral("第 %1/%2 回合開始！畫家是 %3")
                      .arg(m_roundIndex).arg(m_totalRounds).arg(m_clients[m_currentDrawer].nickname),
                  Protocol::ChatKind::System);

    m_roundTimer.start();
}

void GameServer::endCurrentRound(const QString &reason)
{
    if (!m_inRound) return;
    m_inRound = false;
    m_roundTimer.stop();

    broadcastChat(QStringLiteral("系統"),
                  QStringLiteral("%1！本回合答案是：「%2」").arg(reason, m_currentWord.text),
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
        endCurrentRound(QStringLiteral("時間到"));
    }
}

void GameServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);

        auto *codec = new PacketCodec(this);
        ClientInfo info;
        info.id = m_nextPlayerId++;
        info.nickname = QStringLiteral("玩家%1").arg(info.id);
        info.codec = codec;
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
    const ClientInfo info = m_clients.take(socket);
    m_order.removeAll(socket);
    if (info.codec) info.codec->deleteLater();
    socket->deleteLater();

    broadcastChat(QStringLiteral("系統"), QStringLiteral("%1 離開了房間").arg(info.nickname),
                  Protocol::ChatKind::System);
    broadcastPlayerList();

    if (m_inRound && wasDrawer) {
        endCurrentRound(QStringLiteral("畫家離線"));
    }
}

void GameServer::handlePacket(QTcpSocket *sender, Protocol::PacketType type, const QByteArray &payload)
{
    if (!m_clients.contains(sender)) return;
    ClientInfo &info = m_clients[sender];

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
        out << info.id << static_cast<quint8>(m_inGame ? Protocol::GameMode::DrawGuess : Protocol::GameMode::FreeBoard);
        sender->write(PacketCodec::encode(Protocol::PacketType::JoinAck, ack));

        broadcastChat(QStringLiteral("系統"), QStringLiteral("%1 加入了房間").arg(info.nickname),
                      Protocol::ChatKind::System);
        broadcastPlayerList();
        break;
    }
    case Protocol::PacketType::Stroke: {
        // 遊戲進行中，只允許當前畫家送出筆畫
        if (m_inRound && sender != m_currentDrawer) return;
        broadcast(PacketCodec::encode(Protocol::PacketType::Stroke, payload), sender);
        break;
    }
    case Protocol::PacketType::Clear: {
        if (m_inRound && sender != m_currentDrawer) return;
        broadcast(PacketCodec::encode(Protocol::PacketType::Clear, {}));
        break;
    }
    case Protocol::PacketType::Chat: {
        QString text;
        in >> text;
        text = text.trimmed();
        if (text.isEmpty()) return;

        // 作畫中：檢查是否猜中（防劇透）
        if (m_inRound && sender != m_currentDrawer && !m_guessedPlayers.contains(sender)) {
            if (text.compare(m_currentWord.text, Qt::CaseInsensitive) == 0) {
                m_guessedPlayers.insert(sender);
                const int guessScore = 50 + (50 * m_timeLeft) / 60;
                info.score += guessScore;
                if (m_currentDrawer && m_clients.contains(m_currentDrawer)) {
                    m_clients[m_currentDrawer].score += 20;
                }
                broadcastChat(QStringLiteral("系統"),
                              QStringLiteral("%1 猜中了答案！（+%2 分）").arg(info.nickname).arg(guessScore),
                              Protocol::ChatKind::Correct);
                broadcastPlayerList();

                // 如果非畫家全員都猜中，提前結束回合
                if (m_guessedPlayers.size() >= m_clients.size() - 1) {
                    endCurrentRound(QStringLiteral("全員猜中"));
                }
                return; // 不轉發原答案訊息
            }
        }
        // 畫家在作畫中不可在聊天室打字透露答案
        if (m_inRound && sender == m_currentDrawer) return;

        broadcastChat(info.nickname, text, Protocol::ChatKind::Normal);
        break;
    }
    default:
        break;
    }
}

void GameServer::broadcast(const QByteArray &packet, QTcpSocket *exclude)
{
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (it.key() != exclude) {
            it.key()->write(packet);
        }
    }
}

void GameServer::broadcastPlayerList()
{
    QVector<Protocol::PlayerInfo> list;
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        list.append({it.value().id, it.value().nickname, it.value().score, it.value().isDrawer});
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
    out << senderName << text << static_cast<quint8>(kind);
    broadcast(PacketCodec::encode(Protocol::PacketType::ChatBroadcast, payload));
}
