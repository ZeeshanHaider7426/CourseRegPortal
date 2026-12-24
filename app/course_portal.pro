QT += widgets
CONFIG += c++17
TARGET = course_portal
DESTDIR = ../gui-build
INCLUDEPATH += common ../module1-249584 ../module2-249625
SOURCES += main.cpp common/data.cpp
HEADERS += module_panel.h ../module1-249584/portal_panel.h \
    ../module2-249625/allocator_panel.h ../module2-249625/checker_panel.h
