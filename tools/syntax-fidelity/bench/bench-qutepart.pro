# The highlighting benchmark with the vendored Qutepart and its definitions
TARGET = syntax_bench_qutepart
include(bench.pri)
QT += widgets # qutepart.h includes QPlainTextEdit

include($$clean_path($$PWD/../../../3rdparty/diegoiast/qutepart-cpp/syntaxhighlighter.pri))
HEADERS += ../common/qutepart_style_theme.h
SOURCES += engine_qutepart.cpp
