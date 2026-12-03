# The highlighting benchmark, shared by both engines' projects: built and run by ../fidelity.py bench, see ../README.md
TEMPLATE = app
CONFIG += console c++20 warn_off
CONFIG -= app_bundle debug_and_release
QT += gui
DESTDIR = $$OUT_PWD

INCLUDEPATH += $$clean_path($$PWD/../../../../cpp-template-utils) $$PWD/../common
win*: DEFINES += WIN32_LEAN_AND_MEAN NOMINMAX
msvc: QMAKE_CXXFLAGS += /utf-8 /permissive-

HEADERS += $$PWD/engine.h $$PWD/../common/harness_io.h
SOURCES += $$PWD/main.cpp
