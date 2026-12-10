QT += widgets
CONFIG += c++17
CONFIG -= app_bundle
win32: CONFIG += console
win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

TEMPLATE = app
TARGET = ObjectTreeDemo
SOURCES += main.cpp mainwindow.cpp
HEADERS += mainwindow.h widgets.h

