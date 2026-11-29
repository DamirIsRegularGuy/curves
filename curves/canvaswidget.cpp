#include "canvaswidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QtMath>
#include <algorithm>

namespace {
constexpr double kHitRadius = 10.0;

QPointF eventPos(const QMouseEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position();
#else
    return e->localPos();
#endif
}
} // namespace

CanvasWidget::CanvasWidget(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(500, 400);
}

void CanvasWidget::setActive(int i)
{
    active_ = std::clamp(i, 0, std::max(0, int(curves_.size()) - 1));
    dragIdx_ = hoverIdx_ = -1;
    update();
}

Curve *CanvasWidget::activeCurve()
{
    return (active_ >= 0 && active_ < curves_.size()) ? &curves_[active_] : nullptr;
}

bool CanvasWidget::hit(const QPointF &pos, int &curveIdx, int &ptIdx) const
{
    // Сначала активная кривая, затем остальные (с конца)
    QVector<int> order;
    if (active_ >= 0 && active_ < curves_.size()) order << active_;
    for (int i = curves_.size() - 1; i >= 0; --i)
        if (i != active_) order << i;

    for (int ci : order) {
        const Curve &c = curves_[ci];
        if (!c.visible) continue;
        if (ci != active_ && !(opt_.allPolygons && opt_.points)) continue;
        for (int j = c.pts.size() - 1; j >= 0; --j) {
            const QPointF d = c.pts[j] - pos;
            if (std::hypot(d.x(), d.y()) <= kHitRadius) {
                curveIdx = ci;
                ptIdx = j;
                return true;
            }
        }
    }
    return false;
}

void CanvasWidget::mousePressEvent(QMouseEvent *e)
{
    const QPointF pos = eventPos(e);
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
            c->pts.append(pos);
            c->fixCustomKnots();
            dragIdx_ = c->pts.size() - 1;
            emit modelChanged();
        }
        update();
    } else if (e->button() == Qt::RightButton) {
        if (hit(pos, ci, pi) && ci == active_) {
            c->pts.removeAt(pi);
            c->fixCustomKnots();
            hoverIdx_ = -1;
            emit modelChanged();
            update();
        }
    }
}

void CanvasWidget::mouseMoveEvent(QMouseEvent *e)
{
    const QPointF pos = eventPos(e);
    Curve *c = activeCurve();
    if (!c) return;

    if (dragIdx_ >= 0 && dragIdx_ < c->pts.size()) {
        c->pts[dragIdx_] = QPointF(std::clamp(pos.x(), 0.0, double(width())),
                                   std::clamp(pos.y(), 0.0, double(height())));
        emit modelChanged();
    } else {
        int ci, pi;
        const bool h = hit(pos, ci, pi) && ci == active_;
        const int newHover = h ? pi : -1;
        if (newHover != hoverIdx_) hoverIdx_ = newHover;
        setCursor(h ? Qt::OpenHandCursor : Qt::CrossCursor);
    }
    update();
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent *)
{
    dragIdx_ = -1;
    ghost_.clear();
    update();
}

void CanvasWidget::drawGrid(QPainter &g) const
{
    g.setPen(QPen(QColor(0, 0, 0, 18), 1));
    for (int x = 0; x < width(); x += 50) g.drawLine(x, 0, x, height());
    for (int y = 0; y < height(); y += 50) g.drawLine(0, y, width(), y);
}

void CanvasWidget::paintEvent(QPaintEvent *)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.fillRect(rect(), QColor("#fbfbfd"));
    if (opt_.grid) drawGrid(g);

    for (int i = 0; i < curves_.size(); ++i)
        if (i != active_) drawCurve(g, i, false);
    if (active_ >= 0 && active_ < curves_.size())
        drawCurve(g, active_, true);

    g.setPen(QColor(0, 0, 0, 110));
    g.drawText(10, height() - 10,
               tr("ЛКМ: добавить/перетащить точку   ПКМ: удалить точку"));
}

