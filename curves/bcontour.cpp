#include <iostream>
#include <cassert>
#include "bcontour.h"
#include "cyclicmatrix.h"

using namespace std;

// #define TEST_PRINT

R2Point BezierCurve::value(double t) const {
    assert(0. <= t && t <= 1.);
    double t2 = t*t; double t3 = t2*t;
    double minust = (1. - t);
    double minust2 = minust*minust;
    double minust3 = minust2*minust;
    return (
        p[0]*minust3 +
        p[1]*minust2*t*3. +
        p[2]*minust*t2*3. +
        p[3]*t3
    );
}

void BezierContour::computeClosedSpline(const R2Contour& nodes) {
    assert(nodes.size() >= 3);
    if (nodes.size() < 3)
        return;
    int m = int(nodes.size());
    CyclicExtMatrix<R2Point> matr(2*m, 2, 2, 2);

    // Compose an extended matrix of linear system
    // 2nd derivative equal in Q[i] =>
    //     A[i-1] - 2*B[i-1] + Q[i] = Q[i] - 2*A[i] + B[i] =>
    // A[i-1] - 2*B[i-1] + 2A[i] - B[i] = 0
    //------------------------------
    // 1st derivative equal in Q[i] =>
    //     Q[i] - B[i-1] = A[i] - Q[i] =>
    // B[i-1] + A[i] = 2*Q[i]
    //------------------------------
    // Variables: A[0] B[0]  A[1] B[1]  ...  A[n-1] B[n-1] A[n] B[n]
    for (int i = 0; i < m; ++i) {
        // i is a node number
        int row = 2*i;
        int ai = row;
        int bi = ai + 1;
        int aiprev = ai - 2;
        if (aiprev < 0)
            aiprev += 2*m;
        int biprev = ai - 1;
        if (biprev < 0)
            biprev += 2*m;

        matr.at(row, aiprev) = 1.;          // A[i-1]
        matr.at(row, biprev) = (-2.);       // - 2*B[i-1]
        matr.at(row, ai) = 2.;              // + 2*A[i]
        matr.at(row, bi) = (-1.);           // - B[i]
        matr.right(row) = R2Point(0., 0.);  // = 0

        ++row;

        matr.at(row, biprev) = 1.;          // B[i-1]
        matr.at(row, ai) = 1.;              // + A[i]
        matr.right(row) = nodes[i]*2.;          // = 2*Q[i]
    }

#   ifdef TEST_PRINT
    cout << "Initial matrix:" << endl;
    matr.print();
#endif

    std::vector<R2Point> p(2*m);
    if (matr.solve(p)) {
        clear();
        for (int i = 0; i < m; ++i) {
            int idx0 = i;
            int idx1 = i + 1;
            if (idx1 >= m)
                idx1 = 0;
            push_back(
                BezierCurve(
                    nodes[idx0],
                    p[2*i],
                    p[2*i+1],
                    nodes[idx1]
                )
            );
        }
    }
}

void BezierContour::computeSplineSegment(const R2Contour& nodes) {
    int n = int(nodes.size() - 1); // Number of Bezier curves

    CyclicExtMatrix<R2Point> matr(2*n, 1, 3, 0);

    // Compose an extended matrix of linear system
    // 2nd derivative equal in Q[i] =>
    //     A[i-1] - 2*B[i-1] + Q[i] = Q[i] - 2*A[i] + B[i] =>
    // A[i-1] - 2*B[i-1] + 2A[i] - B[i] = 0
    //------------------------------
    // 1st derivative equal in Q[i] =>
    //     Q[i] - B[i-1] = A[i] - Q[i] =>
    // B[i-1] + A[i] = 2*Q[i]
    //------------------------------
    // Variables: A[0] B[0]  A[1] B[1]  ...  A[n-1] B[n-1]
    for (int i = 1; i < n; ++i) {
        int row = 2*i - 1;
        int idx = i*2;
        matr.at(row, idx-2) = 1.;          // A[i-1]
        matr.at(row, idx-1) = (-2.);       // - 2*B[i-1]
        matr.at(row, idx) = 2.;            // + 2*A[i]
        matr.at(row, idx+1) = (-1.);       // - B[i]
        matr.right(row) = R2Point(0., 0.); // = 0

        ++row;

        matr.at(row, idx-1) = 1.;       // B[i-1]
        matr.at(row, idx) = 1.;         // + A[i]
        matr.right(row) = nodes[i]*2.;  // = 2*Q[i]
    }

    // Zero second derivative in first and last nodes
    // A[0] = (Q[0] + B[0])/2
    // B[n-1] = (A[n-1] + Q[n])/2
    //
    // Q[0] - 2*A[0] + B[0] = 0 =>      // First node
    // 2*A[0] - B[0] = Q[0]
    //
    // A[n-1] - 2*B[n-1] + Q[n] = 0 =>  // Last node
    // -A[n-1] + 2*B[n-1] = Q[n]
    //=============================
    // 2*A[0] - B[0] = Q[0]
    int row = 0;
    matr.at(row, 0) = 2.;       // 2*A[0]
    matr.at(row, 1) = (-1.);    // - B[0]
    matr.right(row) = nodes[0]; // = Q[0]

    // -A[n-1] + 2*B[n-1] = Q[n]
    row = 2*n - 1;
    int idx = 2*(n-1);          // Index of A[n-1]
    matr.at(row, idx) = (-1.);  // -A[n-1]
    matr.at(row, idx+1) = 2.;   // + 2*B[n-1]
    matr.right(row) = nodes[n]; // = Q[n]

    std::vector<R2Point> p(2*n);
    if (matr.solve(p)) {
        for (int i = 0; i < n; ++i) {
            push_back(
                BezierCurve(
                    nodes[i],
                    p[2*i],
                    p[2*i+1],
                    nodes[i+1]
                )
            );
        }
    }
}

