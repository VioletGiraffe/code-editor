# KDE's katehighlightingindexer, compiled from a checkout (KDE_SOURCES) and run by ../definitions.py, see ../README.md
# Without Xerces: the indexer then skips validating the definitions against KDE's schema
TEMPLATE = app
TARGET = katehighlightingindexer
CONFIG += console c++20 warn_off
CONFIG -= app_bundle debug_and_release
QT = core
DESTDIR = $$OUT_PWD

isEmpty(KDE_SOURCES): error("KDE_SOURCES must be set: build with definitions.py")

INCLUDEPATH += $$KDE_SOURCES/src/lib
SOURCES += $$KDE_SOURCES/src/indexer/katehighlightingindexer.cpp $$KDE_SOURCES/src/lib/worddelimiters.cpp

msvc: QMAKE_CXXFLAGS += /utf-8 /permissive-
