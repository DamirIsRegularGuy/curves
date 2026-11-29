QT       += core gui
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = BSpline
TEMPLATE = app
CONFIG += c++17

SOURCES += main.cpp \
        mainwindow.cpp drawarea.cpp curvemodel.cpp \
        r2geom.cpp gauss.cpp \
        cyclicmatrix.cpp cyclicimpl.cpp \
        bcontour.cpp

HEADERS  += mainwindow.h drawarea.h curvemodel.h r2geom.h pi.h gauss.h \
        cyclicmatrix.h bcontour.h

CONFIG(release, debug|release): DEFINES += NDEBUG
