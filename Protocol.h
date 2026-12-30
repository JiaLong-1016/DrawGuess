#pragma once

// 通訊協定：伺服器與客戶端共用的常數、封包類型與資料結構

#include <QDataStream>
#include <QString>
#include <QVector>
#include <QtGlobal>

namespace Protocol {

constexpr int kCanvasWidth = 800;                                 // 畫布寬度（像素）
constexpr int kCanvasHeight = 560;                                // 畫布高度（像素）
constexpr quint32 kMaxPacketSize = 4 * 1024 * 1024;               // 單一封包上限 4MB（防異常資料）
constexpr int kStrokeBatchIntervalMs = 16;                        // 筆畫每 16ms（約 60FPS）批次送出
constexpr int kMaxSegmentsPerPacket = 64;                         // 單包最多線段數，滿了立刻送出
constexpr QDataStream::Version kStreamVersion = QDataStream::Qt_6_5; // 固定序列化版本，確保跨版相容
constexpr quint32 kLocalOwnerId = 0;                              // 0 代表本機筆畫（伺服器 ID 從 1 起算）
constexpr int kMaxUndoHistory = 100;                              // 最多保留 100 筆可復原紀錄

// 封包種類（佔 1 byte）
enum class PacketType : quint8 {
    Join = 0x01,          // 客戶端 -> 伺服器：傳送暱稱加入房間
    JoinAck = 0x02,       // 伺服器 -> 客戶端：回傳分配的玩家 ID
    PlayerList = 0x03,    // 伺服器 -> 全員：同步在線玩家與分數
    Stroke = 0x10,        // 雙向轉發：批次畫筆線段
    Clear = 0x11,         // 雙向轉發：清空畫布
    Undo = 0x12,          // 雙向轉發：復原上一筆
    Chat = 0x20,          // 客戶端 -> 伺服器：聊天或猜題
    ChatBroadcast = 0x21, // 伺服器 -> 全員：廣播聊天 / 系統訊息
    RoundStart = 0x30,    // 伺服器 -> 全員：回合開始（含提示與畫家 ID）
    Word = 0x31,          // 伺服器 -> 畫家：私訊完整題目（防劇透）
    Tick = 0x32,          // 伺服器 -> 全員：每秒倒數通知
    RoundEnd = 0x33,      // 伺服器 -> 全員：回合結束
    GameEnd = 0x34        // 伺服器 -> 全員：整場遊戲結束
};

// 聊天訊息樣式分類
enum class ChatKind : quint8 { Normal = 0, System = 1, Correct = 2 };

// 單條畫筆線段（起點到終點）
struct Segment { quint16 x1 = 0, y1 = 0, x2 = 0, y2 = 0; };

// 玩家狀態（用於右側計分板同步）
struct PlayerInfo {
    quint32 id = 0;       // 伺服器分配的唯一編號
    QString nickname;     // 玩家暱稱
    int score = 0;        // 目前得分
    bool isDrawer = false;// 本回合是否為畫家
};

} // namespace Protocol

// 讓 QDataStream 可以直接讀寫 Segment 與 PlayerInfo
inline QDataStream &operator<<(QDataStream &out, const Protocol::Segment &s) { return out << s.x1 << s.y1 << s.x2 << s.y2; }
inline QDataStream &operator>>(QDataStream &in, Protocol::Segment &s)        { return in >> s.x1 >> s.y1 >> s.x2 >> s.y2; }
inline QDataStream &operator<<(QDataStream &out, const Protocol::PlayerInfo &p) { return out << p.id << p.nickname << p.score << p.isDrawer; }
inline QDataStream &operator>>(QDataStream &in, Protocol::PlayerInfo &p)        { return in >> p.id >> p.nickname >> p.score >> p.isDrawer; }
