QT += widgets concurrent
CONFIG += c++17
TARGET = FileParser
SOURCES += main.cpp
HEADERS += fileparser.h
win32-g++: QMAKE_CXXFLAGS += -finput-charset=UTF-8
