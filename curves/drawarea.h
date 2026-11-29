#ifndef DRAWAREA_H
#define DRAWAREA_H

#include <QPolygonF>
#include <QWidget>
#include "curvemodel.h"

struct ViewOptions
{
    bool grid = true;
    bool polygon = true;         // контрольный многоугольник / ломаная через узлы
    bool points = true;          // контрольные точки (узлы)
    bool allPolygons = false;    // показывать многоугольники и точки неактивных кривых
    bool handles = false;        // управляющие точки a_i, b_i интерполяционного сплайна
    bool ghost = true;           // «призрак» кривой до начала перетаскивания
    bool influence = true;       // зона влияния точки (B-сплайн)
    bool tangents = false;
    bool curvature = false;      // «гребёнка» кривизны
    bool paramPoint = false;     // точка + касательная + окружность кривизны
    double curvatureScale = 4000.0;
    int tangentCount = 20;
    double t = 0.5;              // положение точки на кривой, 0..1
};

class DrawArea : public QWidget
{
    Q_OBJECT
public:
    explicit DrawArea(QWidget *parent = nullptr);

    QVector<Curve> &curves() { return curves_; }
    int active() const { return active_; }
    void setActive(int i);
    Curve *activeCurve();
    ViewOptions &options() { return opt_; }

    // Пересчитать все кривые и перерисовать (после изменения параметров)
    void touch();

    double getXMin() const { return xmin; }
    double getXMax() const { return xmax; }
    double getYMin() const { return ymin; }
    double getYMax() const { return ymax; }

    // Задать область: xmax/xmin/ymin; ymax вычисляется из пропорций окна
    void setCoordinates(double xMin, double xMax, double yMin);
    void resetView();

signals:
    void modelChanged();                 // изменились точки активной кривой
    void activeChanged(int index);       // кликнули по точке другой кривой
    void viewChanged(double xmin, double xmax, double ymin, double ymax);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    // Соответствие между математической и пиксельной системами координат
    QPointF map(const QPointF &p) const;
    QPointF invMap(const QPointF &q) const;
    QPolygonF mapPoly(const QPolygonF &p) const;
    void initializeMap();                // сохраняет положение начала координат
    void applyView(double x0, double x1, double y0, double y1);

    bool hit(const QPointF &pixelPos, int &curveIdx, int &ptIdx) const;
    void drawCoordSystem(QPainter &g) const;
    void drawCurve(QPainter &g, int idx, bool isActive) const;
    void drawHandles(QPainter &g, const Curve &c) const;
    void drawParamPoint(QPainter &g, const Curve &c) const;

    QVector<Curve> curves_;
    int active_ = 0;
    ViewOptions opt_;

    double xmin = -8., xmax = 8., ymin = -6., ymax = 6.;
    double xCoeff = 50., yCoeff = 50.;
    int xSize = 0, ySize = 0;

    int dragIdx_ = -1;
    int hoverIdx_ = -1;
    bool panning_ = false;
    QPointF panLast_;
    QPolygonF ghost_;           // в математических координатах
};

#endif // DRAWAREA_H
