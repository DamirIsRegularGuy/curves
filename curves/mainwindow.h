#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class DrawArea;
class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    // Кривые
    void addCurve();
    void duplicateCurve();
    void removeCurve();
    void clearActive();

    // Параметры активной кривой
    void onKindChanged(int idx);
    void onDegreeChanged(int v);
    void onKnotModeChanged(int idx);
    void onKnotsEdited();
    void elevateDegree();

    // Интерполяционный сплайн (из исходного проекта)
    void onClosedToggled(bool on);
    void onDetectCornersToggled(bool on);
    void onMaxAngleEdited();

    // Система координат
    void applyCoordinates();
    void resetView();

    void exportPng();
    void refreshUi();                    // синхронизировать панель с активной кривой

private:
    void buildUi();
    void rebuildList();
    void seedDemoCurves();
    QCheckBox *makeOption(const QString &text, bool &flag, QWidget *parent);

    DrawArea *area_ = nullptr;

    QListWidget *list_ = nullptr;
    QComboBox *kindCombo_ = nullptr;
    QSpinBox *degreeSpin_ = nullptr;
    QPushButton *elevateBtn_ = nullptr;
    QComboBox *knotModeCombo_ = nullptr;
    QLineEdit *knotEdit_ = nullptr;
    QLabel *info_ = nullptr;

    QGroupBox *interpBox_ = nullptr;
    QCheckBox *closedCheck_ = nullptr;
    QCheckBox *cornersCheck_ = nullptr;
    QLabel *angleLabel_ = nullptr;
    QLineEdit *maxAngleEdit_ = nullptr;
    QCheckBox *handlesCheck_ = nullptr;

    QSlider *tangSlider_ = nullptr;
    QSlider *curvSlider_ = nullptr;
    QSlider *tSlider_ = nullptr;

    QLineEdit *xminEdit_ = nullptr;
    QLineEdit *xmaxEdit_ = nullptr;
    QLineEdit *yminEdit_ = nullptr;
    QLabel *ymaxLabel_ = nullptr;

    bool updating_ = false;
};

#endif // MAINWINDOW_H
