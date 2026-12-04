TEMPLATE = lib
CONFIG += staticlib
TARGET = code_editor

QT = core gui widgets

CONFIG -= flat

include(../global.pri)

Release:OUTPUT_DIR=release
Debug:OUTPUT_DIR=debug

DESTDIR = ../bin/$${OUTPUT_DIR}
OBJECTS_DIR = ../build/$${OUTPUT_DIR}/$${TARGET}
MOC_DIR     = ../build/$${OUTPUT_DIR}/$${TARGET}
RCC_DIR     = ../build/$${OUTPUT_DIR}/$${TARGET}

INCLUDEPATH += \
	$$PWD/src \
	$$PWD/3rdparty/kde/syntax-highlighting/shims \
	../qtutils \
	../cpp-template-utils

HEADERS += \
	src/codeeditorwidget.h \
	src/palettesyntaxhighlighter.h \
	src/syntaxdefinitionlookup.h \
	src/textfileeditor.h \
	src/textfileformat.h

SOURCES += \
	src/codeeditorwidget.cpp \
	src/palettesyntaxhighlighter.cpp \
	src/syntaxdefinitionlookup.cpp \
	src/textfileeditor.cpp \
	src/textfileformat.cpp

RESOURCES += resources/code_editor_resources.qrc
