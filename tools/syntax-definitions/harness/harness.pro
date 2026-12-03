# The syntax definitions harness: built and run by ../definitions.py, see ../README.md
TEMPLATE = app
TARGET = syntax_definitions_harness
CONFIG += console c++20 warn_off
CONFIG -= app_bundle debug_and_release
QT = core gui
DESTDIR = $$OUT_PWD

VENDORED = $$clean_path($$PWD/../../../3rdparty/kde/syntax-highlighting)
include($$VENDORED/syntax-highlighting.pri)

# SYNTAX_SET: a directory written by `definitions.py stage`, whose definitions replace the vendored ones
!isEmpty(SYNTAX_SET) {
	RESOURCES -= $$VENDORED/data/syntax-data.qrc
	RESOURCES += $$SYNTAX_SET/syntax-data.qrc
}

msvc: QMAKE_CXXFLAGS += /utf-8 /permissive-

SOURCES += main.cpp
