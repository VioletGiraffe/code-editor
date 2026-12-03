# The syntax fidelity harness: built and run by ../fidelity.py, see ../README.md
TEMPLATE = app
TARGET = syntax_fidelity_harness
CONFIG += console c++20 warn_off
CONFIG -= app_bundle debug_and_release
QT += widgets
DESTDIR = $$OUT_PWD

QUTEPART = $$clean_path($$PWD/../../../3rdparty/diegoiast/qutepart-cpp)
include($$QUTEPART/syntaxhighlighter.pri)

# SYNTAX_SET: a directory written by `fidelity.py stage`, whose definitions replace the vendored ones
!isEmpty(SYNTAX_SET) {
	SOURCES -= $$QUTEPART/src/hl/language_db_generated.cpp
	RESOURCES -= $$QUTEPART/qutepart-syntax-files.qrc
	SOURCES += $$SYNTAX_SET/staged_language_db.cpp
	RESOURCES += $$SYNTAX_SET/qutepart-syntax-files.qrc
}

msvc: QMAKE_CXXFLAGS += /utf-8 /permissive-

INCLUDEPATH += $$PWD/../common
HEADERS += $$PWD/../common/harness_io.h $$PWD/../common/qutepart_style_theme.h
SOURCES += main.cpp
