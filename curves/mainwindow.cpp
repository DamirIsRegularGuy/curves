#include "mainwindow.h"
 
#include "canvaswidget.h"
 
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QGroupBox>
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
#include <QFormLayout>
#include <QHBoxLayout>
 
namespace {
const QVector<QColor> kPalette = {
    QColor("#2563eb"), QColor("#dc2626"), QColor("#16a34a"), QColor("#9333ea"),
    QColor("#ea580c"), QColor("#0891b2"), QColor("#be185d"), QColor("#4d7c0f")};
}
 
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(tr("CurveLab — редактор кривых Безье и B-сплайнов"));
    canvas_ = new CanvasWidget(this);
    setCentralWidget(canvas_);
    seedDemoCurves();
    buildUi();
    rebuildList();
    refreshUi();
 
    connect(canvas_, &CanvasWidget::modelChanged, this, &MainWindow::refreshUi);
    connect(canvas_, &CanvasWidget::activeChanged, this, [this](int i) {
        updating_ = true;
        list_->setCurrentRow(i);
        updating_ = false;
        refreshUi();
    });
}
 
void MainWindow::seedDemoCurves()
{
    Curve bez;
    bez.name = tr("Безье (кубическая)");
    bez.type = CurveType::Bezier;
    bez.color = kPalette[0];
    bez.pts = {{100, 450}, {180, 120}, {420, 120}, {520, 450}};
 
    Curve bs;
    bs.name = tr("B-сплайн p=3");
    bs.type = CurveType::BSpline;
    bs.degree = 3;
    bs.knotMode = KnotMode::Clamped;
    bs.color = kPalette[1];
    bs.pts = {{80, 600}, {170, 330}, {290, 570}, {410, 320},
              {530, 560}, {650, 310}, {770, 540}};
 
    canvas_->curves() << bez << bs;
    canvas_->setActive(1);
}
 
