# The highlighting benchmark with KDE's syntax-highlighting library, compiled from a checkout, and the vendored definitions
# KDE_SOURCES: the checkout. KDE_DATA: the directory where `fidelity.py bench` writes the definition index, the qrc and the version header.
TARGET = syntax_bench_kde
include(bench.pri)

isEmpty(KDE_SOURCES)|isEmpty(KDE_DATA): error("KDE_SOURCES and KDE_DATA must be set: build with fidelity.py bench")
KSH = $$KDE_SOURCES/src/lib

INCLUDEPATH += $$KSH $$PWD/kde $$KDE_DATA
# Definitions come only from the resource, which Engine::initialize() registers
DEFINES += NO_STANDARD_PATHS
# As KDE's framework build (ECM's KDEFrameworkCompilerSettings): the sources rely on it, e.g. QChar + QChar
DEFINES += QT_USE_QSTRINGBUILDER

# The library without its HTML and ANSI exporters and the definition downloader, which needs Qt Network
HEADERS += \
	$$KSH/definition.h \
	$$KSH/repository.h \
	$$KSH/syntaxhighlighter.h \
	$$KSH/theme.h

SOURCES += \
	$$KSH/abstracthighlighter.cpp \
	$$KSH/context.cpp \
	$$KSH/contextswitch.cpp \
	$$KSH/definition.cpp \
	$$KSH/foldingregion.cpp \
	$$KSH/format.cpp \
	$$KSH/highlightingdata.cpp \
	$$KSH/keywordlist.cpp \
	$$KSH/repository.cpp \
	$$KSH/rule.cpp \
	$$KSH/state.cpp \
	$$KSH/syntaxhighlighter.cpp \
	$$KSH/theme.cpp \
	$$KSH/themedata.cpp \
	$$KSH/themepreviewicon.cpp \
	$$KSH/wildcardmatcher.cpp \
	$$KSH/worddelimiters.cpp \
	kde/ksyntaxhighlighting_logging.cpp \
	engine_kde.cpp

# The repository's constructor always registers the theme resource
RESOURCES += $$KDE_DATA/kde-syntax-data.qrc $$KDE_SOURCES/data/themes/theme-data.qrc
