#include "CanvasWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>

CanvasWidget::CanvasWidget(QWidget *parent)
    : QWidget(parent)
    , m_image(Protocol::kCanvasWidth, Protocol::kCanvasHeight, QImage::Format_ARGB32)
{
    setFixedSize(Protocol::kCanvasWidth, Protocol::kCanvasHeight);
    m_image.fill(Qt::white);

    // 設定 16ms 批次送出計時器
    m_batchTimer.setInterval(Protocol::kStrokeBatchIntervalMs);
    connect(&m_batchTimer, &QTimer::timeout, this, &CanvasWidget::flushPendingSegments);
    m_batchTimer.start();
}

void CanvasWidget::setPenColor(const QColor &color)
{
    m_penColor = color;
    m_eraserMode = false;
}

void CanvasWidget::setPenWidth(int width)
{
    m_penWidth = qBound(1, width, 40);
}

void CanvasWidget::setEraserMode(bool enabled)
{
    m_eraserMode = enabled;
}

void CanvasWidget::setDrawingEnabled(bool enabled)
{
    m_drawingEnabled = enabled;
    if (!enabled) {
        m_isDrawing = false;
        m_pendingSegments.clear();
    }
}

void CanvasWidget::clearCanvas()
{
    m_image.fill(Qt::white);
    update();
}

bool CanvasWidget::saveImage(const QString &filePath) const
{
    return m_image.save(filePath);
}

void CanvasWidget::applyRemoteSegments(const QVector<Protocol::Segment> &segments,
                                       const QColor &color, int width, bool eraser)
{
    for (const auto &seg : segments) {
        drawLocalSegment(QPoint(seg.x1, seg.y1), QPoint(seg.x2, seg.y2), color, width, eraser);
    }
}

void CanvasWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.drawImage(event->rect(), m_image, event->rect());
}

void CanvasWidget::mousePressEvent(QMouseEvent *event)
{
    if (!m_drawingEnabled || event->button() != Qt::LeftButton) {
        return;
    }
    m_isDrawing = true;
    m_lastPoint = event->position().toPoint();

    // 點一下也能畫出一個點
    drawLocalSegment(m_lastPoint, m_lastPoint, m_penColor, m_penWidth, m_eraserMode);
    m_pendingSegments.append({
        static_cast<quint16>(qBound(0, m_lastPoint.x(), Protocol::kCanvasWidth - 1)),
        static_cast<quint16>(qBound(0, m_lastPoint.y(), Protocol::kCanvasHeight - 1)),
        static_cast<quint16>(qBound(0, m_lastPoint.x(), Protocol::kCanvasWidth - 1)),
        static_cast<quint16>(qBound(0, m_lastPoint.y(), Protocol::kCanvasHeight - 1))
    });
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drawingEnabled || !m_isDrawing || !(event->buttons() & Qt::LeftButton)) {
        return;
    }

    const QPoint currentPoint = event->position().toPoint();
    drawLocalSegment(m_lastPoint, currentPoint, m_penColor, m_penWidth, m_eraserMode);

    m_pendingSegments.append({
        static_cast<quint16>(qBound(0, m_lastPoint.x(), Protocol::kCanvasWidth - 1)),
        static_cast<quint16>(qBound(0, m_lastPoint.y(), Protocol::kCanvasHeight - 1)),
        static_cast<quint16>(qBound(0, currentPoint.x(), Protocol::kCanvasWidth - 1)),
        static_cast<quint16>(qBound(0, currentPoint.y(), Protocol::kCanvasHeight - 1))
    });

    m_lastPoint = currentPoint;

    if (m_pendingSegments.size() >= Protocol::kMaxSegmentsPerPacket) {
        flushPendingSegments();
    }
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_isDrawing) {
        m_isDrawing = false;
        flushPendingSegments();
    }
}

void CanvasWidget::drawLocalSegment(const QPoint &p1, const QPoint &p2,
                                    const QColor &color, int width, bool eraser)
{
    QPainter painter(&m_image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(eraser ? Qt::white : color, width,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(p1, p2);

    // 局部重繪提升效能（若高 DPI 下有殘影可改成 update();）
    update(QRect(p1, p2).normalized().adjusted(-width, -width, width, width));
}

void CanvasWidget::flushPendingSegments()
{
    if (m_pendingSegments.isEmpty()) {
        return;
    }
    emit strokesReady(m_pendingSegments, m_penColor, m_penWidth, m_eraserMode);
    m_pendingSegments.clear();
}
