#include "NetworkClient.h"

// 把文字裡的換行與「|」換成空白，避免干擾文字協定的分隔符號
static QString cleanText(QString text)
{
    return text.replace('\n', ' ').replace('\r', ' ').replace('|', ' ').trimmed();
}

NetworkClient::NetworkClient(QObject *parent) : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, [this]() {
        sendRaw("JOIN|" + cleanText(m_nickname));           // 連上後第一件事：傳送暱稱
        emit connected();
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, &NetworkClient::disconnected);
    connect(&m_socket, &QTcpSocket::readyRead, this, [this]() {
        while (m_socket.canReadLine())                      // 湊滿一整行（收到 \n）才取出解析
            handleLine(QString::fromUtf8(m_socket.readLine()).trimmed());
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError err) {
        if (err != QAbstractSocket::RemoteHostClosedError)  // 房主正常關房不當成錯誤報紅字
            emit errorOccurred(m_socket.errorString());
    });
}

void NetworkClient::connectToServer(const QString &host, quint16 port, const QString &nickname)
{
    if (m_socket.state() != QAbstractSocket::UnconnectedState) m_socket.abort(); // 清掉殘留連線
    m_nickname = nickname;
    m_playerId = 0;                                         // 重置舊編號
    m_socket.setSocketOption(QAbstractSocket::LowDelayOption, 1); // 降低畫筆延遲
    m_socket.connectToHost(host, port);                     // 發起 TCP 連線
}

void NetworkClient::disconnectFromServer()
{
    m_playerId = 0;                                         // 清除玩家編號
    if (m_socket.state() == QAbstractSocket::ConnectedState) m_socket.disconnectFromHost(); // 正常斷線
    else if (m_socket.state() != QAbstractSocket::UnconnectedState) m_socket.abort();
}

void NetworkClient::sendLine(int x1, int y1, int x2, int y2, const QColor &color, int width)
{
    sendRaw(QString("LINE|%1|%2|%3|%4|%5|%6").arg(x1).arg(y1).arg(x2).arg(y2).arg(color.name()).arg(width));
}

void NetworkClient::sendClear() { sendRaw("CLEAR"); }

void NetworkClient::sendChat(const QString &text)
{
    const QString clean = cleanText(text);
    if (!clean.isEmpty()) sendRaw("CHAT|" + clean);
}

void NetworkClient::sendRaw(const QString &msg)
{
    if (m_socket.state() == QAbstractSocket::ConnectedState)
        m_socket.write((msg + "\n").toUtf8());              // 每條指令結尾補 \n 轉 UTF-8 送出
}

void NetworkClient::handleLine(const QString &line)
{
    const QStringList p = line.split('|');                  // 用「|」切開指令與各個欄位
    if (p.isEmpty()) return;
    const QString &cmd = p[0];

    if (cmd == "ID" && p.size() >= 2)            m_playerId = p[1].toInt();
    else if (cmd == "LIST")                      emit playerListReceived(p.mid(1)); // 取出所有玩家文字
    else if (cmd == "LINE" && p.size() >= 7)     emit lineReceived(p[1].toInt(), p[2].toInt(), p[3].toInt(), p[4].toInt(), QColor(p[5]), p[6].toInt());
    else if (cmd == "CLEAR")                     emit clearReceived();
    else if (cmd == "MSG" && p.size() >= 2)      emit messageReceived(p[1]);
    else if (cmd == "ROUND" && p.size() >= 6)    emit roundStarted(p[1].toInt(), p[2].toInt(), p[3].toInt(), p[4], p[5].toInt());
    else if (cmd == "WORD" && p.size() >= 2)     emit wordReceived(p[1]);
    else if (cmd == "TICK" && p.size() >= 2)     emit tickReceived(p[1].toInt());
    else if (cmd == "END")                       emit gameEnded();
}
