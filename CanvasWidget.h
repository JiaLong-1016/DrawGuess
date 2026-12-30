#pragma once

// 畫布元件：處理本機作畫、每 16ms 批次傳送線段、同步他人筆畫，以及「復原（Undo）」功能

#include "Protocol.h"
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QTimer>
#include <QVector>
#include <QWidget>

class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(QWidget *parent = nullptr);

    void setPenColor(const QColor &color) { m_penColor = color; m_eraserMode = false; } // 設定顏色並關閉橡皮擦
    void setPenWidth(int width)           { m_penWidth = qBound(1, width, 40); }        // 限制筆刷粗細 1~40px
    void setEraserMode(bool enabled)      { m_eraserMode = enabled; }                   // 切換橡皮擦（畫白色）
    void setDrawingEnabled(bool enabled);                                               // 鎖定或解鎖畫布
    void clearCanvas();                                                                 // 清空畫布與復原紀錄
    bool saveImage(const QString &path) const { return m_image.save(path); }            // 匯出目前畫布圖片

    bool canUndoLocal() const { return findStroke(Protocol::kLocalOwnerId, true) >= 0; } // 是否有自己的筆畫可復原
    bool undoLocalStroke();                                                              // 復原自己的上一筆
    void undoStrokeBy(quint32 ownerId);                                                  // 復原指定玩家的上一筆
    void applyRemoteSegments(quint32 ownerId, const QVector<Protocol::Segment> &segs,
                             const QColor &color, int width, bool eraser, bool strokeEnd); // 畫出遠端傳來的線段

signals:
    void strokesReady(const QVector<Protocol::Segment> &segs,
                      const QColor &color, int width, bool eraser, bool strokeEnd); // 批次送出線段給網路層
    void undoAvailabilityChanged(bool canUndo);                                     // 通知主視窗更新復原按鈕

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct Stroke {                                   // 每一整筆（滑鼠按下到放開）的紀錄
        quint32 ownerId = Protocol::kLocalOwnerId;    // 0 = 自己畫的，其餘為遠端玩家 ID
        QColor color = Qt::black;                     // 筆刷顏色
        int width = 8;                                // 筆刷粗細
        bool eraser = false;                          // 是否為橡皮擦
        bool finished = false;                        // 這一筆是否已放開滑鼠完成
        QVector<Protocol::Segment> segments;          // 這一筆包含的所有線段
    };

    int findStroke(quint32 ownerId, bool finished) const; // 從尾端找某人最新一筆「進行中」或「已完成」的筆畫
    void paintSegments(QImage &img, const QVector<Protocol::Segment> &segs,
                       const QColor &color, int width, bool eraser); // 共用繪線函式
    void flushPendingSegments(bool strokeEnd);            // 把暫存線段寫進歷史並送往網路層
    void appendToStroke(quint32 ownerId, const QVector<Protocol::Segment> &segs,
                        const QColor &color, int width, bool eraser, bool strokeEnd);
    void notifyUndo();                                    // 可復原狀態改變時發出 signal

    QImage m_image;                                       // 畫面上實際顯示的圖
    QImage m_baseImage;                                   // 超過上限被烤平的底圖（重畫起點）
    QVector<Stroke> m_history;                            // 仍可復原的筆畫清單
    bool m_lastUndo = false;                              // 上次通知的「可否復原」狀態

    bool m_drawingEnabled = true, m_isDrawing = false, m_eraserMode = false;
    QColor m_penColor = Qt::black;
    int m_penWidth = 8;
    QPoint m_lastPoint;                                   // 滑鼠上一個座標點
    QVector<Protocol::Segment> m_pendingSegments;         // 等待每 16ms 批次送出的線段
    QTimer m_batchTimer;                                  // 16ms 批次送出計時器
};
