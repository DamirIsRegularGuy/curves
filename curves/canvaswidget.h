#pragma once

#include <QPolygonF>
#include <QWidget>
#include "curves.h"

struct ViewOptions
{
    bool grid = true;
    bool polygon = true;        // контрольный многоугольник
    bool allPolygons = false;   // многоугольники и точки неактивных кривых
    bool points = true;
    bool tangents = false;
    bool curvature = false;     // «гребёнка» кривизны
    bool ghost = true;          // «призрак» кривой до начала перетаскивания
    bool influence = true;      // подсветка зоны влияния точки (локальность B-сплайна)
    bool paramPoint = false;    // точка на кривой + соприкасающаяся окружность
    double curvatureScale = 4000.0;
    int tangentCount = 20;
    double t = 0.5;             // 0..1 — положение точки на кривой
};

class CanvasWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CanvasWidget(QWidget *parent = nullptr);

    QVector<Curve> &curves() { return curves_; }
    int active() const { return active_; }
    void setActive(int i);
    Curve *activeCurve();
    ViewOptions &options() { return opt_; }

signals:
    void modelChanged();          // изменились точки активной кривой
    void activeChanged(int index); // пользователь кликнул по точке другой кривой

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    bool hit(const QPointF &pos, int &curveIdx, int &ptIdx) const;
    void drawGrid(QPainter &g) const;
    void drawCurve(QPainter &g, int idx, bool isActive) const;
    void drawParamPoint(QPainter &g, const Curve &c) const;

    QVector<Curve> curves_;
    int active_ = 0;
    ViewOptions opt_;

    int dragIdx_ = -1;
    int hoverIdx_ = -1;
    QPolygonF ghost_;
};
