#pragma once

// 畫布元件
// 自己畫的線：先畫在本機的 QImage 上，再每 16 ms 把累積的線段一次交給網路層送出。
// 別人畫的線：由網路層收到後呼叫 applyRemoteSegments() 畫上來。
//
// 復原（Undo）：
// 光有一張 QImage 沒辦法「退一步」，所以另外保留一份筆畫歷史。
// 每一筆（按下到放開）記成一個 Stroke，復原時把該筆從歷史移除，再從底圖重畫全部。
// 線段是每 16 ms 分批送出的，所以用 ownerId 把同一個人的批次串成一筆，
// 並靠 strokeEnd 旗標知道這一筆畫完了。

#include "Protocol.h"
#include <QColor>
#include <QHash>
#include <QImage>
#include <QPoint>
#include <QTimer>
#include <QVector>
#include <QWidget>

class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(QWidget *parent = nullptr);

    // 畫筆設定
    void setPenColor(const QColor &color);
    void setPenWidth(int width);
    void setEraserMode(bool enabled);
    void setDrawingEnabled(bool enabled);

    // 畫布操作
    void clearCanvas();
    bool saveImage(const QString &filePath) const;

    // 復原自己的上一筆；有東西可以退才回傳 true（回傳值用來決定要不要通知其他人）
    bool undoLocalStroke();
    // 還有沒有自己的筆畫可以退（用來決定按鈕要不要變灰）
    bool canUndoLocal() const;

    // 供網路層呼叫：畫出別人傳來的批次線段
    void applyRemoteSegments(quint32 ownerId, const QVector<Protocol::Segment> &segments,
                             const QColor &color, int width, bool eraser, bool strokeEnd);
    // 供網路層呼叫：某個人退了一筆
    void undoStrokeBy(quint32 ownerId);

signals:
    // 每 16 ms 觸發一次，把累積的線段批次交給網路層送出
    // strokeEnd = true 代表滑鼠已放開，這一筆到此結束
    void strokesReady(const QVector<Protocol::Segment> &segments,
                      const QColor &color, int width, bool eraser, bool strokeEnd);
    // 可復原的筆畫數量改變時發出，讓主視窗更新「復原」按鈕
    void undoAvailabilityChanged(bool canUndo);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    // 一整筆畫（滑鼠按下到放開）
    struct Stroke {
        quint32 ownerId = Protocol::kLocalOwnerId;
        QColor color = Qt::black;
        int width = 8;
        bool eraser = false;
        QVector<Protocol::Segment> segments;
    };

    void drawSegmentsOn(QImage &image, const Stroke &stroke);
    void drawLocalSegment(const QPoint &p1, const QPoint &p2,
                          const QColor &color, int width, bool eraser);
    void flushPendingSegments(bool strokeEnd);

    // 把線段加進某人「正在畫的那一筆」，必要時先開新的一筆
    void appendToStroke(quint32 ownerId, const QVector<Protocol::Segment> &segments,
                        const QColor &color, int width, bool eraser, bool strokeEnd);
    void trimHistory();          // 歷史過長時把最舊的筆畫烤進底圖
    void rebuildImage();         // 從底圖重畫所有歷史筆畫
    void notifyUndoAvailability();

    QImage m_image;              // 目前顯示的畫面
    QImage m_baseImage;          // 已經不能復原的部分（重畫的起點）
    QVector<Stroke> m_history;   // 還能復原的筆畫
    QHash<quint32, int> m_openStrokes; // ownerId -> 該人正在畫的那一筆在 m_history 的位置
    bool m_lastUndoAvailable = false;

    bool m_drawingEnabled = true;
    bool m_isDrawing = false;
    bool m_eraserMode = false;
    QColor m_penColor = Qt::black;
    int m_penWidth = 8;
    QPoint m_lastPoint;

    // 16ms 批次傳送暫存區
    QVector<Protocol::Segment> m_pendingSegments;
    QTimer m_batchTimer;
};
