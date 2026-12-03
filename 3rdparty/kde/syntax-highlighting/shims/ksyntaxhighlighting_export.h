// Stands in for the export header KDE's CMake build generates: the library is linked statically
#pragma once

#define KSYNTAXHIGHLIGHTING_EXPORT
#define KSYNTAXHIGHLIGHTING_NO_EXPORT
// Deprecated API is left out
#define KSYNTAXHIGHLIGHTING_ENABLE_DEPRECATED_SINCE(major, minor) 0
