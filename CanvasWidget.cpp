#include "CanvasWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>

// 把兩個點轉成要送出的線段；座標限制在畫布範圍內（滑鼠拖出畫布外也不會出錯）
// static：只在這個檔案裡使用
static Protocol::Segment makeSegment(const QPoint &p1, const QPoint &p2)
{
    const int maxX = Protocol::kCanvasWidth - 1;
    const int maxY = Protocol::kCanvasHeight - 1;
    Protocol::Segment seg;
    seg.x1 = quint16(qBound(0, p1.x(), maxX));
    seg.y1 = quint16(qBound(0, p1.y(), maxY));
    seg.x2 = quint16(qBound(0, p2.x(), maxX));
    seg.y2 = quint16(qBound(0, p2.y(), maxY));
    return seg;
}

CanvasWidget::CanvasWidget(QWidget *parent)
    : QWidget(parent)
    , m_image(Protocol::kCanvasWidth, Protocol::kCanvasHeight, QImage::Format_ARGB32)
    , m_baseImage(Protocol::kCanvasWidth, Protocol::kCanvasHeight, QImage::Format_ARGB32)
{
    setFixedSize(Protocol::kCanvasWidth, Protocol::kCanvasHeight);
    m_image.fill(Qt::white);
    m_baseImage.fill(Qt::white);

    // 設定 16ms 批次送出計時器
    m_batchTimer.setInterval(Protocol::kStrokeBatchIntervalMs);
    connect(&m_batchTimer, &QTimer::timeout, this, [this]() { flushPendingSegments(false); });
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
    if (!enabled && m_isDrawing) {
        // 畫到一半被收走畫筆（例如回合結束）：補送一個結束旗標，
        // 免得這一筆在大家的歷史裡一直處於「未完成」而不能復原
        m_isDrawing = false;
        flushPendingSegments(true);
    }
    m_pendingSegments.clear();
}

void CanvasWidget::clearCanvas()
{
    m_image.fill(Qt::white);
    m_baseImage.fill(Qt::white);
    m_history.clear();
    m_openStrokes.clear();
    update();
    notifyUndoAvailability();
}

bool CanvasWidget::saveImage(const QString &filePath) const
{
    return m_image.save(filePath);
}

bool CanvasWidget::canUndoLocal() const
{
    const int openIndex = m_openStrokes.value(Protocol::kLocalOwnerId, -1);
    for (int i = m_history.size() - 1; i >= 0; --i) {
        if (m_history[i].ownerId == Protocol::kLocalOwnerId && i != openIndex) {
            return true;
        }
    }
    return false;
}

bool CanvasWidget::undoLocalStroke()
{
    if (!canUndoLocal()) {
        return false;
    }
    undoStrokeBy(Protocol::kLocalOwnerId);
    return true;
}

void CanvasWidget::undoStrokeBy(quint32 ownerId)
{
    // 從最新往回找這個人的筆畫；跳過他「正在畫、還沒放開滑鼠」的那一筆
    const int openIndex = m_openStrokes.value(ownerId, -1);
    for (int i = m_history.size() - 1; i >= 0; --i) {
        if (m_history[i].ownerId != ownerId || i == openIndex) {
            continue;
        }
        m_history.removeAt(i);
        // 移掉一筆之後，排在它後面的「進行中筆畫」索引要往前挪一格
        for (auto it = m_openStrokes.begin(); it != m_openStrokes.end(); ++it) {
            if (*it > i) {
                --(*it);
            }
        }
        rebuildImage();
        notifyUndoAvailability();
        return;
    }
}

void CanvasWidget::applyRemoteSegments(quint32 ownerId, const QVector<Protocol::Segment> &segments,
                                       const QColor &color, int width, bool eraser, bool strokeEnd)
{
    appendToStroke(ownerId, segments, color, width, eraser, strokeEnd);
    for (const Protocol::Segment &seg : segments) {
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
    m_pendingSegments.append(makeSegment(m_lastPoint, m_lastPoint));
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drawingEnabled || !m_isDrawing || !(event->buttons() & Qt::LeftButton)) {
        return;
    }

    const QPoint currentPoint = event->position().toPoint();
    drawLocalSegment(m_lastPoint, currentPoint, m_penColor, m_penWidth, m_eraserMode);

    m_pendingSegments.append(makeSegment(m_lastPoint, currentPoint));

    m_lastPoint = currentPoint;

    if (m_pendingSegments.size() >= Protocol::kMaxSegmentsPerPacket) {
        flushPendingSegments(false);
    }
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_isDrawing) {
        m_isDrawing = false;
        flushPendingSegments(true);
    }
}

void CanvasWidget::drawSegmentsOn(QImage &image, const Stroke &stroke)
{
    if (stroke.segments.isEmpty()) {
        return;
    }
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(stroke.eraser ? Qt::white : stroke.color, stroke.width,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const Protocol::Segment &seg : stroke.segments) {
        painter.drawLine(QPoint(seg.x1, seg.y1), QPoint(seg.x2, seg.y2));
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

void CanvasWidget::flushPendingSegments(bool strokeEnd)
{
    // 沒有新線段、又不是「這一筆結束」，就沒有東西要處理
    if (m_pendingSegments.isEmpty() && !strokeEnd) {
        return;
    }
    // 自己的筆畫一律記在 kLocalOwnerId 底下（畫布不需要知道自己的 playerId）
    appendToStroke(Protocol::kLocalOwnerId, m_pendingSegments,
                   m_penColor, m_penWidth, m_eraserMode, strokeEnd);
    emit strokesReady(m_pendingSegments, m_penColor, m_penWidth, m_eraserMode, strokeEnd);
    m_pendingSegments.clear();
}

void CanvasWidget::appendToStroke(quint32 ownerId, const QVector<Protocol::Segment> &segments,
                                  const QColor &color, int width, bool eraser, bool strokeEnd)
{
    auto it = m_openStrokes.find(ownerId);
    if (it == m_openStrokes.end()) {
        if (segments.isEmpty()) {
            return; // 空的結束通知，而且沒有進行中的筆畫：不用開新的一筆
        }
        Stroke stroke;
        stroke.ownerId = ownerId;
        stroke.color = color;
        stroke.width = width;
        stroke.eraser = eraser;
        stroke.segments = segments;
        m_history.append(stroke);
        if (!strokeEnd) {
            m_openStrokes.insert(ownerId, int(m_history.size()) - 1);
        }
    } else {
        m_history[*it].segments += segments;
        if (strokeEnd) {
            m_openStrokes.erase(it);
        }
    }
    trimHistory();
    notifyUndoAvailability();
}

void CanvasWidget::trimHistory()
{
    // 歷史太長會一直吃記憶體，也讓重畫變慢。
    // 把最舊的筆畫畫進底圖後丟掉 —— 畫面看起來完全一樣，只是那幾筆不能再復原。
    while (m_history.size() > Protocol::kMaxUndoHistory) {
        drawSegmentsOn(m_baseImage, m_history.first());
        m_history.removeFirst();
        for (auto it = m_openStrokes.begin(); it != m_openStrokes.end(); ) {
            if (--(*it) < 0) {
                it = m_openStrokes.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void CanvasWidget::rebuildImage()
{
    m_image = m_baseImage;
    for (const Stroke &stroke : m_history) {
        drawSegmentsOn(m_image, stroke);
    }
    update();
}

void CanvasWidget::notifyUndoAvailability()
{
    const bool available = canUndoLocal();
    if (available != m_lastUndoAvailable) {
        m_lastUndoAvailable = available;
        emit undoAvailabilityChanged(available);
    }
}
