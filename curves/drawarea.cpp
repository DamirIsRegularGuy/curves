#include "drawarea.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace {

constexpr double kHitRadius = 9.0;   // пикселей

QPointF eventPos(const QMouseEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position();
#else
    return e->localPos();
#endif
}

// «Красивый» шаг сетки: 1, 2, 5 · 10^k так, чтобы линии были не чаще ~24 px
double niceStep(double pxPerUnit)
{
    const double base = std::pow(10.0, std::floor(std::log10(24.0 / pxPerUnit)));
    for (double m : {1.0, 2.0, 5.0})
        if (base * m * pxPerUnit >= 24.0) return base * m;
    return base * 10.0;
}

// Вектор в математических координатах -> вектор в пикселях (ось y вниз)
QPointF pixDir(const QPointF &v) { return QPointF(v.x(), -v.y()); }

} // namespace

DrawArea::DrawArea(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_StaticContents);
    setMouseTracking(true);
    setMinimumSize(500, 400);
}

// --------------------------- координаты -----------------------------------

QPointF DrawArea::map(const QPointF &p) const
{
    return QPointF((p.x() - xmin) * xCoeff, (ymax - p.y()) * yCoeff);
}

QPointF DrawArea::invMap(const QPointF &q) const
{
    return QPointF(xmin + q.x() / xCoeff, ymax - q.y() / yCoeff);
}

QPolygonF DrawArea::mapPoly(const QPolygonF &p) const
{
    QPolygonF r;
    r.reserve(p.size());
    for (const QPointF &pt : p) r << map(pt);
    return r;
}

void DrawArea::applyView(double x0, double x1, double y0, double y1)
{
    if (width() == 0 || height() == 0 || x1 <= x0 || y1 <= y0) return;
    xmin = x0; xmax = x1; ymin = y0; ymax = y1;
    xCoeff = width() / (xmax - xmin);
    yCoeff = height() / (ymax - ymin);
    emit viewChanged(xmin, xmax, ymin, ymax);
    update();
}

void DrawArea::initializeMap()
{
    const int w = width(), h = height();
    if (w == 0 || h == 0) return;

    // Как в исходном проекте: сохраняем относительное положение начала координат
    const double yCenter = (0. - ymin) / (ymax - ymin);
    const double dx = xmax - xmin;
    const double dy = dx * double(h) / double(w);
    ymin = 0. - dy * yCenter;
    ymax = ymin + dy;
    xCoeff = double(w) / dx;
    yCoeff = double(h) / dy;
}

void DrawArea::resizeEvent(QResizeEvent *)
{
    if (width() != 0 && height() != 0 && (width() != xSize || height() != ySize)) {
        xSize = width();
        ySize = height();
        initializeMap();
        emit viewChanged(xmin, xmax, ymin, ymax);
    }
}

void DrawArea::setCoordinates(double xMin, double xMax, double yMin)
{
    if (xMax <= xMin || width() == 0) return;
    const double dy = (xMax - xMin) * double(height()) / double(width());
    applyView(xMin, xMax, yMin, yMin + dy);
}

void DrawArea::resetView()
{
    setCoordinates(-8., 8., -6.);
}

// --------------------------- модель ---------------------------------------

void DrawArea::setActive(int i)
{
    active_ = std::clamp(i, 0, std::max(0, int(curves_.size()) - 1));
    dragIdx_ = hoverIdx_ = -1;
    update();
}

Curve *DrawArea::activeCurve()
{
    return (active_ >= 0 && active_ < curves_.size()) ? &curves_[active_] : nullptr;
}

void DrawArea::touch()
{
    for (Curve &c : curves_) c.rebuild();
    update();
}

bool DrawArea::hit(const QPointF &pixelPos, int &curveIdx, int &ptIdx) const
{
    QVector<int> order;
    if (active_ >= 0 && active_ < curves_.size()) order << active_;
    for (int i = curves_.size() - 1; i >= 0; --i)
        if (i != active_) order << i;

    for (int ci : order) {
        const Curve &c = curves_[ci];
        if (!c.visible) continue;
        if (ci != active_ && !(opt_.allPolygons && opt_.points)) continue;
        for (int j = c.pts.size() - 1; j >= 0; --j) {
            const QPointF d = map(c.pts[j]) - pixelPos;
            if (std::hypot(d.x(), d.y()) <= kHitRadius) {
                curveIdx = ci;
                ptIdx = j;
                return true;
            }
        }
    }
    return false;
}

