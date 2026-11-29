#ifndef BEZIER_CONTOUR_H
#define BEZIER_CONTOUR_H

#include <cmath>
#include <vector>
#include <cassert>
#include "r2geom.h"

// Cubic Bezier curve
class BezierCurve {
public:
    R2Point p[4];

    BezierCurve(
        const R2Point& a = R2Point(),
        const R2Point& b = R2Point(),
        const R2Point& c = R2Point(),
        const R2Point& d = R2Point()
    ) {
        p[0] = a; p[1] = b; p[2] = c; p[3] = d;
    }

    R2Point value(double t) const;
};

class BezierContour: public std::vector<BezierCurve> {
public:
    BezierContour() {}

    BezierContour(const std::vector<BezierCurve>& c) {
        *this = c;
    }

    double tmin() const { return 0.; }
    double tmax() const { return double(size()); }

    R2Point value(double t) const {
        assert(tmin() <= t && t <= tmax() && size() > 0);
        int idx = int(t);
        if (idx == int(size()))
            --idx;
        return at(idx).value(t - floor(t));
    }

    void computeClosedSpline(const R2Contour& nodes);

    // Compute non-closed segment between corner points
    // The program adds a segment to the contour
    void computeSplineSegment(const R2Contour& nodes);

    static int defineCornerPoints(
        const R2Contour& nodes,         // Input: closed polygon
        std::vector<int>& cornerPoints, // Output: corner points indices
        double angleThreshold = PI*2./3.   // minimal angle between 2 vectors
    );                                     // (p_i - p_i-1) and (p_i+1 - p_i)

    void computeSpline(
        const R2Contour& nodes,         // Input: nodes of interpolation
        std::vector<int>& cornerPoints  // Input: corner points indices
    );
};

#endif