void CanvasWidget::drawCurve(QPainter &g, int idx, bool isActive) const
{
    const Curve &c = curves_[idx];
    if (!c.visible) return;
    const QColor col = c.color;

    // Контрольный многоугольник
    if (opt_.polygon && (isActive || opt_.allPolygons) && c.pts.size() > 1) {
        QColor pc = col;
        pc.setAlpha(isActive ? 150 : 70);
        g.setPen(QPen(pc, 1, Qt::DashLine));
        g.drawPolyline(QPolygonF(c.pts));
    }

    // «Призрак» кривой до начала перетаскивания
    if (isActive && dragIdx_ >= 0 && opt_.ghost && ghost_.size() > 1) {
        g.setPen(QPen(QColor(120, 120, 120, 150), 1.5, Qt::DotLine));
        g.drawPolyline(ghost_);
    }

    // Сама кривая
    if (c.isValid()) {
        g.setPen(QPen(col, isActive ? 3.0 : 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.drawPolyline(c.sample(600));
    }

    // Зона влияния перетаскиваемой точки: у B-сплайна это [U_i, U_{i+p+1}]
    if (isActive && dragIdx_ >= 0 && opt_.influence && c.isValid()
        && c.type == CurveType::BSpline) {
        const QVector<double> U = c.knots();
        const int p = c.effectiveDegree();
        const double a = std::max(U[dragIdx_], c.domainMin());
        const double b = std::min(U[dragIdx_ + p + 1], c.domainMax());
        if (a < b) {
            g.setPen(QPen(QColor(255, 140, 0, 200), 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.drawPolyline(c.sample(200, a, b));
        }
    }

    if (!isActive) {
        if (opt_.points && opt_.allPolygons) {
            g.setPen(QPen(col, 1.5));
            g.setBrush(Qt::white);
            for (const QPointF &pt : c.pts) g.drawEllipse(pt, 3.5, 3.5);
        }
        return;
    }

    // Касательные
    if (opt_.tangents && c.isValid()) {
        const int M = std::max(2, opt_.tangentCount);
        g.setPen(QPen(QColor("#e67e22"), 1.5));
        for (int j = 0; j <= M; ++j) {
            QPointF pos, T;
            double k;
            const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * j / M;
            if (c.frame(u, pos, T, k)) g.drawLine(pos, pos + T * 28.0);
        }
    }

    // Гребёнка кривизны
    if (opt_.curvature && c.isValid()) {
        const int M = 200;
        QPolygonF tips;
        g.setPen(QPen(QColor(200, 30, 90, 90), 1));
        for (int j = 0; j <= M; ++j) {
            QPointF pos, T;
            double k;
            const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * j / M;
            if (!c.frame(u, pos, T, k)) continue;
            const QPointF n(-T.y(), T.x());
            const QPointF tip = pos - n * (k * opt_.curvatureScale);
            if (j % 2 == 0) g.drawLine(pos, tip);
            tips << tip;
        }
        g.setPen(QPen(QColor(200, 30, 90), 1.5));
        g.drawPolyline(tips);
    }

    if (opt_.paramPoint) drawParamPoint(g, c);

    // Контрольные точки
    if (opt_.points) {
        QFont f = g.font();
        f.setPointSize(9);
        g.setFont(f);
        for (int j = 0; j < c.pts.size(); ++j) {
            const bool hot = (j == dragIdx_ || j == hoverIdx_);
            g.setPen(QPen(col, 2));
            g.setBrush(hot ? col : QColor(Qt::white));
            g.drawEllipse(c.pts[j], hot ? 7.5 : 6.0, hot ? 7.5 : 6.0);
            g.setPen(QColor(60, 60, 60));
            g.drawText(c.pts[j] + QPointF(9, -9), QStringLiteral("P%1").arg(j));
        }
    }
}

void CanvasWidget::drawParamPoint(QPainter &g, const Curve &c) const
{
    if (!c.isValid()) return;
    const double u = c.domainMin() + (c.domainMax() - c.domainMin()) * opt_.t;
    QPointF pos, T;
    double k;
    if (!c.frame(u, pos, T, k)) return;

    // Касательная
    g.setPen(QPen(QColor("#2980b9"), 2));
    g.drawLine(pos - T * 60.0, pos + T * 60.0);

    // Соприкасающаяся окружность
    if (std::abs(k) > 1e-6) {
        const double R = 1.0 / std::abs(k);
        const QPointF n(-T.y(), T.x());
        const QPointF centre = pos + n / k;
        if (R < 5000) {
            g.setPen(QPen(QColor(41, 128, 185, 160), 1.5, Qt::DashLine));
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(centre, R, R);
            g.drawLine(pos, centre);
        }
    }
    g.setPen(QPen(Qt::black, 1));
    g.setBrush(QColor("#2980b9"));
    g.drawEllipse(pos, 5, 5);

    g.setPen(QColor(30, 30, 30));
    g.drawText(12, 20, tr("u = %1   κ = %2   R = %3")
                           .arg(u, 0, 'f', 3)
                           .arg(k, 0, 'g', 4)
                           .arg(std::abs(k) > 1e-9 ? QString::number(1.0 / std::abs(k), 'f', 1)
                                                   : QStringLiteral("∞")));
}
