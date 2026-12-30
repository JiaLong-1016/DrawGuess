#include "CanvasWidget.h"
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>

CanvasWidget::CanvasWidget(QWidget *parent)
    : QWidget(parent), m_image(800, 560, QImage::Format_ARGB32)
{
    setFixedSize(800, 560);                                 // 固定 800x560，每台電腦座標才會對齊
    m_image.fill(Qt::white);                                // 一開始填滿白色背景
}

void CanvasWidget::setPen(const QColor &color, int width)
{
    m_color = color;                                        // 更新畫筆顏色
    m_width = width;                                        // 更新畫筆粗細
}

void CanvasWidget::setDrawingEnabled(bool enabled)
{
    m_canDraw = enabled;                                    // 設定能不能畫
    if (!enabled) m_drawing = false;                        // 被鎖住時立即停止作畫
}

void CanvasWidget::clearCanvas()
{
    m_image.fill(Qt::white);                                // 整張圖刷白
    update();                                               // 通知 Qt 重新顯示畫面
}

void CanvasWidget::drawLine(int x1, int y1, int x2, int y2, const QColor &color, int width)
{
    QPainter painter(&m_image);                             // 在 QImage 上建立畫筆工具
    painter.setRenderHint(QPainter::Antialiasing);          // 開啟反鋸齒讓線條滑順
    painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); // 圓頭實線筆
    painter.drawLine(x1, y1, x2, y2);                       // 畫出起點到終點的線段
    update();                                               // 要求視窗重繪
}

void CanvasWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.drawImage(event->rect(), m_image, event->rect()); // 把暫存圖片貼到螢幕上
}

void CanvasWidget::mousePressEvent(QMouseEvent *event)
{
    if (!m_canDraw || event->button() != Qt::LeftButton) return; // 不能畫或非左鍵就略過
    m_drawing = true;
    m_lastPoint = event->position().toPoint();              // 記下起點座標
    int x = qBound(0, m_lastPoint.x(), 799), y = qBound(0, m_lastPoint.y(), 559); // 限制在畫布內
    drawLine(x, y, x, y, m_color, m_width);                 // 單擊也能點出一個圓點
    emit lineDrawn(x, y, x, y, m_color, m_width);           // 通知網路送給其他人
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_canDraw || !m_drawing) return;
    QPoint cur = event->position().toPoint();               // 取得滑鼠目前位置
    int x1 = qBound(0, m_lastPoint.x(), 799), y1 = qBound(0, m_lastPoint.y(), 559);
    int x2 = qBound(0, cur.x(), 799),         y2 = qBound(0, cur.y(), 559);
    drawLine(x1, y1, x2, y2, m_color, m_width);             // 先畫自己，畫面無延遲
    emit lineDrawn(x1, y1, x2, y2, m_color, m_width);       // 同步傳給房間其他人
    m_lastPoint = cur;                                      // 更新上一個點
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) m_drawing = false; // 放開左鍵結束作畫
}
