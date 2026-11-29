#include <iostream>
#include <iomanip>
#include <cmath>
#include <vector>
#include "cyclicmatrix.h"

using namespace std;

static const double EPS = 1e-8;

template <class VarsValue> bool CyclicExtMatrix<VarsValue>::gauss() {
    int i = 0;
    while (i < n) {
        double maxelem = fabs(at(i, i));
        int maxidx = i;
        int im = i + d0;
        if (im > n - 1)
            im = n - 1;
        for (int k = i+1; k <= im; ++k) {
            if (fabs(at(k, i)) > maxelem) {
                maxelem = fabs(at(k, i));
                maxidx = k;
            }
        }
        if (maxelem <= EPS) {
            // Zero column: Should NOT come here for non-degenerated matrix.
            return false;       // Zero determinant
        }
        int jm = i + d0 + d1 - 1;
        if (jm > n - d2 - 1)
            jm = n - d2 - 1;
        if (maxidx != i) {
            //... swapRows(i, maxidx);
            for (int j = i; j <= jm; ++j) {
                double tmp = at(i, j);
                at(i, j) = at(maxidx, j);
                at(maxidx, j) = (-tmp);
            }
            for (int j = n - d2; j < n; ++j) {
                double tmp = at(i, j);
                at(i, j) = at(maxidx, j);
                at(maxidx, j) = (-tmp);
            }

            VarsValue tmp = right(i);
            right(i) = right(maxidx);
            right(maxidx) = (-tmp);
        }

        double z = at(i, i);
        assert(fabs(z) > EPS);
        for (int k = i+1; k <= im; ++k) {
            double c = (-at(k, i) / z);
            at(k, i) = 0.;
            for (int j = i+1; j <= jm; ++j) {
                at(k, j) += at(i, j)*c;
            }
            for (int j = n - d2; j < n; ++j) {
                at(k, j) += at(i, j)*c;
            }
            r[k] += r[i] * c;
        }
        ++i;
    }
    return (fabs(at(n-1, n-1)) > EPS);  // Must be true!
}

template <class VarsValue> bool CyclicExtMatrix<VarsValue>::solve(
    std::vector<VarsValue>& p
) {
    // For test
    //... CyclicExtMatrix initialMatrix = *this;

    bool res = gauss();

    //... cout << "gauss:" << endl;
    //... print();

    if (!res)
        return false;

    p.resize(n);

    for (int i = n-1; i >= 0; --i) {
        int jm = i+d0+d1;
        if (jm > n - d2)
            jm = n - d2;
        VarsValue s = r[i];
        for (int j = i+1; j < jm; ++j) {
            s -= p[j]*at(i, j);
        }

        int jr = n - d2;
        if (jr < i + 1)
            jr = i + 1;
        for (int j = jr; j < n; ++j) {
            s -= p[j]*at(i, j);
        }

        p[i] = s * (1./at(i, i));
    }

    // Test
    /*...
    vector<VarsValue> q(n);
    initialMatrix.multiply(p, q);
    cout << "Test of solve: product of matrix and variable column" << endl;
    for (int i = 0; i < n; ++i) {
        printf("%9.3f ", q[i]);
        cout << setw(12) << q[i];
    }
    cout << endl;

    cout << "Must be" << endl;
    for (int i = 0; i < n; ++i) {
        cout << setw(12) << initialMatrix.right(i);
    }
    cout << endl << "----" << endl;
    ...*/

    return true;
}

template <class VarsValue> void CyclicExtMatrix<VarsValue>::multiply(
    const std::vector<VarsValue>&  p,
    std::vector<VarsValue>&  q
) const {
    for (int i = 0; i < n; ++i) {
        q[i] = VarsValue(); // zero
        int jLeft = i - d0;
        if (jLeft < 0)
            jLeft = 0;
        int jRight = i + d0 + d1 - 1;
        if (jRight > n - 1)
            jRight = n - 1;
        for (int j = jLeft; j <= jRight; ++j) {
            q[i] += at(i, j)*p[j];
        }
    }
}

template <class VarsValue> void CyclicExtMatrix<VarsValue>::print() const {
    //... printf("Matrix:\n");
    //... cout << "Matrix:" << endl;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double v = 0.;
            if (
                (i - d0 <= j && j < i + d0 + d1) ||
                j >= n - d2
            )
                v = at(i, j);
            // printf("%9.3f ", v);
            cout << setw(12) << v;
        }
        // printf(" | %9.3f\n", right(i));
        cout << " | " << right(i) << endl;
    }
    // printf("----\n");
    // fflush(stdout);
    cout << "----" << endl << flush;
}

#ifdef CYCLIC_MATRIX_TEST

int main() {
    int d0, d1, d2, n;
    cout << "Test of Cyclic Matrix" << endl;
    cout << "Input n, d0, d1, d2: ";
    cin >> n >> d0 >> d1 >> d2;
    CyclicExtMatrix<double> a(n, d0, d1, d2);
    for (int i = 0; i < n; ++i) {
        cout << "Input " << i << "-th line:" << endl;
        int j0 = i - d0;
        if (j0 < 0)
            j0 = 0;
        int j1 = i + d1;
        if (j1 > n - d2)
            j1 = n - d2;
        for (int j = j0; j < j1; ++j) {
            cin >> a.at(i, j);
        }
        for (int j = n - d2; j < n; ++j) {
            cin >> a.at(i, j);
        }
        // Free term
        cin >> a.right(i);
    }
    cout << "Initial Matrix:" << endl;
    a.print();

    CyclicExtMatrix<double> b = a;
    cout << "Copy of Matrix:" << endl;
    b.print();

    cout << "Echelon Form:" << endl;
    b.gauss();
    b.print();

    b = a;
    vector<double> x(n);
    b.solve(x);

    cout << "Solution of Linear System:" << endl;
    for (int i = 0; i < n; ++i)
        cout << setw(12) << x[i];
    cout << endl;

    return 0;
}

#endif /* CYCLIC_MATRIX_TEST */
