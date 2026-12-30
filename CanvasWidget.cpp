#include "CanvasWidget.h"
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>

// 把兩點轉成線段並限制在畫布座標範圍內（避免滑鼠拖出邊界產生負值）
static Protocol::Segment makeSegment(const QPoint &p1, const QPoint &p2)
{
    const int maxX = Protocol::kCanvasWidth - 1, maxY = Protocol::kCanvasHeight - 1;
    return { quint16(qBound(0, p1.x(), maxX)), quint16(qBound(0, p1.y(), maxY)),
             quint16(qBound(0, p2.x(), maxX)), quint16(qBound(0, p2.y(), maxY)) };
}

CanvasWidget::CanvasWidget(QWidget *parent)
    : QWidget(parent)
    , m_image(Protocol::kCanvasWidth, Protocol::kCanvasHeight, QImage::Format_ARGB32)
    , m_baseImage(Protocol::kCanvasWidth, Protocol::kCanvasHeight, QImage::Format_ARGB32)
{
    setFixedSize(Protocol::kCanvasWidth, Protocol::kCanvasHeight); // 固定 800x560，所有電腦座標一致
    m_image.fill(Qt::white);
    m_baseImage.fill(Qt::white);
    m_batchTimer.setInterval(Protocol::kStrokeBatchIntervalMs);    // 每 16ms 批次送出線段（約 60 FPS）
    connect(&m_batchTimer, &QTimer::timeout, this, [this]() { flushPendingSegments(false); });
    m_batchTimer.start();
}

void CanvasWidget::setDrawingEnabled(bool enabled)
{
    m_drawingEnabled = enabled;
    if (!enabled && m_isDrawing) {                  // 畫到一半被鎖畫布（例如回合結束）：強制收尾這一筆
        m_isDrawing = false;
        flushPendingSegments(true);
    }
    m_pendingSegments.clear();
}

void CanvasWidget::clearCanvas()
{
    m_image.fill(Qt::white);                        // 畫面刷白
    m_baseImage.fill(Qt::white);                    // 底圖刷白
    m_history.clear();                              // 清空復原歷史
    update();
    notifyUndo();
}

bool CanvasWidget::undoLocalStroke()
{
    if (!canUndoLocal()) return false;              // 沒有自己的筆畫可退
    undoStrokeBy(Protocol::kLocalOwnerId);          // 退回自己的上一筆
    return true;
}

void CanvasWidget::undoStrokeBy(quint32 ownerId)
{
    const int idx = findStroke(ownerId, true);      // 找這個玩家最新一筆「已完成」的筆畫
    if (idx < 0) return;
    m_history.removeAt(idx);                        // 從歷史清單移除該筆
    m_image = m_baseImage;                          // 從底圖開始把剩下的筆畫全部重畫一次
    for (const Stroke &s : m_history) paintSegments(m_image, s.segments, s.color, s.width, s.eraser);
    update();
    notifyUndo();
}

void CanvasWidget::applyRemoteSegments(quint32 ownerId, const QVector<Protocol::Segment> &segs,
                                       const QColor &color, int width, bool eraser, bool strokeEnd)
{
    appendToStroke(ownerId, segs, color, width, eraser, strokeEnd); // 記進歷史（供對方復原用）
    paintSegments(m_image, segs, color, width, eraser);             // 直接畫到畫面上
    update();
}

void CanvasWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.drawImage(event->rect(), m_image, event->rect()); // 把暫存的 QImage 貼到視窗上
}

void CanvasWidget::mousePressEvent(QMouseEvent *event)
{
    if (!m_drawingEnabled || event->button() != Qt::LeftButton) return;
    m_isDrawing = true;
    m_lastPoint = event->position().toPoint();
    const Protocol::Segment dot = makeSegment(m_lastPoint, m_lastPoint); // 單擊也能畫出一個圓點
    paintSegments(m_image, {dot}, m_penColor, m_penWidth, m_eraserMode); // 先畫本機，避免網路延遲感
    update();
    m_pendingSegments.append(dot);
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drawingEnabled || !m_isDrawing || !(event->buttons() & Qt::LeftButton)) return;
    const QPoint cur = event->position().toPoint();
    const Protocol::Segment seg = makeSegment(m_lastPoint, cur);
    paintSegments(m_image, {seg}, m_penColor, m_penWidth, m_eraserMode); // 即時畫在本機畫布
    update();
    m_pendingSegments.append(seg);
    m_lastPoint = cur;
    if (m_pendingSegments.size() >= Protocol::kMaxSegmentsPerPacket) flushPendingSegments(false); // 滿 64 段立刻送
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_isDrawing) {
        m_isDrawing = false;
        flushPendingSegments(true);                 // 放開滑鼠：送出剩餘線段並標記「這一筆結束」
    }
}

int CanvasWidget::findStroke(quint32 ownerId, bool finished) const
{
    for (int i = m_history.size() - 1; i >= 0; --i) // 從最新往回找
        if (m_history[i].ownerId == ownerId && m_history[i].finished == finished) return i;
    return -1;
}

void CanvasWidget::paintSegments(QImage &img, const QVector<Protocol::Segment> &segs,
                                 const QColor &color, int width, bool eraser)
{
    if (segs.isEmpty()) return;
    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing);  // 開啟反鋸齒讓線條平滑
    painter.setPen(QPen(eraser ? Qt::white : color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const Protocol::Segment &s : segs) painter.drawLine(QPoint(s.x1, s.y1), QPoint(s.x2, s.y2));
}

void CanvasWidget::flushPendingSegments(bool strokeEnd)
{
    if (m_pendingSegments.isEmpty() && !strokeEnd) return; // 沒線段也沒結束就不送
    appendToStroke(Protocol::kLocalOwnerId, m_pendingSegments, m_penColor, m_penWidth, m_eraserMode, strokeEnd);
    emit strokesReady(m_pendingSegments, m_penColor, m_penWidth, m_eraserMode, strokeEnd); // 交給網路層送出
    m_pendingSegments.clear();
}

void CanvasWidget::appendToStroke(quint32 ownerId, const QVector<Protocol::Segment> &segs,
                                  const QColor &color, int width, bool eraser, bool strokeEnd)
{
    const int idx = findStroke(ownerId, false);     // 找此人「正在畫、尚未放開」的那一筆
    if (idx < 0) {
        if (segs.isEmpty()) return;                 // 空的結束通知不用開新筆
        m_history.append({ownerId, color, width, eraser, strokeEnd, segs}); // 建立新筆畫
    } else {
        m_history[idx].segments += segs;            // 把新線段接到正在畫的那一筆後面
        if (strokeEnd) m_history[idx].finished = true; // 標記這一筆已完成（之後才能復原）
    }
    while (m_history.size() > Protocol::kMaxUndoHistory) { // 超過 100 筆就把最舊的烤進底圖省記憶體
        const Stroke &old = m_history.first();
        paintSegments(m_baseImage, old.segments, old.color, old.width, old.eraser);
        m_history.removeFirst();
    }
    notifyUndo();
}

void CanvasWidget::notifyUndo()
{
    const bool ok = canUndoLocal();
    if (ok != m_lastUndo) { m_lastUndo = ok; emit undoAvailabilityChanged(ok); } // 狀態改變才通知主視窗
}
