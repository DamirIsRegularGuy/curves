#include "curvemodel.h"

#include <algorithm>

namespace {

struct Spline
{
    int p;
    QVector<double> U;
    QVector<QPointF> P;
};

int findSpan(int n, int p, double u, const QVector<double> &U)
{
    if (u >= U[n]) return n - 1;
    if (u <= U[p]) return p;
    int lo = p, hi = n;
    int mid = (lo + hi) / 2;
    while (u < U[mid] || u >= U[mid + 1]) {
        if (u < U[mid]) hi = mid; else lo = mid;
        mid = (lo + hi) / 2;
    }
    return mid;
}

// Алгоритм де Бура
QPointF deBoor(const Spline &s, double u)
{
    const int n = s.P.size();
    const int p = s.p;
    const int k = findSpan(n, p, u, s.U);

    QVector<QPointF> d(p + 1);
    for (int j = 0; j <= p; ++j)
        d[j] = s.P[j + k - p];

    for (int r = 1; r <= p; ++r) {
        for (int j = p; j >= r; --j) {
            const double den = s.U[j + 1 + k - r] - s.U[j + k - p];
            const double a = (den == 0.0) ? 0.0 : (u - s.U[j + k - p]) / den;
            d[j] = (1.0 - a) * d[j - 1] + a * d[j];
        }
    }
    return d[p];
}

// Производная B-сплайна — B-сплайн степени p-1
Spline derivativeOf(const Spline &s)
{
    Spline d;
    d.p = s.p - 1;
    d.U = s.U.mid(1, s.U.size() - 2);
    for (int i = 0; i + 1 < s.P.size(); ++i) {
        const double den = s.U[i + s.p + 1] - s.U[i + 1];
        d.P.append(den == 0.0 ? QPointF(0, 0) : s.p * (s.P[i + 1] - s.P[i]) / den);
    }
    return d;
}

QPointF toQ(const R2Point &p) { return QPointF(p.x, p.y); }

} // namespace

// ---------------------------------------------------------------------------

void Curve::rebuild()
{
    contour.clear();
    if (kind != CurveKind::Interpolating || pts.size() < 2)
        return;

    // Тот же алгоритм, что в DrawArea::solve() исходного проекта
    const int count = int(pts.size());
    R2Contour nodes(count);
    for (int i = 0; i < count; ++i)
        nodes[i] = R2Point(pts[i].x(), pts[i].y());

    BezierContour result;
    if (!effectiveClosed()) {
        result.computeSplineSegment(nodes);
    } else if (!detectCorners) {
        result.computeClosedSpline(nodes);
    } else {
        std::vector<int> corners;
        const double threshold = (180.0 - cornerAngleDeg) * PI / 180.0;
        BezierContour::defineCornerPoints(nodes, corners, threshold);
        result.computeSpline(nodes, corners);
    }
    contour = result;
}

bool Curve::isValid() const
{
    if (kind == CurveKind::Interpolating)
        return !contour.empty();
    return pts.size() >= 2;
}

bool Curve::effectiveClosed() const
{
    return kind == CurveKind::Interpolating && closed && pts.size() >= 3;
}

int Curve::effectiveDegree() const
{
    const int n = pts.size();
    if (kind == CurveKind::Interpolating) return 3;
    if (n < 2) return 0;
    if (kind == CurveKind::Bezier) return n - 1;
    return std::clamp(degree, 1, n - 1);
}

QVector<double> Curve::clampedKnots() const
{
    const int n = pts.size();
    const int p = effectiveDegree();
    QVector<double> U(std::max(0, n + p + 1));
    for (int i = 0; i < U.size(); ++i) {
        if (i <= p) U[i] = 0.0;
        else if (i >= n) U[i] = n - p;
        else U[i] = i - p;
    }
    return U;
}

QVector<double> Curve::uniformKnots() const
{
    const int n = pts.size();
    const int p = effectiveDegree();
    QVector<double> U(std::max(0, n + p + 1));
    for (int i = 0; i < U.size(); ++i) U[i] = i;
    return U;
}

bool Curve::customKnotsValid() const
{
    const int n = pts.size();
    const int p = effectiveDegree();
    if (n < 2 || customKnots.size() != n + p + 1) return false;
    for (int i = 1; i < customKnots.size(); ++i)
        if (customKnots[i] < customKnots[i - 1]) return false;
    return customKnots[n] > customKnots[p];
}

