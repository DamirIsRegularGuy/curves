cmake_minimum_required(VERSION 3.16)
project(BSpline LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(MSVC)
    add_compile_options(/utf-8)   # в исходниках есть кириллица в строках
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

# cyclicmatrix.cpp подключается из cyclicimpl.cpp (явная инстанциация шаблона),
# отдельно его компилировать не нужно.
set(SOURCES
    main.cpp
    mainwindow.cpp mainwindow.h
    drawarea.cpp drawarea.h
    curvemodel.cpp curvemodel.h
    r2geom.cpp r2geom.h pi.h
    gauss.cpp gauss.h
    cyclicimpl.cpp cyclicmatrix.h
    bcontour.cpp bcontour.h
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(BSpline ${SOURCES})
else()
    add_executable(BSpline ${SOURCES})
endif()

target_compile_definitions(BSpline PRIVATE $<$<CONFIG:Release>:NDEBUG>)
target_link_libraries(BSpline PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
