#pragma once

// 通訊協定：伺服器和客戶端共用的常數、封包種類和資料結構。
// 兩邊都 include 這個檔案，確保雙方對封包格式的理解一致。

#include <QColor>
#include <QDataStream>
#include <QPoint>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace Protocol {

// 固定畫布尺寸與協定常數
constexpr int kCanvasWidth = 800;
constexpr int kCanvasHeight = 560;
constexpr quint32 kMaxPacketSize = 4 * 1024 * 1024; // 4 MB
constexpr int kStrokeBatchIntervalMs = 16;        // 約 60 FPS 批次傳送
constexpr int kMaxSegmentsPerPacket = 64;
constexpr QDataStream::Version kStreamVersion = QDataStream::Qt_6_5;

// 復原（Undo）相關
// 伺服器分配的 playerId 從 1 開始，所以 0 可以安全地拿來代表「本機畫的筆畫」，
// 這樣畫布不需要知道自己的 playerId 也能把自己和別人的筆畫分開。
constexpr quint32 kLocalOwnerId = 0;
constexpr int kMaxUndoHistory = 100; // 超過的最舊筆畫會烤進底圖，不再能復原

// 封包類型代碼（1 byte）
enum class PacketType : quint8 {
    Join           = 0x01, // C -> S：暱稱
    JoinAck        = 0x02, // S -> C：分配的 playerId
    PlayerList     = 0x03, // S -> 全員：玩家列表
    Stroke         = 0x10, // C -> S -> 其他：批次線段
    Clear          = 0x11, // C -> S -> 全員：清空畫布
    Undo           = 0x12, // C -> S -> 其他：復原送出者的上一筆
    Chat           = 0x20, // C -> S：聊天 / 猜題
    ChatBroadcast  = 0x21, // S -> 全員：廣播訊息
    RoundStart     = 0x30, // S -> 全員：回合開始（只含提示）
    Word           = 0x31, // S -> 畫家：完整題目
    Tick           = 0x32, // S -> 全員：剩餘秒數
    RoundEnd       = 0x33, // S -> 全員：回合結束
    GameEnd        = 0x34  // S -> 全員：遊戲總結算
};

// 聊天訊息種類（用來區分底色）
enum class ChatKind : quint8 {
    Normal  = 0, // 一般對話
    System  = 1, // 系統公告
    Correct = 2  // 猜中提示
};

// 單條線段結構
struct Segment {
    quint16 x1 = 0;
    quint16 y1 = 0;
    quint16 x2 = 0;
    quint16 y2 = 0;
};

// 玩家資訊（用於計分板同步）
struct PlayerInfo {
    quint32 id = 0;
    QString nickname;
    int score = 0;
    bool isDrawer = false;
};

} // namespace Protocol

// 讓 QDataStream 可以直接序列化 Segment 與 PlayerInfo
inline QDataStream &operator<<(QDataStream &out, const Protocol::Segment &s) {
    return out << s.x1 << s.y1 << s.x2 << s.y2;
}
inline QDataStream &operator>>(QDataStream &in, Protocol::Segment &s) {
    return in >> s.x1 >> s.y1 >> s.x2 >> s.y2;
}

inline QDataStream &operator<<(QDataStream &out, const Protocol::PlayerInfo &p) {
    return out << p.id << p.nickname << p.score << p.isDrawer;
}
inline QDataStream &operator>>(QDataStream &in, Protocol::PlayerInfo &p) {
    return in >> p.id >> p.nickname >> p.score >> p.isDrawer;
}