int BezierContour::defineCornerPoints(  // static method
    const R2Contour& nodes,             // Input: closed polygon
    std::vector<int>& cornerPoints,     // Output: corner points indices
    double angleThreshold /* = PI/2. */ // Return: number of corner points
) {
    int numNodes = int(nodes.size());
    cornerPoints.clear();
    if (numNodes <= 2)
        return 0;

    std::vector<double> angles(numNodes);
    int numNeighbors = 3;
    if (numNodes < 5)
        numNeighbors = 1;
    else if (numNodes < 7)
        numNeighbors = 2;
    for (int i = 0; i < numNodes; ++i) {
        R2Point currentPoint = nodes[i];
        R2Point prevPoint(0., 0.);
        int j = i - numNeighbors;
        while (j < 0)
            j += numNodes;
        int k = 0;
        while (j != i) {
            prevPoint += nodes[j]; ++k;
            ++j;
            if (j >= numNodes)
                j -= numNodes;
        }
        prevPoint *= (1./double(k));

        R2Point nextPoint(0., 0.);
        j = i + numNeighbors;
        while (j >= numNodes)
            j -= numNodes;
        k = 0;
        while (j != i) {
            nextPoint += nodes[j]; ++k;
            --j;
            if (j < 0)
                j += numNodes;
        }
        nextPoint *= (1./double(k));
        double alpha = fabs(
            (currentPoint - prevPoint).angle(
                nextPoint - currentPoint
            )
        );
        angles[i] = alpha;
    }

    int i = 0;
    int iPrev = numNodes - 1;
    int iNext = 1;
    while (i < numNodes) {
        if (
            angles[i] > angleThreshold &&
            angles[i] > angles[iPrev] && angles[i] > angles[iNext]
        ) {
            cornerPoints.push_back(i);
        }
        ++i;
        ++iPrev;
        if (iPrev >= numNodes)
            iPrev = 0;
        ++iNext;
        if (iNext >= numNodes)
            iNext = 0;
    }
    return int(cornerPoints.size());
}

void BezierContour::computeSpline(
    const R2Contour& nodes,         // Input: nodes of interpolation
    std::vector<int>& cornerPoints  // Input: corner points indices
) {
    if (cornerPoints.size() == 0) {
        computeClosedSpline(nodes);
        return;
    }

    int numNodes = int(nodes.size());
    assert(numNodes >= 3);
    resize(numNodes);

    int numCornerPoints = int(cornerPoints.size());
    R2Contour segmentNodes;
    BezierContour splineSegment;
    for (int i = 0; i < numCornerPoints; ++i) {
        int corner0 = cornerPoints[i];
        int corner1;
        if (i < numCornerPoints - 1)
            corner1 = cornerPoints[i+1];
        else
            corner1 = cornerPoints[0];

        // Compute a contour segment (non-closed spline)
        segmentNodes.clear();
        splineSegment.clear();
        int nodeIdx = corner0;
        segmentNodes.push_back(nodes[nodeIdx]);
        ++nodeIdx;
        if (nodeIdx >= numNodes)
            nodeIdx -= numNodes;
        while (true) {
            segmentNodes.push_back(nodes[nodeIdx]);
            if (nodeIdx == corner1)
                break;
            ++nodeIdx;
            if (nodeIdx >= numNodes)
                nodeIdx -= numNodes;
        }
        splineSegment.computeSplineSegment(segmentNodes);

        // Copy a segment to contour
        nodeIdx = corner0;
        for (size_t j = 0; j < splineSegment.size(); ++j) {
            at(nodeIdx) = splineSegment[j];
            ++nodeIdx;
            if (nodeIdx >= numNodes)
                nodeIdx -= numNodes;
        }
    }
}
