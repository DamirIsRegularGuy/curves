cmake_minimum_required(VERSION 3.16)
project(CurveLab LANGUAGES CXX)
 
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
 
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
 
set(SOURCES
    main.cpp
    curves.h curves.cpp
    canvaswidget.h canvaswidget.cpp
    mainwindow.h mainwindow.cpp
)
 
if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(CurveLab ${SOURCES})
else()
    add_executable(CurveLab ${SOURCES})
endif()
 
target_link_libraries(CurveLab PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
 
