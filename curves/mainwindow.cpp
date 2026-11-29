#include "mainwindow.h"

#include "drawarea.h"

#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>

namespace {
const QVector<QColor> kPalette = {
    QColor("#2563eb"), QColor("#dc2626"), QColor("#16a34a"), QColor("#9333ea"),
    QColor("#ea580c"), QColor("#0891b2"), QColor("#be185d"), QColor("#4d7c0f")};

int kindToIndex(CurveKind k) { return int(k); }
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(tr("Bezier / B-Spline — редактор кривых"));
    area_ = new DrawArea(this);
    setCentralWidget(area_);
    seedDemoCurves();
    buildUi();
    rebuildList();
    refreshUi();

    connect(area_, &DrawArea::modelChanged, this, &MainWindow::refreshUi);
    connect(area_, &DrawArea::activeChanged, this, [this](int i) {
        updating_ = true;
        list_->setCurrentRow(i);
        updating_ = false;
        refreshUi();
    });
    connect(area_, &DrawArea::viewChanged, this, [this](double x0, double x1, double y0, double y1) {
        updating_ = true;
        xminEdit_->setText(QString::number(x0, 'f', 2));
        xmaxEdit_->setText(QString::number(x1, 'f', 2));
        yminEdit_->setText(QString::number(y0, 'f', 2));
        ymaxLabel_->setText(QString::number(y1, 'f', 2));
        updating_ = false;
    });
}

void MainWindow::seedDemoCurves()
{
    Curve spl;
    spl.name = tr("Интерполяционный сплайн");
    spl.kind = CurveKind::Interpolating;
    spl.color = kPalette[0];
    spl.pts = {{-7, 3}, {-5, 5}, {-3, 2.5}, {-1, 5}, {1, 3}};

    Curve bez;
    bez.name = tr("Безье (кубическая)");
    bez.kind = CurveKind::Bezier;
    bez.color = kPalette[1];
    bez.pts = {{2, 1}, {3, 5}, {5.5, 5}, {7, 1}};

    Curve bs;
    bs.name = tr("B-сплайн p=3");
    bs.kind = CurveKind::BSpline;
    bs.degree = 3;
    bs.knotMode = KnotMode::Clamped;
    bs.color = kPalette[2];
    bs.pts = {{-7, -4}, {-5.5, -1}, {-4, -4.5}, {-2, -1}, {0, -4.5}, {2, -1}, {4, -4}, {6, -1.5}};

    area_->curves() << spl << bez << bs;
    area_->touch();
    area_->setActive(2);
}

QCheckBox *MainWindow::makeOption(const QString &text, bool &flag, QWidget *parent)
{
    auto *cb = new QCheckBox(text, parent);
    cb->setChecked(flag);
    connect(cb, &QCheckBox::toggled, this, [this, &flag](bool on) {
        flag = on;
        area_->update();
    });
    return cb;
}

