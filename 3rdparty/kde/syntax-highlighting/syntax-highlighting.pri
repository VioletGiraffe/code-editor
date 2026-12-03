# KDE's syntax-highlighting library with the vendored definitions; see LOCAL_CHANGES.md
# Compiles the library: included by ksyntaxhighlighting.pro and the syntax-definitions harness. Users of the library add $$PWD/shims to INCLUDEPATH.

INCLUDEPATH += $$PWD/src/lib $$PWD/shims

# HAS_SYNTAX_RESOURCE: Repository registers the syntax_data and theme_data resources
# NO_STANDARD_PATHS: definitions come only from the resource
# QT_USE_QSTRINGBUILDER: as KDE's framework build; the sources rely on it, e.g. QChar + QChar
DEFINES += HAS_SYNTAX_RESOURCE NO_STANDARD_PATHS QT_USE_QSTRINGBUILDER

HEADERS += \
	$$PWD/src/lib/abstracthighlighter.h \
	$$PWD/src/lib/definition.h \
	$$PWD/src/lib/foldingregion.h \
	$$PWD/src/lib/format.h \
	$$PWD/src/lib/repository.h \
	$$PWD/src/lib/state.h \
	$$PWD/src/lib/syntaxhighlighter.h \
	$$PWD/src/lib/theme.h \
	$$PWD/src/lib/wildcardmatcher.h \
	$$PWD/shims/ksyntaxhighlighting_export.h \
	$$PWD/shims/ksyntaxhighlighting_logging.h \
	$$PWD/shims/ksyntaxhighlighting_version.h

SOURCES += \
	$$PWD/src/lib/abstracthighlighter.cpp \
	$$PWD/src/lib/context.cpp \
	$$PWD/src/lib/contextswitch.cpp \
	$$PWD/src/lib/definition.cpp \
	$$PWD/src/lib/foldingregion.cpp \
	$$PWD/src/lib/format.cpp \
	$$PWD/src/lib/highlightingdata.cpp \
	$$PWD/src/lib/keywordlist.cpp \
	$$PWD/src/lib/repository.cpp \
	$$PWD/src/lib/rule.cpp \
	$$PWD/src/lib/state.cpp \
	$$PWD/src/lib/syntaxhighlighter.cpp \
	$$PWD/src/lib/theme.cpp \
	$$PWD/src/lib/themedata.cpp \
	$$PWD/src/lib/themepreviewicon.cpp \
	$$PWD/src/lib/wildcardmatcher.cpp \
	$$PWD/src/lib/worddelimiters.cpp \
	$$PWD/shims/ksyntaxhighlighting_logging.cpp

RESOURCES += $$PWD/data/syntax-data.qrc $$PWD/data/themes/theme-data.qrc
