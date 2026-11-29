#pragma once

#include <QColor>
#include <QPointF>
#include <QPolygonF>
#include <QString>
#include <QVector>
#include <cmath>

#include "bcontour.h"   // BezierContour — интерполяционный сплайн из исходного проекта

enum class CurveKind {
    Interpolating,  // кубический сплайн, проходящий через узлы (исходный проект)
    Bezier,         // кривая Безье по контрольным точкам
    BSpline         // B-сплайн по контрольным точкам
};

enum class KnotMode { Uniform, Clamped, Custom };

// Одна кривая. Все координаты — математические (не пиксели).
struct Curve
{
    QString name;
    CurveKind kind = CurveKind::BSpline;
    QVector<QPointF> pts;           // узлы интерполяции / контрольные точки

    // B-сплайн
    int degree = 3;
    KnotMode knotMode = KnotMode::Clamped;
    QVector<double> customKnots;

    // Интерполяционный сплайн
    bool closed = false;
    bool detectCorners = false;
    double cornerAngleDeg = 60.0;   // «Max. angle» из исходного проекта
    BezierContour contour;          // кэш: кубические сегменты Безье (см. rebuild)

    QColor color = Qt::blue;
    bool visible = true;

    // Пересчитать кэш. Вызывать после любого изменения точек/параметров.
    void rebuild();

    bool isValid() const;           // можно ли строить кривую
    bool effectiveClosed() const;   // замкнутость учитывается при >= 3 узлах
    int effectiveDegree() const;

    // Узловой вектор (для Безье и B-сплайна)
    QVector<double> clampedKnots() const;
    QVector<double> uniformKnots() const;
    bool customKnotsValid() const;
    QVector<double> knots() const;
    void fixCustomKnots();

    double domainMin() const;
    double domainMax() const;

    QPointF eval(double u) const;
    QPointF deriv(double u, int order) const;

    // Позиция, единичная касательная и знаковая кривизна в точке u
    bool frame(double u, QPointF &pos, QPointF &tangent, double &curvature) const;

    QPolygonF sample(int count = 600, double a = NAN, double b = NAN) const;

    // Повышение степени кривой Безье без изменения формы
    void elevateBezier();
};
