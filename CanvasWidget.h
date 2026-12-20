#pragma once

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

    // 畫筆設定
    void setPenColor(const QColor &color);
    void setPenWidth(int width);
    void setEraserMode(bool enabled);
    void setDrawingEnabled(bool enabled);

    // 畫布操作
    void clearCanvas();
    bool saveImage(const QString &filePath) const;
    const QImage &image() const { return m_image; }

    // 供網路層呼叫：畫出別人傳來的批次線段
    void applyRemoteSegments(const QVector<Protocol::Segment> &segments,
                             const QColor &color, int width, bool eraser);

signals:
    // 每 16 ms 觸發一次，把累積的線段批次交給網路層送出
    void strokesReady(const QVector<Protocol::Segment> &segments,
                      const QColor &color, int width, bool eraser);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void drawLocalSegment(const QPoint &p1, const QPoint &p2,
                          const QColor &color, int width, bool eraser);
    void flushPendingSegments();

    QImage m_image;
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