QCheckBox *MainWindow::makeOption(const QString &text, bool &flag, QWidget *parent)
{
    auto *cb = new QCheckBox(text, parent);
    cb->setChecked(flag);
    connect(cb, &QCheckBox::toggled, this, [this, &flag](bool on) {
        flag = on;
        canvas_->update();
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
 
    // --- Список кривых ---
    auto *gCurves = new QGroupBox(tr("Кривые (сравнение)"));
    auto *lc = new QVBoxLayout(gCurves);
    list_ = new QListWidget;
    list_->setMinimumHeight(110);
    lc->addWidget(list_);
    auto *row = new QHBoxLayout;
    auto *bAdd = new QPushButton(tr("＋"));
    auto *bDup = new QPushButton(tr("Копия"));
    auto *bDel = new QPushButton(tr("Удалить"));
    row->addWidget(bAdd);
    row->addWidget(bDup);
    row->addWidget(bDel);
    lc->addLayout(row);
    root->addWidget(gCurves);
 
    connect(bAdd, &QPushButton::clicked, this, &MainWindow::addCurve);
    connect(bDup, &QPushButton::clicked, this, &MainWindow::duplicateCurve);
    connect(bDel, &QPushButton::clicked, this, &MainWindow::removeCurve);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int r) {
        if (updating_ || r < 0) return;
        canvas_->setActive(r);
        refreshUi();
    });
    connect(list_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        if (updating_) return;
        const int r = list_->row(it);
        if (r >= 0 && r < canvas_->curves().size()) {
            canvas_->curves()[r].visible = (it->checkState() == Qt::Checked);
            canvas_->update();
        }
    });
 
    // --- Параметры активной кривой ---
    auto *gParams = new QGroupBox(tr("Активная кривая"));
    auto *form = new QFormLayout(gParams);
    typeCombo_ = new QComboBox;
    typeCombo_->addItems({tr("Безье"), tr("B-сплайн")});
    degreeSpin_ = new QSpinBox;
    degreeSpin_->setRange(1, 12);
    elevateBtn_ = new QPushButton(tr("Повысить степень (Безье)"));
    knotModeCombo_ = new QComboBox;
    knotModeCombo_->addItems({tr("Равномерный"), tr("Зажатый (clamped)"), tr("Пользовательский")});
    knotEdit_ = new QLineEdit;
    info_ = new QLabel;
    info_->setWordWrap(true);
    form->addRow(tr("Тип:"), typeCombo_);
    form->addRow(tr("Степень p:"), degreeSpin_);
    form->addRow(elevateBtn_);
    form->addRow(tr("Узлы:"), knotModeCombo_);
    form->addRow(knotEdit_);
    form->addRow(info_);
    root->addWidget(gParams);
 
    connect(typeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onTypeChanged);
    connect(degreeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::onDegreeChanged);
    connect(knotModeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onKnotModeChanged);
    connect(knotEdit_, &QLineEdit::editingFinished, this, &MainWindow::onKnotsEdited);
    connect(elevateBtn_, &QPushButton::clicked, this, &MainWindow::elevateDegree);
 
    // --- Отображение ---
    auto *gView = new QGroupBox(tr("Отображение"));
    auto *lv = new QVBoxLayout(gView);
    ViewOptions &o = canvas_->options();
    lv->addWidget(makeOption(tr("Сетка"), o.grid, gView));
    lv->addWidget(makeOption(tr("Контрольный многоугольник"), o.polygon, gView));
    lv->addWidget(makeOption(tr("Контрольные точки"), o.points, gView));
    lv->addWidget(makeOption(tr("Многоугольники всех кривых"), o.allPolygons, gView));
    lv->addWidget(makeOption(tr("«Призрак» кривой при перетаскивании"), o.ghost, gView));
    lv->addWidget(makeOption(tr("Зона влияния точки (B-сплайн)"), o.influence, gView));
    lv->addWidget(makeOption(tr("Касательные"), o.tangents, gView));
    lv->addWidget(makeOption(tr("Кривизна (гребёнка)"), o.curvature, gView));
    lv->addWidget(makeOption(tr("Точка, касательная, окружность кривизны"), o.paramPoint, gView));
 
    tangSlider_ = new QSlider(Qt::Horizontal);
    tangSlider_->setRange(4, 80);
    tangSlider_->setValue(o.tangentCount);
    curvSlider_ = new QSlider(Qt::Horizontal);
    curvSlider_->setRange(1, 200);
    curvSlider_->setValue(int(o.curvatureScale / 100));
    tSlider_ = new QSlider(Qt::Horizontal);
    tSlider_->setRange(0, 1000);
    tSlider_->setValue(int(o.t * 1000));
    lv->addWidget(new QLabel(tr("Число касательных")));
    lv->addWidget(tangSlider_);
    lv->addWidget(new QLabel(tr("Масштаб кривизны")));
    lv->addWidget(curvSlider_);
    lv->addWidget(new QLabel(tr("Параметр u (по области определения)")));
    lv->addWidget(tSlider_);
    root->addWidget(gView);
 
    connect(tangSlider_, &QSlider::valueChanged, this, [this](int v) {
        canvas_->options().tangentCount = v; canvas_->update(); });
    connect(curvSlider_, &QSlider::valueChanged, this, [this](int v) {
        canvas_->options().curvatureScale = v * 100.0; canvas_->update(); });
    connect(tSlider_, &QSlider::valueChanged, this, [this](int v) {
        canvas_->options().t = v / 1000.0; canvas_->update(); });
 
    // --- Действия ---
    auto *bClear = new QPushButton(tr("Очистить активную кривую"));
    auto *bPng = new QPushButton(tr("Экспорт в PNG…"));
    root->addWidget(bClear);
    root->addWidget(bPng);
    root->addStretch();
    connect(bClear, &QPushButton::clicked, this, &MainWindow::clearActive);
    connect(bPng, &QPushButton::clicked, this, &MainWindow::exportPng);
 
    scroll->setWidget(panel);
    dock->setWidget(scroll);
    dock->setMinimumWidth(320);
    addDockWidget(Qt::RightDockWidgetArea, dock);
}
 
void MainWindow::rebuildList()
{
    updating_ = true;
    list_->clear();
    for (const Curve &c : canvas_->curves()) {
        auto *it = new QListWidgetItem(c.name);
        QPixmap pm(14, 14);
        pm.fill(c.color);
        it->setIcon(QIcon(pm));
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(c.visible ? Qt::Checked : Qt::Unchecked);
        list_->addItem(it);
    }
    list_->setCurrentRow(canvas_->active());
    updating_ = false;
}
 
void MainWindow::refreshUi()
{
    Curve *c = canvas_->activeCurve();
    if (!c) return;
    updating_ = true;
 
    const bool bez = (c->type == CurveType::Bezier);
    typeCombo_->setCurrentIndex(bez ? 0 : 1);
    degreeSpin_->setValue(bez ? std::max(1, c->effectiveDegree()) : c->degree);
    degreeSpin_->setEnabled(!bez);
    elevateBtn_->setEnabled(bez && c->pts.size() >= 2);
    knotModeCombo_->setCurrentIndex(int(c->knotMode));
    knotModeCombo_->setEnabled(!bez);
 
    QStringList ks;
    if (c->isValid())
        for (double u : c->knots()) ks << QString::number(u, 'g', 4);
    knotEdit_->setText(ks.join(QStringLiteral(", ")));
    knotEdit_->setReadOnly(bez || c->knotMode != KnotMode::Custom);
    knotEdit_->setStyleSheet(QString());
 
    QString txt = tr("Точек: %1").arg(c->pts.size());
    if (c->isValid())
        txt += tr(", степень: %1, область: [%2, %3]")
                   .arg(c->effectiveDegree())
                   .arg(c->domainMin(), 0, 'g', 4)
                   .arg(c->domainMax(), 0, 'g', 4);
    else
        txt += tr("\nНужно минимум 2 точки.");
    if (!bez && c->degree > c->effectiveDegree() && c->isValid())
        txt += tr("\nСтепень ограничена числом точек (n−1).");
    info_->setText(txt);
 
    updating_ = false;
}
 
