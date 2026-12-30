#include "NetworkClient.h"
#include <QDataStream>
#include <QIODevice>

NetworkClient::NetworkClient(QObject *parent) : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &NetworkClient::onSocketConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &NetworkClient::disconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, [this]() { m_codec.feed(m_socket.readAll()); });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError err) {
        if (err != QAbstractSocket::RemoteHostClosedError) emit errorOccurred(m_socket.errorString()); // 房主正常關房不報紅字錯誤
    });
    connect(&m_codec, &PacketCodec::packetReady, this, &NetworkClient::onPacketReady);
}

void NetworkClient::connectToServer(const QString &host, quint16 port, const QString &nickname)
{
    if (m_socket.state() != QAbstractSocket::UnconnectedState) m_socket.abort(); // 清掉舊連線避免衝突
    m_nickname = nickname;
    m_playerId = 0;                                                  // 重置舊房間的玩家編號
    m_codec.reset();                                                 // 清空拆包緩衝區
    m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);    // 低延遲傳送畫筆資料
    m_socket.connectToHost(host, port);                              // 發起 TCP 連線
}

void NetworkClient::disconnectFromServer()
{
    m_playerId = 0;                                                  // 清除玩家編號
    m_codec.reset();                                                 // 清空拆包緩衝區
    if (m_socket.state() == QAbstractSocket::ConnectedState) m_socket.disconnectFromHost(); // 正常斷線
    else if (m_socket.state() != QAbstractSocket::UnconnectedState) m_socket.abort();       // 中止未完成連線
}

void NetworkClient::sendStrokes(const QVector<Protocol::Segment> &segments,
                                const QColor &color, int width, bool eraser, bool strokeEnd)
{
    // 沒連線、尚未拿到 playerId、或既沒線段又不是筆畫結束時不送出
    if (!isConnected() || m_playerId == Protocol::kLocalOwnerId || (segments.isEmpty() && !strokeEnd)) return;
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_playerId << color << width << eraser << strokeEnd << segments; // 附上 playerId 方便對方復原
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Stroke, buf));
}

void NetworkClient::sendUndo()
{
    if (!isConnected() || m_playerId == Protocol::kLocalOwnerId) return;
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_playerId;                                               // 通知大家退回這個 ID 的上一筆
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Undo, buf));
}

void NetworkClient::sendClear()
{
    if (isConnected()) m_socket.write(PacketCodec::encode(Protocol::PacketType::Clear)); // 清空指令無額外內容
}

void NetworkClient::sendChat(const QString &text)
{
    if (!isConnected() || text.trimmed().isEmpty()) return;
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << text;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Chat, buf));
}

void NetworkClient::onSocketConnected()
{
    QByteArray buf;
    QDataStream out(&buf, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_nickname;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Join, buf)); // 連上後第一件事：報上暱稱
    emit connected();
}

void NetworkClient::onPacketReady(Protocol::PacketType type, const QByteArray &payload)
{
    QDataStream in(payload);
    in.setVersion(Protocol::kStreamVersion);

    switch (type) {
    case Protocol::PacketType::JoinAck: in >> m_playerId; break;     // 記下伺服器分配的 ID
    case Protocol::PacketType::PlayerList: {
        QVector<Protocol::PlayerInfo> list;
        in >> list;
        emit playerListReceived(list);                               // 更新右側計分板
        break;
    }
    case Protocol::PacketType::Stroke: {
        quint32 ownerId = 0; QColor color; int width = 8; bool eraser = false, strokeEnd = false;
        QVector<Protocol::Segment> segs;
        in >> ownerId >> color >> width >> eraser >> strokeEnd >> segs;
        emit strokeReceived(ownerId, segs, color, width, eraser, strokeEnd); // 畫出別人的筆畫
        break;
    }
    case Protocol::PacketType::Clear: emit clearReceived(); break;   // 同步清空畫布
    case Protocol::PacketType::Undo: {
        quint32 ownerId = 0; in >> ownerId;
        emit undoReceived(ownerId);                                  // 同步復原別人的上一筆
        break;
    }
    case Protocol::PacketType::ChatBroadcast: {
        QString name, text; quint8 kind = 0;
        in >> name >> text >> kind;
        emit chatReceived(name, text, Protocol::ChatKind(kind));     // 顯示聊天或系統公告
        break;
    }
    case Protocol::PacketType::RoundStart: {
        int round = 0, total = 0, timeLeft = 0; quint32 drawerId = 0; QString hint;
        in >> round >> total >> drawerId >> hint >> timeLeft;
        emit roundStarted(round, total, drawerId, hint, timeLeft);   // 進入新回合
        break;
    }
    case Protocol::PacketType::Word: {
        QString word; in >> word;
        emit wordReceived(word);                                     // 畫家收到完整題目
        break;
    }
    case Protocol::PacketType::Tick: {
        int timeLeft = 0; in >> timeLeft;
        emit tickReceived(timeLeft);                                 // 更新倒數秒數
        break;
    }
    case Protocol::PacketType::RoundEnd: emit roundEnded(); break;   // 回合結束鎖畫布
    case Protocol::PacketType::GameEnd:  emit gameEnded();  break;   // 遊戲結束回自由白板
    default: break;
    }
}
