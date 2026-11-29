#pragma once

#include <QColor>
#include <QPointF>
#include <QPolygonF>
#include <QString>
#include <QVector>
#include <cmath>

enum class CurveType { Bezier, BSpline };
enum class KnotMode { Uniform, Clamped, Custom };

// Одна кривая: контрольные точки + параметры. Кривая Безье реализована как
// частный случай B-сплайна (степень n-1, зажатый узловой вектор [0..0,1..1]),
// поэтому для вычислений используется единый алгоритм де Бура.
struct Curve
{
    QString name;
    CurveType type = CurveType::BSpline;
    int degree = 3;                       // желаемая степень (для B-сплайна)
    KnotMode knotMode = KnotMode::Clamped;
    QVector<double> customKnots;          // пользовательский узловой вектор
    QVector<QPointF> pts;                 // контрольные точки
    QColor color = Qt::blue;
    bool visible = true;

    // Реальная степень: для Безье = n-1, для B-сплайна = min(degree, n-1)
    int effectiveDegree() const;
    bool isValid() const { return pts.size() >= 2; }

    QVector<double> clampedKnots() const;
    QVector<double> uniformKnots() const;
    bool customKnotsValid() const;
    QVector<double> knots() const;        // итоговый узловой вектор (с учётом режима)
    void fixCustomKnots();                // пересоздать custom-узлы при смене структуры

    double domainMin() const;
    double domainMax() const;

    QPointF eval(double u) const;
    QPointF deriv(double u, int order) const;

    // Локальный репер: позиция, единичная касательная, знаковая кривизна
    bool frame(double u, QPointF &pos, QPointF &tangent, double &curvature) const;

    // Равномерная выборка кривой по параметру [a, b] (по умолчанию вся область)
    QPolygonF sample(int count = 500, double a = NAN, double b = NAN) const;

    // Повышение степени кривой Безье (форма не меняется, добавляется точка)
    void elevateBezier();
};
