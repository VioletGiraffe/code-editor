/*
 * The language database: written into language_db_generated.cpp by code-editor/tools/syntax-fidelity/fidelity.py
 */

#pragma once

#include <QList>
#include <QMap>
#include <QString>

namespace Qutepart {

// A file name pattern of a definition, matched as KDE matches it: "*" any characters, "?" one, anything else itself
struct FileNamePattern {
    QString pattern;
    QString xmlFileName;
    int priority;
};

// Every definition's file name patterns, the definitions in language name order: KDE breaks a priority tie by that order
extern QList<FileNamePattern> fileNamePatterns;

extern QMap<QString, QString> languageNameToXmlFileName;
extern QMap<QString, QString> mimeTypeToXmlFileName;
extern QMap<QString, QString> firstLineToXmlFileName; // Qutepart's own firstLineGlobs
extern QMap<QString, QString> xmlFileNameToIndenter;

} // namespace Qutepart
