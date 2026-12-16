QT += widgets
CONFIG += c++17 console
TARGET = PlatformDemo
SOURCES += main.cpp platformservices.cpp
HEADERS += platformservices.h
RESOURCES += resources.qrc
linux {
    QT += dbus
    DEFINES += USE_DBUS_NOTIFICATIONS
}
