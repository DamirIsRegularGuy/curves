#ifndef CYCLIC_MATRIX_H
#define CYCLIC_MATRIX_H

#include <vector>
#include <cassert>

// We consider a special case of cyclic banded matrix
// that initially has only d0+d1 nonzero diagonals:
//     d0 diagonals below that main one, indices (i, i-d0..i-1);
//     the main diagonal, indices (i, i);
//     d1 diagonals above the main, including main, indices (i, i..i+d1-1).
// The cyclic matrix has also d2 nonzero last columns:
//   ( d1 d1 d1        0       d2 d2 | b0      )        d0 = 2
//   ( d0 d1 d1 d1             d2 d2 | b1      )        d1 = 3
//   ( d0 d0 d1 d1 d1          d2 d2 | b2      )        d2 = 2
//   (    d0 d0 d1 d1 d1       d2 d2 |         )
//   (       d0 d0 d1 d1 d1    d2 d2 |         )
//   (          d0 d0 d1 d1 d1 d2 d2 |         )
//   (             d0 d0 d1 d1 d2 d2 |         )
//   (                d0 d0 d1 d2 d2 |         )
//   (                   d0 d0 d2 d2 |         )
//   ( 0                    d0 d2 d2 | b_{n-1} )
//
// The Gauss eliminating with pivoting and reordering needs
// a space for d0 additional diagonal, total (i, i+d0+d1-1).
// So the total space needed (without the right column of free terms):
//     (n - d2)*(2*d0+d1) + d2*n
// For simplicity, we allocate some additional memory:
//     n*(2*d0+d1+d2)

template <class VarsValue> class CyclicExtMatrix {
public:
    int n;              // Matrix size
    int d0;             // Number of digonals below the main diagonal,
                        //        not including the main diagonal
    int d1;             // Number of digonals above the main diagonal,
                        //        including the main diagonal
    int d2;             // Number of right columns
    int numDiags;       // 2*d0 + d1
    int lineSize;       // numDiags + d2;
    std::vector<double> elements;
    std::vector<VarsValue> r; // Free terms column
private:
    CyclicExtMatrix();

public:
    CyclicExtMatrix(int s, int diags0, int diags1, int diags2 = 0):
        n(s),
        d0(diags0),
        d1(diags1),
        d2(diags2),
        numDiags(2*d0 + d1),
        lineSize(numDiags + d2),
        elements(n*lineSize),
        r(n)
    {
        init();
    }

    void init() {
        // Clear a matrix
        for (size_t i = 0; i < elements.size(); ++i)
            elements[i] = 0.;
        for (int i = 0; i < n; ++i)
            r[i] = VarsValue();
    }

    int numElems() const {
        return (n*lineSize);
    }

    void resize(int s, int diags0, int diags1, int diags2 = 0) {
        n = s;
        d0 = diags0;
        d1 = diags1;
        d2 = diags2;
        numDiags = 2*d0 + d1;
        lineSize = numDiags + d2;
        elements.resize(n*lineSize),
        r.resize(n);
        init();
    }

    double& at(int i, int j) {
        assert(0 <= i && i < n);
        assert(0 <= j && j < n);
        assert(
            (i-d0 <= j && j <= i+d0+d1-1) ||
            j >= n - d2
        );

        if (j >= n - d2) {
            return elements[i*lineSize + numDiags + j - (n - d2)];
        } else {
            return elements[i*lineSize + (j-i) + d0];
        }
    }

    double at(int i, int j) const {
        assert(0 <= i && i < n);
        assert(0 <= j && j < n);
        assert(
            (i-d0 <= j && j <= i+d0+d1-1) ||
            j >= n - d2
        );

        if (j >= n - d2) {
            return elements[i*lineSize + numDiags + j - (n - d2)];
        } else {
            return elements[i*lineSize + (j-i) + d0];
        }
    }

    VarsValue& right(int i) {
        assert(0 <= i && i < n);
        return r[i];
    }

    const VarsValue& right(int i) const {
        assert(0 <= i && i < n);
        return r[i];
    }

    bool gauss(); // Returns (det() != 0)

    bool solve(
        std::vector<VarsValue>& p
    );

    void multiply(
        const std::vector<VarsValue>&  p,
        std::vector<VarsValue>&  q
    ) const;

    void print() const;
};

#endif