// --------------------------- мышь -----------------------------------------

void DrawArea::mousePressEvent(QMouseEvent *e)
{
    const QPointF pos = eventPos(e);

    if (e->button() == Qt::MiddleButton) {
        panning_ = true;
        panLast_ = pos;
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    Curve *c = activeCurve();
    if (!c) return;

    int ci, pi;
    if (e->button() == Qt::LeftButton) {
        if (hit(pos, ci, pi)) {
            if (ci != active_) {
                active_ = ci;
                emit activeChanged(ci);
            }
            c = activeCurve();
            ghost_ = c->sample(600);
            dragIdx_ = pi;
        } else {
            ghost_ = c->sample(600);
            c->pts.append(invMap(pos));
            c->fixCustomKnots();
            c->rebuild();
            dragIdx_ = c->pts.size() - 1;
            emit modelChanged();
        }
        update();
    } else if (e->button() == Qt::RightButton) {
        if (hit(pos, ci, pi) && ci == active_) {
            c->pts.removeAt(pi);
            c->fixCustomKnots();
            c->rebuild();
            hoverIdx_ = -1;
            emit modelChanged();
            update();
        }
    }
}

void DrawArea::mouseMoveEvent(QMouseEvent *e)
{
    const QPointF pos = eventPos(e);

    if (panning_) {
        const QPointF d = pos - panLast_;
        panLast_ = pos;
        const double dx = d.x() / xCoeff, dy = d.y() / yCoeff;
        applyView(xmin - dx, xmax - dx, ymin + dy, ymax + dy);
        return;
    }

    Curve *c = activeCurve();
    if (!c) return;

    if (dragIdx_ >= 0 && dragIdx_ < c->pts.size()) {
        c->pts[dragIdx_] = invMap(pos);
        c->rebuild();
        emit modelChanged();
    } else {
        int ci, pi;
        const bool h = hit(pos, ci, pi) && ci == active_;
        hoverIdx_ = h ? pi : -1;
        setCursor(h ? Qt::OpenHandCursor : Qt::CrossCursor);
    }
    update();
}

void DrawArea::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::MiddleButton) {
        panning_ = false;
        setCursor(Qt::CrossCursor);
        return;
    }
    dragIdx_ = -1;
    ghost_.clear();
    update();
}

void DrawArea::wheelEvent(QWheelEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF pos = e->position();
#else
    const QPointF pos = e->posF();
#endif
    const double f = std::pow(1.0015, e->angleDelta().y());   // >1 — приближение
    const QPointF c = invMap(pos);
    applyView(c.x() + (xmin - c.x()) / f, c.x() + (xmax - c.x()) / f,
              c.y() + (ymin - c.y()) / f, c.y() + (ymax - c.y()) / f);
    e->accept();
}

// --------------------------- рисование ------------------------------------

void DrawArea::drawCoordSystem(QPainter &g) const
{
    if (opt_.grid) {
        const double step = niceStep(xCoeff);
        QFont f = g.font();
        f.setPointSize(8);
        g.setFont(f);

        for (double x = std::ceil(xmin / step) * step; x <= xmax; x += step) {
            if (std::abs(x) < step * 1e-6) continue;
            g.setPen(QColor(0, 0, 0, 30));
            g.drawLine(map(QPointF(x, ymin)), map(QPointF(x, ymax)));
            g.setPen(QColor(0, 0, 0, 120));
            g.drawText(map(QPointF(x, 0)) + QPointF(3, 12), QString::number(x, 'g', 6));
        }
        for (double y = std::ceil(ymin / step) * step; y <= ymax; y += step) {
            if (std::abs(y) < step * 1e-6) continue;
            g.setPen(QColor(0, 0, 0, 30));
            g.drawLine(map(QPointF(xmin, y)), map(QPointF(xmax, y)));
            g.setPen(QColor(0, 0, 0, 120));
            g.drawText(map(QPointF(0, y)) + QPointF(4, -3), QString::number(y, 'g', 6));
        }
    }
    g.setPen(QPen(Qt::black, 1));
    g.drawLine(map(QPointF(xmin, 0)), map(QPointF(xmax, 0)));
    g.drawLine(map(QPointF(0, ymin)), map(QPointF(0, ymax)));
}

