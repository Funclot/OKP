QT += widgets
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = ColorSwitcher
TEMPLATE = app
SOURCES += main.cpp colorwidget.cpp palettebutton.cpp mainwindow.cpp
HEADERS += colorwidget.h palettebutton.h mainwindow.h

contains(CONFIG, demo) {
    QT += testlib
    DEFINES += SHOW_DEMO
    SOURCES += tests/demo.cpp
}

