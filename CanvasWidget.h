#pragma once

// 畫布元件：用一張 800x560 的 QImage 存畫面，支援滑鼠畫線、橡皮擦與清空

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QWidget>

class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(QWidget *parent = nullptr);

    void setPen(const QColor &color, int width);            // 設定筆刷顏色與粗細（橡皮擦就是白色+粗筆）
    void setDrawingEnabled(bool enabled);                   // 鎖定或解鎖畫布（非畫家不能畫）
    void clearCanvas();                                     // 把畫布整張刷白
    void drawLine(int x1, int y1, int x2, int y2,
                  const QColor &color, int width);          // 在畫布上畫一條線（本機與遠端共用）

signals:
    void lineDrawn(int x1, int y1, int x2, int y2,
                   const QColor &color, int width);         // 本機每畫一筆就通知網路層送出去

protected:
    void paintEvent(QPaintEvent *event) override;           // 把 QImage 貼到視窗畫出來
    void mousePressEvent(QMouseEvent *event) override;      // 滑鼠按下開始畫
    void mouseMoveEvent(QMouseEvent *event) override;       // 滑鼠拖曳連續畫線
    void mouseReleaseEvent(QMouseEvent *event) override;    // 滑鼠放開停止畫

private:
    QImage m_image;                                         // 實際儲存畫布像素的圖片
    QColor m_color = Qt::black;                             // 目前畫筆顏色
    int m_width = 6;                                        // 目前畫筆粗細（像素）
    bool m_canDraw = true;                                  // 目前是否允許作畫
    bool m_drawing = false;                                 // 滑鼠左鍵是否正按著
    QPoint m_lastPoint;                                     // 滑鼠上一個停留點
};
