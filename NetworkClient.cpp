#include "NetworkClient.h"
#include <QDataStream>

NetworkClient::NetworkClient(QObject *parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &NetworkClient::onSocketConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &NetworkClient::disconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &NetworkClient::onReadyRead);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(m_socket.errorString());
    });
    connect(&m_codec, &PacketCodec::packetReady, this, &NetworkClient::onPacketReady);
}

void NetworkClient::connectToServer(const QString &host, quint16 port, const QString &nickname)
{
    m_nickname = nickname;
    m_codec.reset();
    m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_socket.connectToHost(host, port);
}

void NetworkClient::sendStrokes(const QVector<Protocol::Segment> &segments,
                                const QColor &color, int width, bool eraser, bool strokeEnd)
{
    // 線段是空的但 strokeEnd 為真時仍要送：那是「這一筆畫完了」的通知，
    // 對方要靠它把這一筆收尾，之後才能被復原。
    if (!isConnected() || (segments.isEmpty() && !strokeEnd)) {
        return;
    }
    // 還沒收到 JoinAck 就送的話 playerId 會是 0，而 0 在對方那裡代表「我自己畫的」，
    // 他們的復原鍵就會去退到這一筆。寧可丟掉這幾毫秒的線，也不要把筆畫算錯人。
    if (m_playerId == Protocol::kLocalOwnerId) {
        return;
    }
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    // 帶上自己的 playerId，收到的人才知道這些線段屬於誰的哪一筆（復原時要用）
    out << m_playerId << color << width << eraser << strokeEnd << segments;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Stroke, payload));
}

void NetworkClient::sendUndo()
{
    if (!isConnected() || m_playerId == Protocol::kLocalOwnerId) {
        return;
    }
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_playerId;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Undo, payload));
}

void NetworkClient::sendClear()
{
    if (!isConnected()) {
        return;
    }
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Clear, {}));
}

void NetworkClient::sendChat(const QString &text)
{
    if (!isConnected() || text.trimmed().isEmpty()) {
        return;
    }
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << text;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Chat, payload));
}

void NetworkClient::onSocketConnected()
{
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setVersion(Protocol::kStreamVersion);
    out << m_nickname;
    m_socket.write(PacketCodec::encode(Protocol::PacketType::Join, payload));
    emit connected();
}

void NetworkClient::onReadyRead()
{
    m_codec.feed(m_socket.readAll());
}

void NetworkClient::onPacketReady(Protocol::PacketType type, const QByteArray &payload)
{
    QDataStream in(payload);
    in.setVersion(Protocol::kStreamVersion);

    switch (type) {
    case Protocol::PacketType::JoinAck:
        in >> m_playerId;
        break;
    case Protocol::PacketType::PlayerList: {
        QVector<Protocol::PlayerInfo> list;
        in >> list;
        emit playerListReceived(list);
        break;
    }
    case Protocol::PacketType::Stroke: {
        quint32 ownerId = 0;
        QColor color;
        int width = 8;
        bool eraser = false;
        bool strokeEnd = false;
        QVector<Protocol::Segment> segments;
        in >> ownerId >> color >> width >> eraser >> strokeEnd >> segments;
        emit strokeReceived(ownerId, segments, color, width, eraser, strokeEnd);
        break;
    }
    case Protocol::PacketType::Clear: {
        emit clearReceived();
        break;
    }
    case Protocol::PacketType::Undo: {
        quint32 ownerId = 0;
        in >> ownerId;
        emit undoReceived(ownerId);
        break;
    }
    case Protocol::PacketType::ChatBroadcast: {
        QString senderName, text;
        quint8 kind = 0;
        in >> senderName >> text >> kind;
        emit chatReceived(senderName, text, Protocol::ChatKind(kind));
        break;
    }
    case Protocol::PacketType::RoundStart: {
        int round = 0, total = 0, timeLeft = 0;
        quint32 drawerId = 0;
        QString hint;
        in >> round >> total >> drawerId >> hint >> timeLeft;
        emit roundStarted(round, total, drawerId, hint, timeLeft);
        break;
    }
    case Protocol::PacketType::Word: {
        QString word;
        in >> word;
        emit wordReceived(word);
        break;
    }
    case Protocol::PacketType::Tick: {
        int timeLeft = 0;
        in >> timeLeft;
        emit tickReceived(timeLeft);
        break;
    }
    case Protocol::PacketType::RoundEnd:
        emit roundEnded();
        break;
    case Protocol::PacketType::GameEnd:
        emit gameEnded();
        break;

    default:
        break;
    }
}
