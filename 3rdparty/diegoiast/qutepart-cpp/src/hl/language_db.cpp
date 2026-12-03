/*
 * Copyright (C) 2018-2023 Andrei Kopats
 * Copyright (C) 2023-...  Diego Iastrubni <diegoiast@gmail.com>
 * SPDX-License-Identifier: MIT
 */

#include <QDebug>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QString>
#include <QStringView>

#include <utility>

#include "language_db.h"
#include "qutepart.h"

namespace Qutepart {

namespace {
// A port of KDE's WildcardMatcher: compares from the right, from the given positions
bool wildcardMatch(QStringView candidate, QStringView wildcard, qsizetype candidatePos, qsizetype wildcardPos) {
    for (; wildcardPos >= 0; wildcardPos--) {
        const QChar ch = wildcard.at(wildcardPos);
        if (ch == u'*') {
            if (candidatePos == -1) {
                continue;
            }
            if (wildcardPos == 0) {
                return true;
            }
            for (qsizetype j = -1; j <= candidatePos; j++) {
                if (wildcardMatch(candidate, wildcard, j, wildcardPos - 1)) {
                    return true;
                }
            }
            return false;
        }
        if (candidatePos == -1 || (ch != u'?' && candidate.at(candidatePos) != ch)) {
            return false;
        }
        candidatePos--;
    }
    return candidatePos == -1;
}

// As KDE chooses: the highest priority among the definitions with a matching pattern; the first of them on a tie
QString searchFileNamePatterns(const QString &fileName) {
    const FileNamePattern *best = nullptr;
    for (const FileNamePattern &pattern : std::as_const(fileNamePatterns)) {
        if ((!best || pattern.priority > best->priority) &&
            wildcardMatch(fileName, pattern.pattern, fileName.size() - 1, pattern.pattern.size() - 1)) {
            best = &pattern;
        }
    }
    return best ? best->xmlFileName : QString();
}

// The first glob in key order matching the line, ignoring case; "*" also matches "/"
QString searchFirstLineGlobs(const QString &firstLine) {
    for (auto it = firstLineToXmlFileName.cbegin(); it != firstLineToXmlFileName.cend(); ++it) {
        const QString wildcardExp = QRegularExpression::wildcardToRegularExpression(
            it.key(), QRegularExpression::NonPathWildcardConversion);
        const QRegularExpression re(QRegularExpression::anchoredPattern(wildcardExp),
                                    QRegularExpression::CaseInsensitiveOption);
        if (re.match(firstLine).hasMatch()) {
            return it.value();
        }
    }
    return QString();
}
} // namespace

QString chooseLanguageXmlFileName(const QString &mimeType, const QString &languageName,
                                  const QString &sourceFilePath, const QString &firstLine) {
    if (!languageName.isNull()) {
        if (languageNameToXmlFileName.contains(languageName)) {
            return languageNameToXmlFileName[languageName];
        }
    }

    if (!sourceFilePath.isNull()) {
        QString fileName = QFileInfo(sourceFilePath).fileName();
        QString xmlName = searchFileNamePatterns(fileName);
        if (!xmlName.isNull()) {
            return xmlName;
        }
    }

    if (!mimeType.isNull()) {
        if (mimeTypeToXmlFileName.contains(mimeType)) {
            return mimeTypeToXmlFileName[mimeType];
        }
    }

    if (!firstLine.isNull()) {
        QString xmlName = searchFirstLineGlobs(firstLine);
        if (!xmlName.isNull()) {
            return xmlName;
        }
    }

    return QString();
}

IndentAlg convertIndenter(const QString &stringVal) {
    if (stringVal == "none") {
        return INDENT_ALG_NONE;
    } else if (stringVal == "normal") {
        return INDENT_ALG_NORMAL;
    } else if (stringVal == "cstyle") {
        return INDENT_ALG_CSTYLE;
    } else if (stringVal == "lisp") {
        return INDENT_ALG_LISP;
    } else if (stringVal == "scheme") {
        return INDENT_ALG_SCHEME;
    } else if (stringVal == "xml") {
        return INDENT_ALG_XML;
    } else if (stringVal == "python") {
        return INDENT_ALG_PYTHON;
    } else if (stringVal == "ruby") {
        return INDENT_ALG_RUBY;
    } else if (stringVal == "markdown") {
        return INDENT_ALG_MARKDOWN;
    } else if (stringVal.isNull()) {
        return INDENT_ALG_NORMAL; // default
    } else {
        //qWarning() << "Wrong indent algorithm value in the DB" << stringVal;
        return INDENT_ALG_NORMAL; // default
    }
}

/* Choose language XML file name by available parameters
 * First parameters have higher priority
 */
LangInfo chooseLanguage(const QString &mimeType, const QString &languageName,
                        const QString &sourceFilePath, const QString &firstLine) {
    QString xmlName = chooseLanguageXmlFileName(mimeType, languageName, sourceFilePath, firstLine);

    if (xmlName.isNull()) {
        return LangInfo();
    } else {
        QList<QString> langNames = languageNameToXmlFileName.keys(xmlName);
        IndentAlg indentAlg = convertIndenter(xmlFileNameToIndenter[xmlName]);
        return LangInfo(xmlName, langNames, indentAlg);
    }
}

} // namespace Qutepart
