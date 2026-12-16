QT += widgets network


     CONFIG += c++17 console
     CONFIG -= app_bundle


     TARGET = UdpChat
     TEMPLATE = app


     SOURCES += \
        main.cpp \
        protocol.cpp \
        udpchat.cpp \
        mainwindow.cpp


     HEADERS += \
        protocol.h \
        udpchat.h \
        mainwindow.h