void MainWindow::buildUi()
{
    auto *dock = new QDockWidget(tr("Панель"), this);
    dock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    auto *panel = new QWidget;
    auto *root = new QVBoxLayout(panel);

    // ---- Список кривых -----------------------------------------------------
    auto *gCurves = new QGroupBox(tr("Кривые (двойной клик — переименовать)"));
    auto *lc = new QVBoxLayout(gCurves);
    list_ = new QListWidget;
    list_->setMinimumHeight(110);
    lc->addWidget(list_);
    auto *row = new QHBoxLayout;
    auto *bAdd = new QPushButton(tr("＋ Новая"));
    auto *bDup = new QPushButton(tr("Копия"));
    auto *bDel = new QPushButton(tr("Удалить"));
    row->addWidget(bAdd);
    row->addWidget(bDup);
    row->addWidget(bDel);
    lc->addLayout(row);
    auto *bClear = new QPushButton(tr("Очистить точки активной кривой"));
    lc->addWidget(bClear);
    root->addWidget(gCurves);

    connect(bAdd, &QPushButton::clicked, this, &MainWindow::addCurve);
    connect(bDup, &QPushButton::clicked, this, &MainWindow::duplicateCurve);
    connect(bDel, &QPushButton::clicked, this, &MainWindow::removeCurve);
    connect(bClear, &QPushButton::clicked, this, &MainWindow::clearActive);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int r) {
        if (updating_ || r < 0) return;
        area_->setActive(r);
        refreshUi();
    });
    connect(list_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        if (updating_) return;
        const int r = list_->row(it);
        if (r < 0 || r >= area_->curves().size()) return;
        area_->curves()[r].visible = (it->checkState() == Qt::Checked);
        area_->curves()[r].name = it->text();
        area_->update();
    });

    // ---- Параметры активной кривой ----------------------------------------
    auto *gParams = new QGroupBox(tr("Активная кривая"));
    auto *form = new QFormLayout(gParams);
    kindCombo_ = new QComboBox;
    kindCombo_->addItems({tr("Интерполяционный сплайн"), tr("Кривая Безье"), tr("B-сплайн")});
    degreeSpin_ = new QSpinBox;
    degreeSpin_->setRange(1, 12);
    degreeSpin_->setToolTip(tr("Степень задаётся только для B-сплайна.\n"
                               "У Безье она равна числу точек − 1, у интерполяционного сплайна — 3."));
    elevateBtn_ = new QPushButton(tr("Повысить степень (Безье)"));
    elevateBtn_->setToolTip(tr("Добавляет контрольную точку, форма кривой не меняется."));
    knotModeCombo_ = new QComboBox;
    knotModeCombo_->addItems({tr("Равномерный"), tr("Зажатый (clamped)"), tr("Пользовательский")});
    knotModeCombo_->setToolTip(tr("Узловой вектор есть только у B-сплайна."));
    knotEdit_ = new QLineEdit;
    knotEdit_->setToolTip(tr("В режиме «Пользовательский»: неубывающие числа через запятую,\n"
                             "всего (число точек + степень + 1) значений. Подтверждение — Enter."));
    info_ = new QLabel;
    info_->setWordWrap(true);
    form->addRow(tr("Тип:"), kindCombo_);
    form->addRow(tr("Степень p:"), degreeSpin_);
    form->addRow(elevateBtn_);
    form->addRow(tr("Узлы:"), knotModeCombo_);
    form->addRow(knotEdit_);
    form->addRow(info_);
    root->addWidget(gParams);

    connect(kindCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onKindChanged);
    connect(degreeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::onDegreeChanged);
    connect(knotModeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onKnotModeChanged);
    connect(knotEdit_, &QLineEdit::editingFinished, this, &MainWindow::onKnotsEdited);
    connect(elevateBtn_, &QPushButton::clicked, this, &MainWindow::elevateDegree);

    // ---- Интерполяционный сплайн (элементы исходного проекта) -------------
    interpBox_ = new QGroupBox(tr("Интерполяционный сплайн"));
    auto *li = new QVBoxLayout(interpBox_);
    closedCheck_ = new QCheckBox(tr("Замкнутый контур (≥ 3 узлов)"));
    cornersCheck_ = new QCheckBox(tr("Искать угловые точки"));
    angleLabel_ = new QLabel(tr("Макс. угол, градусы:"));
    maxAngleEdit_ = new QLineEdit;
    handlesCheck_ = new QCheckBox(tr("Показать управляющие точки a_i, b_i"));
    handlesCheck_->setChecked(area_->options().handles);
    auto *ar = new QHBoxLayout;
    ar->addWidget(angleLabel_);
    ar->addWidget(maxAngleEdit_);
    li->addWidget(closedCheck_);
    li->addWidget(cornersCheck_);
    li->addLayout(ar);
    li->addWidget(handlesCheck_);
    root->addWidget(interpBox_);

    connect(closedCheck_, &QCheckBox::toggled, this, &MainWindow::onClosedToggled);
    connect(cornersCheck_, &QCheckBox::toggled, this, &MainWindow::onDetectCornersToggled);
    connect(maxAngleEdit_, &QLineEdit::editingFinished, this, &MainWindow::onMaxAngleEdited);
    connect(handlesCheck_, &QCheckBox::toggled, this, [this](bool on) {
        area_->options().handles = on;
        area_->update();
    });

    // ---- Отображение -------------------------------------------------------
    auto *gView = new QGroupBox(tr("Отображение"));
    auto *lv = new QVBoxLayout(gView);
    ViewOptions &o = area_->options();
    lv->addWidget(makeOption(tr("Сетка и подписи осей"), o.grid, gView));
    lv->addWidget(makeOption(tr("Контрольный многоугольник"), o.polygon, gView));
    lv->addWidget(makeOption(tr("Контрольные точки / узлы"), o.points, gView));
    lv->addWidget(makeOption(tr("Многоугольники и точки всех кривых"), o.allPolygons, gView));
    lv->addWidget(makeOption(tr("«Призрак» кривой при перетаскивании"), o.ghost, gView));
    lv->addWidget(makeOption(tr("Зона влияния точки (B-сплайн)"), o.influence, gView));

    auto *cbTang = makeOption(tr("Касательные"), o.tangents, gView);
    tangSlider_ = new QSlider(Qt::Horizontal);
    tangSlider_->setRange(4, 80);
    tangSlider_->setValue(o.tangentCount);
    tangSlider_->setEnabled(o.tangents);
    lv->addWidget(cbTang);
    lv->addWidget(new QLabel(tr("   Количество касательных")));
    lv->addWidget(tangSlider_);

    auto *cbCurv = makeOption(tr("Кривизна (гребёнка)"), o.curvature, gView);
    curvSlider_ = new QSlider(Qt::Horizontal);
    curvSlider_->setRange(1, 200);
    curvSlider_->setValue(int(o.curvatureScale / 100));
    curvSlider_->setEnabled(o.curvature);
    lv->addWidget(cbCurv);
    lv->addWidget(new QLabel(tr("   Масштаб гребёнки")));
    lv->addWidget(curvSlider_);

    auto *cbParam = makeOption(tr("Точка, касательная и круг кривизны"), o.paramPoint, gView);
    tSlider_ = new QSlider(Qt::Horizontal);
    tSlider_->setRange(0, 1000);
    tSlider_->setValue(int(o.t * 1000));
    tSlider_->setEnabled(o.paramPoint);
    lv->addWidget(cbParam);
    lv->addWidget(new QLabel(tr("   Положение точки на кривой")));
    lv->addWidget(tSlider_);
    root->addWidget(gView);

    connect(cbTang, &QCheckBox::toggled, tangSlider_, &QSlider::setEnabled);
    connect(cbCurv, &QCheckBox::toggled, curvSlider_, &QSlider::setEnabled);
    connect(cbParam, &QCheckBox::toggled, tSlider_, &QSlider::setEnabled);
    connect(tangSlider_, &QSlider::valueChanged, this, [this](int v) {
        area_->options().tangentCount = v; area_->update(); });
    connect(curvSlider_, &QSlider::valueChanged, this, [this](int v) {
        area_->options().curvatureScale = v * 100.0; area_->update(); });
    connect(tSlider_, &QSlider::valueChanged, this, [this](int v) {
        area_->options().t = v / 1000.0; area_->update(); });

    // ---- Система координат (как в исходном проекте) ------------------------
    auto *gCoord = new QGroupBox(tr("Область координат"));
    auto *fc = new QFormLayout(gCoord);
    xminEdit_ = new QLineEdit;
    xmaxEdit_ = new QLineEdit;
    yminEdit_ = new QLineEdit;
    ymaxLabel_ = new QLabel;
    ymaxLabel_->setFrameShape(QFrame::Panel);
    fc->addRow(tr("xmin:"), xminEdit_);
    fc->addRow(tr("xmax:"), xmaxEdit_);
    fc->addRow(tr("ymin:"), yminEdit_);
    fc->addRow(tr("ymax (авто):"), ymaxLabel_);
    auto *bApply = new QPushButton(tr("Применить"));
    auto *bReset = new QPushButton(tr("Сбросить вид"));
    auto *br = new QHBoxLayout;
    br->addWidget(bApply);
    br->addWidget(bReset);
    fc->addRow(br);
    root->addWidget(gCoord);

    connect(bApply, &QPushButton::clicked, this, &MainWindow::applyCoordinates);
    connect(bReset, &QPushButton::clicked, this, &MainWindow::resetView);
    connect(xminEdit_, &QLineEdit::editingFinished, this, &MainWindow::applyCoordinates);
    connect(xmaxEdit_, &QLineEdit::editingFinished, this, &MainWindow::applyCoordinates);
    connect(yminEdit_, &QLineEdit::editingFinished, this, &MainWindow::applyCoordinates);

    // ---- Прочее ------------------------------------------------------------
    auto *bPng = new QPushButton(tr("Экспорт в PNG…"));
    root->addWidget(bPng);
    connect(bPng, &QPushButton::clicked, this, &MainWindow::exportPng);