QVector<double> Curve::knots() const
{
    if (kind == CurveKind::Interpolating) return {};
    if (kind == CurveKind::Bezier) return clampedKnots();
    switch (knotMode) {
    case KnotMode::Uniform: return uniformKnots();
    case KnotMode::Clamped: return clampedKnots();
    case KnotMode::Custom:  return customKnotsValid() ? customKnots : clampedKnots();
    }
    return clampedKnots();
}

void Curve::fixCustomKnots()
{
    if (knotMode == KnotMode::Custom && !customKnotsValid())
        customKnots = clampedKnots();
}

double Curve::domainMin() const
{
    if (kind == CurveKind::Interpolating) return 0.0;
    return pts.size() >= 2 ? knots()[effectiveDegree()] : 0.0;
}

double Curve::domainMax() const
{
    if (kind == CurveKind::Interpolating) return double(contour.size());
    return pts.size() >= 2 ? knots()[pts.size()] : 1.0;
}

QPointF Curve::eval(double u) const
{
    if (!isValid()) return pts.isEmpty() ? QPointF() : pts.first();

    if (kind == CurveKind::Interpolating) {
        const int m = int(contour.size());
        u = std::clamp(u, 0.0, double(m));
        const int idx = std::min(int(std::floor(u)), m - 1);
        const double t = u - idx;
        const BezierCurve &c = contour[idx];
        const double s = 1.0 - t;
        const R2Point r = c.p[0] * (s * s * s) + c.p[1] * (3 * s * s * t)
                        + c.p[2] * (3 * s * t * t) + c.p[3] * (t * t * t);
        return toQ(r);
    }

    Spline sp{effectiveDegree(), knots(), pts};
    u = std::clamp(u, sp.U[sp.p], sp.U[pts.size()]);
    return deBoor(sp, u);
}

QPointF Curve::deriv(double u, int order) const
{
    if (!isValid() || order < 1) return QPointF(0, 0);

    if (kind == CurveKind::Interpolating) {
        if (order > 2) return QPointF(0, 0);
        const int m = int(contour.size());
        u = std::clamp(u, 0.0, double(m));
        const int idx = std::min(int(std::floor(u)), m - 1);
        const double t = u - idx;
        const double s = 1.0 - t;
        const QPointF p0 = toQ(contour[idx].p[0]), p1 = toQ(contour[idx].p[1]);
        const QPointF p2 = toQ(contour[idx].p[2]), p3 = toQ(contour[idx].p[3]);
        if (order == 1)
            return 3.0 * (s * s * (p1 - p0) + 2 * s * t * (p2 - p1) + t * t * (p3 - p2));
        return 6.0 * (s * (p2 - 2 * p1 + p0) + t * (p3 - 2 * p2 + p1));
    }

    if (order > effectiveDegree()) return QPointF(0, 0);
    Spline sp{effectiveDegree(), knots(), pts};
    u = std::clamp(u, sp.U[sp.p], sp.U[pts.size()]);
    for (int i = 0; i < order; ++i) sp = derivativeOf(sp);
    return deBoor(sp, u);
}

bool Curve::frame(double u, QPointF &pos, QPointF &tangent, double &curvature) const
{
    if (!isValid()) return false;
    pos = eval(u);
    const QPointF v = deriv(u, 1);
    const QPointF a = deriv(u, 2);
    const double speed = std::hypot(v.x(), v.y());
    if (speed < 1e-9) return false;
    tangent = v / speed;
    curvature = (v.x() * a.y() - v.y() * a.x()) / (speed * speed * speed);
    return true;
}

QPolygonF Curve::sample(int count, double a, double b) const
{
    QPolygonF poly;
    if (!isValid()) return poly;
    if (std::isnan(a)) a = domainMin();
    if (std::isnan(b)) b = domainMax();
    if (kind == CurveKind::Interpolating)
        count = std::max(count, 30 * int(contour.size()));
    poly.reserve(count + 1);
    for (int i = 0; i <= count; ++i)
        poly << eval(a + (b - a) * i / count);
    return poly;
}

void Curve::elevateBezier()
{
    if (kind != CurveKind::Bezier) return;
    const int n = pts.size() - 1;
    if (n < 1) return;
    QVector<QPointF> q;
    q.append(pts[0]);
    for (int i = 1; i <= n; ++i) {
        const double a = double(i) / (n + 1);
        q.append(a * pts[i - 1] + (1.0 - a) * pts[i]);
    }
    q.append(pts[n]);
    pts = q;
    fixCustomKnots();
}
