#pragma once

#include <QMainWindow>

class CanvasWidget;
class QCheckBox;
class QComboBox;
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
    void addCurve();
    void removeCurve();
    void duplicateCurve();
    void clearActive();
    void exportPng();

    void onTypeChanged(int idx);
    void onDegreeChanged(int v);
    void onKnotModeChanged(int idx);
    void onKnotsEdited();
    void elevateDegree();

    void refreshUi();

private:
    void buildUi();
    void rebuildList();
    void seedDemoCurves();
    QCheckBox *makeOption(const QString &text, bool &flag, QWidget *parent);

    CanvasWidget *canvas_ = nullptr;
    QListWidget *list_ = nullptr;
    QComboBox *typeCombo_ = nullptr;
    QSpinBox *degreeSpin_ = nullptr;
    QPushButton *elevateBtn_ = nullptr;
    QComboBox *knotModeCombo_ = nullptr;
    QLineEdit *knotEdit_ = nullptr;
    QLabel *info_ = nullptr;
    QSlider *curvSlider_ = nullptr;
    QSlider *tangSlider_ = nullptr;
    QSlider *tSlider_ = nullptr;
    bool updating_ = false;
};