#ifndef Q_OS_WASM
    auto *bQuit = new QPushButton(tr("Выход"));
    root->addWidget(bQuit);
    connect(bQuit, &QPushButton::clicked, qApp, &QApplication::quit);
#endif
    root->addStretch();

    scroll->setWidget(panel);
    dock->setWidget(scroll);
    dock->setMinimumWidth(340);
    addDockWidget(Qt::RightDockWidgetArea, dock);
}

void MainWindow::rebuildList()
{
    updating_ = true;
    list_->clear();
    for (const Curve &c : area_->curves()) {
        auto *it = new QListWidgetItem(c.name);
        QPixmap pm(14, 14);
        pm.fill(c.color);
        it->setIcon(QIcon(pm));
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEditable);
        it->setCheckState(c.visible ? Qt::Checked : Qt::Unchecked);
        list_->addItem(it);
    }
    list_->setCurrentRow(area_->active());
    updating_ = false;
}

void MainWindow::refreshUi()
{
    Curve *c = area_->activeCurve();
    if (!c) return;
    updating_ = true;

    const bool interp = (c->kind == CurveKind::Interpolating);
    const bool bez = (c->kind == CurveKind::Bezier);
    const bool bsp = (c->kind == CurveKind::BSpline);

    kindCombo_->setCurrentIndex(kindToIndex(c->kind));

    degreeSpin_->setValue(bsp ? c->degree : std::max(1, c->effectiveDegree()));
    degreeSpin_->setEnabled(bsp);
    elevateBtn_->setEnabled(bez && c->pts.size() >= 2);
    knotModeCombo_->setCurrentIndex(int(c->knotMode));
    knotModeCombo_->setEnabled(bsp);

    QStringList ks;
    if (!interp && c->pts.size() >= 2)
        for (double u : c->knots()) ks << QString::number(u, 'g', 4);
    knotEdit_->setText(ks.join(QStringLiteral(", ")));
    knotEdit_->setEnabled(bsp);
    knotEdit_->setReadOnly(!(bsp && c->knotMode == KnotMode::Custom));
    knotEdit_->setStyleSheet(QString());

    interpBox_->setEnabled(interp);
    closedCheck_->setChecked(c->closed);
    cornersCheck_->setChecked(c->detectCorners);
    cornersCheck_->setEnabled(interp && c->closed);
    maxAngleEdit_->setText(QString::number(c->cornerAngleDeg, 'g', 4));
    const bool angleOn = interp && c->closed && c->detectCorners;
    maxAngleEdit_->setEnabled(angleOn);
    angleLabel_->setEnabled(angleOn);

    QString txt = tr("Точек: %1").arg(c->pts.size());
    if (c->isValid())
        txt += tr(", степень: %1, область параметра: [%2, %3]")
                   .arg(c->effectiveDegree())
                   .arg(c->domainMin(), 0, 'g', 4)
                   .arg(c->domainMax(), 0, 'g', 4);
    else
        txt += tr("\nНужно минимум 2 точки.");
    if (bsp && c->isValid() && c->degree > c->effectiveDegree())
        txt += tr("\nСтепень ограничена числом точек (n−1).");
    if (interp && c->closed && c->pts.size() < 3)
        txt += tr("\nДля замкнутого контура нужно ≥ 3 узлов.");
    info_->setText(txt);

    updating_ = false;
}

