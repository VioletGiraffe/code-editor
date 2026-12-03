// One highlighting engine of the benchmark: engine_qutepart.cpp or engine_kde.cpp; see ../README.md
#pragma once

#include <QString>
#include <QStringList>

class QSyntaxHighlighter;
class QTextDocument;

namespace Engine {

// The engine's one-time setup, before any language loads
void initialize();

// The definition file of the language chosen for a file; empty if none
QString languageFor(const QString& fileName, const QString& firstLine);

// Returns a highlighter of the language that has highlighted the whole document
QSyntaxHighlighter* highlightDocument(QTextDocument& document, const QString& language);

// Style names by index: the highlighter paints style i in QColor(0, 0, i + 1)
const QStringList& styleNames();

} // namespace Engine