void MainWindow::addCurve()
{
    Curve c;
    const int n = canvas_->curves().size();
    c.name = tr("Кривая %1").arg(n + 1);
    c.type = CurveType::BSpline;
    c.degree = 3;
    c.knotMode = KnotMode::Clamped;
    c.color = kPalette[n % kPalette.size()];
    const double dy = 40.0 * (n % 5);
    c.pts = {{120, 250 + dy}, {250, 150 + dy}, {380, 300 + dy}, {520, 180 + dy}, {640, 260 + dy}};
    canvas_->curves().append(c);
    canvas_->setActive(canvas_->curves().size() - 1);
    rebuildList();
    refreshUi();
}
 
void MainWindow::duplicateCurve()
{
    Curve *src = canvas_->activeCurve();
    if (!src) return;
    Curve c = *src;
    c.name += tr(" (копия)");
    c.color = kPalette[canvas_->curves().size() % kPalette.size()];
    for (QPointF &p : c.pts) p += QPointF(25, 25);
    canvas_->curves().append(c);
    canvas_->setActive(canvas_->curves().size() - 1);
    rebuildList();
    refreshUi();
}
 
void MainWindow::removeCurve()
{
    auto &cs = canvas_->curves();
    if (cs.size() <= 1) { clearActive(); return; }
    cs.removeAt(canvas_->active());
    canvas_->setActive(std::min(canvas_->active(), int(cs.size()) - 1));
    rebuildList();
    refreshUi();
}
 
void MainWindow::clearActive()
{
    if (Curve *c = canvas_->activeCurve()) {
        c->pts.clear();
        c->fixCustomKnots();
        canvas_->update();
        refreshUi();
    }
}
 
void MainWindow::onTypeChanged(int idx)
{
    if (updating_) return;
    Curve *c = canvas_->activeCurve();
    if (!c) return;
    c->type = (idx == 0) ? CurveType::Bezier : CurveType::BSpline;
    c->fixCustomKnots();
    canvas_->update();
    refreshUi();
}
 
void MainWindow::onDegreeChanged(int v)
{
    if (updating_) return;
    Curve *c = canvas_->activeCurve();
    if (!c || c->type == CurveType::Bezier) return;
    c->degree = v;
    c->fixCustomKnots();
    canvas_->update();
    refreshUi();
}
 
void MainWindow::onKnotModeChanged(int idx)
{
    if (updating_) return;
    Curve *c = canvas_->activeCurve();
    if (!c) return;
    const KnotMode newMode = KnotMode(idx);
    if (newMode == KnotMode::Custom && c->knotMode != KnotMode::Custom)
        c->customKnots = c->knots();   // стартуем с текущего вектора
    c->knotMode = newMode;
    c->fixCustomKnots();
    canvas_->update();
    refreshUi();
}
 
void MainWindow::onKnotsEdited()
{
    if (updating_) return;
    Curve *c = canvas_->activeCurve();
    if (!c || c->type == CurveType::Bezier || c->knotMode != KnotMode::Custom) return;
 
    QVector<double> U;
    bool ok = true;
    const QStringList parts = knotEdit_->text().split(QRegularExpression("[\\s,;]+"), Qt::SkipEmptyParts);
    for (const QString &s : parts) {
        bool good = false;
        const double v = QString(s).replace(',', '.').toDouble(&good);
        ok &= good;
        U << v;
    }
    const QVector<double> backup = c->customKnots;
    c->customKnots = U;
    if (!ok || !c->customKnotsValid()) {
        statusBar()->showMessage(
            tr("Некорректный узловой вектор: нужно %1 неубывающих чисел, u[p] < u[n].")
                .arg(c->pts.size() + c->effectiveDegree() + 1), 6000);
        c->customKnots = backup;
        refreshUi();
        knotEdit_->setStyleSheet("border: 1px solid red;");
        return;
    }
    statusBar()->clearMessage();
    canvas_->update();
    refreshUi();
}
 
void MainWindow::elevateDegree()
{
    Curve *c = canvas_->activeCurve();
    if (!c || c->type != CurveType::Bezier) return;
    c->elevateBezier();
    canvas_->update();
    refreshUi();
}
 
void MainWindow::exportPng()
{
#ifdef Q_OS_WASM
    // В браузере файл отдаётся как скачивание
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    canvas_->grab().save(&buf, "PNG");
    QFileDialog::saveFileContent(bytes, "curves.png");
#else
    const QString path = QFileDialog::getSaveFileName(this, tr("Экспорт"), "curves.png", "PNG (*.png)");
    if (!path.isEmpty())
        canvas_->grab().save(path, "PNG");
#endif
}
 