void DrawArea::paintEvent(QPaintEvent *)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.fillRect(rect(), QColor(236, 236, 240));
    drawCoordSystem(g);

    for (int i = 0; i < curves_.size(); ++i)
        if (i != active_) drawCurve(g, i, false);
    if (active_ >= 0 && active_ < curves_.size())
        drawCurve(g, active_, true);

    g.setPen(QColor(0, 0, 0, 120));
    g.drawText(10, height() - 10,
               tr("ЛКМ: добавить/перетащить точку   ПКМ: удалить точку   "
                  "Колесо: масштаб   СКМ: сдвиг"));
}

void DrawArea::drawCurve(QPainter &g, int idx, bool isActive) const
{
    const Curve &c = curves_[idx];
    if (!c.visible) return;
    const QColor col = c.color;

    // Ломаная через узлы / контрольный многоугольник
    if (opt_.polygon && (isActive || opt_.allPolygons) && c.pts.size() > 1) {
        QColor pc = col;
        pc.setAlpha(isActive ? 150 : 70);
        g.setPen(QPen(pc, 1, Qt::DashLine));
        QPolygonF poly = mapPoly(QPolygonF(c.pts));
        if (c.effectiveClosed()) poly << poly.first();
        g.drawPolyline(poly);
    }

    // «Призрак» кривой до начала перетаскивания
    if (isActive && dragIdx_ >= 0 && opt_.ghost && ghost_.size() > 1) {
        g.setPen(QPen(QColor(110, 110, 110, 170), 1.5, Qt::DotLine));
        g.drawPolyline(mapPoly(ghost_));
    }

    // Сама кривая
    if (c.isValid()) {
        g.setPen(QPen(col, isActive ? 3.0 : 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.drawPolyline(mapPoly(c.sample(600)));
    }

    // Зона влияния перетаскиваемой точки B-сплайна: параметры [U_i, U_{i+p+1}]
    if (isActive && dragIdx_ >= 0 && opt_.influence && c.isValid()
        && c.kind == CurveKind::BSpline) {
        const QVector<double> U = c.knots();
        const int p = c.effectiveDegree();
        const double a = std::max(U[dragIdx_], c.domainMin());
        const double b = std::min(U[dragIdx_ + p + 1], c.domainMax());
        if (a < b) {
            g.setPen(QPen(QColor(255, 140, 0, 200), 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.drawPolyline(mapPoly(c.sample(200, a, b)));
        }
    }

    if (!isActive) {
        if (opt_.points && opt_.allPolygons) {
            g.setPen(QPen(col, 1.5));
            g.setBrush(Qt::white);
            for (const QPointF &pt : c.pts) g.drawEllipse(map(pt), 3.5, 3.5);
        }
        return;
    }

    if (opt_.handles) drawHandles(g, c);

    // Касательные
    if (opt_.tangents && c.isValid()) {
        const int M = std::max(2, opt_.tangentCount);
        g.setPen(QPen(QColor("#e67e22"), 1.5));
        for (int j = 0; j <= M; ++j) {
            QPointF pos, T;
            double k;
            const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * j / M;
            if (!c.frame(u, pos, T, k)) continue;
            const QPointF p0 = map(pos);
            g.drawLine(p0, p0 + pixDir(T) * 28.0);
        }
    }

    // Гребёнка кривизны
    if (opt_.curvature && c.isValid()) {
        const int M = 300;
        QPolygonF tips;
        g.setPen(QPen(QColor(200, 30, 90, 90), 1));
        for (int j = 0; j <= M; ++j) {
            QPointF pos, T;
            double k;
            const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * j / M;
            if (!c.frame(u, pos, T, k)) continue;
            const double kPix = k / xCoeff;                 // кривизна в 1/пиксель
            const QPointF p0 = map(pos);
            // зубец направлен от центра кривизны: -n в мат. координатах = (Ty, Tx) в пикселях
            const QPointF tip = p0 + QPointF(T.y(), T.x()) * (kPix * opt_.curvatureScale);
            if (j % 2 == 0) g.drawLine(p0, tip);
            tips << tip;
        }
        g.setPen(QPen(QColor(200, 30, 90), 1.5));
        g.drawPolyline(tips);
    }

    if (opt_.paramPoint) drawParamPoint(g, c);

    // Контрольные точки / узлы
    if (opt_.points) {
        QFont f = g.font();
        f.setPointSize(9);
        g.setFont(f);
        for (int j = 0; j < c.pts.size(); ++j) {
            const bool hot = (j == dragIdx_ || j == hoverIdx_);
            const QPointF p = map(c.pts[j]);
            g.setPen(QPen(col, 2));
            g.setBrush(hot ? col : QColor(Qt::white));
            g.drawEllipse(p, hot ? 7.5 : 6.0, hot ? 7.5 : 6.0);
            g.setPen(QColor(60, 60, 60));
            g.drawText(p + QPointF(9, -9), QStringLiteral("P%1").arg(j));
        }
    }
}

// Управляющие точки a_i (пурпурные) и b_i (зелёные) кубических сегментов Безье
void DrawArea::drawHandles(QPainter &g, const Curve &c) const
{
    if (c.kind != CurveKind::Interpolating) return;
    const double d = 4.0;
    for (size_t i = 0; i < c.contour.size(); ++i) {
        const BezierCurve &s = c.contour[i];
        const QPointF q0(s.p[0].x, s.p[0].y), a(s.p[1].x, s.p[1].y);
        const QPointF b(s.p[2].x, s.p[2].y), q1(s.p[3].x, s.p[3].y);
        g.setPen(QPen(QColor(0, 0, 0, 50), 1));
        g.drawLine(map(q0), map(a));
        g.drawLine(map(q1), map(b));

        g.setPen(QPen(Qt::magenta, 2));
        const QPointF pa = map(a);
        g.drawLine(pa + QPointF(-d, -d), pa + QPointF(d, d));
        g.drawLine(pa + QPointF(-d, d), pa + QPointF(d, -d));

        g.setPen(QPen(QColor(0, 120, 0), 2));
        const QPointF pb = map(b);
        g.drawLine(pb + QPointF(-d, -d), pb + QPointF(d, d));
        g.drawLine(pb + QPointF(-d, d), pb + QPointF(d, -d));
    }
}

void DrawArea::drawParamPoint(QPainter &g, const Curve &c) const
{
    if (!c.isValid()) return;
    const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * opt_.t;
    QPointF pos, T;
    double k;
    if (!c.frame(u, pos, T, k)) return;
    const QPointF p0 = map(pos);

    g.setPen(QPen(QColor("#2980b9"), 2));
    g.drawLine(p0 - pixDir(T) * 60.0, p0 + pixDir(T) * 60.0);

    if (std::abs(k) > 1e-9) {
        const double R = 1.0 / std::abs(k);                  // радиус в мат. единицах
        const QPointF n(-T.y(), T.x());                      // левая нормаль
        const QPointF centre = map(pos + n / k);
        const double Rpx = R * xCoeff;
        if (Rpx < 5000) {
            g.setPen(QPen(QColor(41, 128, 185, 160), 1.5, Qt::DashLine));
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(centre, Rpx, Rpx);
            g.drawLine(p0, centre);
        }
    }
    g.setPen(QPen(Qt::black, 1));
    g.setBrush(QColor("#2980b9"));
    g.drawEllipse(p0, 5, 5);

    g.setPen(QColor(30, 30, 30));
    g.drawText(12, 20, tr("u = %1    κ = %2    R = %3")
                           .arg(u, 0, 'f', 3)
                           .arg(k, 0, 'g', 4)
                           .arg(std::abs(k) > 1e-9 ? QString::number(1.0 / std::abs(k), 'g', 4)
                                                   : QStringLiteral("∞")));
}