// ---------------------------- список кривых -------------------------------

void MainWindow::addCurve()
{
    Curve c;
    const int n = area_->curves().size();
    c.name = tr("Кривая %1").arg(n + 1);
    c.kind = CurveKind::BSpline;
    c.degree = 3;
    c.color = kPalette[n % kPalette.size()];
    const double dy = 0.8 * (n % 5);
    c.pts = {{-4, 0.5 + dy}, {-2, 2.5 + dy}, {0, 0.5 + dy}, {2, 2.5 + dy}, {4, 0.5 + dy}};
    c.rebuild();
    area_->curves().append(c);
    area_->setActive(area_->curves().size() - 1);
    rebuildList();
    refreshUi();
}

void MainWindow::duplicateCurve()
{
    Curve *src = area_->activeCurve();
    if (!src) return;
    Curve c = *src;
    c.name += tr(" (копия)");
    c.color = kPalette[area_->curves().size() % kPalette.size()];
    for (QPointF &p : c.pts) p += QPointF(0.5, -0.5);
    c.rebuild();
    area_->curves().append(c);
    area_->setActive(area_->curves().size() - 1);
    rebuildList();
    refreshUi();
}

void MainWindow::removeCurve()
{
    auto &cs = area_->curves();
    if (cs.size() <= 1) { clearActive(); return; }
    cs.removeAt(area_->active());
    area_->setActive(std::min(area_->active(), int(cs.size()) - 1));
    rebuildList();
    refreshUi();
    area_->update();
}

void MainWindow::clearActive()
{
    if (Curve *c = area_->activeCurve()) {
        c->pts.clear();
        c->fixCustomKnots();
        c->rebuild();
        area_->update();
        refreshUi();
    }
}

// ---------------------------- параметры кривой ----------------------------

void MainWindow::onKindChanged(int idx)
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c) return;
    c->kind = CurveKind(idx);
    c->fixCustomKnots();
    c->rebuild();
    area_->update();
    refreshUi();
}

void MainWindow::onDegreeChanged(int v)
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c || c->kind != CurveKind::BSpline) return;
    c->degree = v;
    c->fixCustomKnots();
    area_->update();
    refreshUi();
}

void MainWindow::onKnotModeChanged(int idx)
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c || c->kind != CurveKind::BSpline) return;
    const KnotMode mode = KnotMode(idx);
    if (mode == KnotMode::Custom && c->knotMode != KnotMode::Custom)
        c->customKnots = c->knots();      // стартуем с текущего вектора
    c->knotMode = mode;
    c->fixCustomKnots();
    area_->update();
    refreshUi();
}

void MainWindow::onKnotsEdited()
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c || c->kind != CurveKind::BSpline || c->knotMode != KnotMode::Custom) return;

    QVector<double> U;
    bool ok = true;
    const QStringList parts = knotEdit_->text().split(QRegularExpression("[\\s,;]+"),
                                                      Qt::SkipEmptyParts);
    for (const QString &s : parts) {
        bool good = false;
        U << s.toDouble(&good);
        ok &= good;
    }
    const QVector<double> backup = c->customKnots;
    c->customKnots = U;
    if (!ok || !c->customKnotsValid()) {
        c->customKnots = backup;
        statusBar()->showMessage(
            tr("Некорректный узловой вектор: нужно %1 неубывающих чисел, u[p] < u[n].")
                .arg(c->pts.size() + c->effectiveDegree() + 1), 6000);
        refreshUi();
        knotEdit_->setStyleSheet("border: 1px solid red;");
        return;
    }
    statusBar()->clearMessage();
    area_->update();
    refreshUi();
}

void MainWindow::elevateDegree()
{
    Curve *c = area_->activeCurve();
    if (!c || c->kind != CurveKind::Bezier) return;
    c->elevateBezier();
    c->rebuild();
    area_->update();
    refreshUi();
}

// ---------------------------- интерполяционный сплайн ---------------------

void MainWindow::onClosedToggled(bool on)
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c) return;
    c->closed = on;
    c->rebuild();
    area_->update();
    refreshUi();
}

void MainWindow::onDetectCornersToggled(bool on)
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c) return;
    c->detectCorners = on;
    c->rebuild();
    area_->update();
    refreshUi();
}

void MainWindow::onMaxAngleEdited()
{
    if (updating_) return;
    Curve *c = area_->activeCurve();
    if (!c) return;
    bool ok = false;
    const double alpha = maxAngleEdit_->text().toDouble(&ok);
    if (!ok || alpha <= 0. || alpha >= 180.) {
        statusBar()->showMessage(tr("Угол должен быть в диапазоне (0, 180)."), 5000);
        refreshUi();
        return;
    }
    c->cornerAngleDeg = alpha;
    c->rebuild();
    area_->update();
    refreshUi();
}

// ---------------------------- координаты, экспорт -------------------------

void MainWindow::applyCoordinates()
{
    if (updating_) return;
    bool ok1, ok2, ok3;
    const double x0 = xminEdit_->text().toDouble(&ok1);
    const double x1 = xmaxEdit_->text().toDouble(&ok2);
    const double y0 = yminEdit_->text().toDouble(&ok3);
    if (!(ok1 && ok2 && ok3) || x1 <= x0) {
        statusBar()->showMessage(tr("Некорректные границы области."), 4000);
        return;
    }
    area_->setCoordinates(x0, x1, y0);
}

void MainWindow::resetView()
{
    area_->resetView();
}

void MainWindow::exportPng()
{
#ifdef Q_OS_WASM
    // В браузере файл отдаётся как скачивание
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    area_->grab().save(&buf, "PNG");
    QFileDialog::saveFileContent(bytes, "curves.png");
#else
    const QString path = QFileDialog::getSaveFileName(this, tr("Экспорт"), "curves.png", "PNG (*.png)");
    if (!path.isEmpty())
        area_->grab().save(path, "PNG");
#endif
}
