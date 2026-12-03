// Highlights every input file of a directory with Qutepart and writes the style of every character; see ../README.md
#include "harness_io.h"
#include "qutepart_style_theme.h"

#include <hl/syntax_highlighter.h>
#include <hl_factory.h>
#include <qutepart/qutepart.h>
#include <qutepart/theme.h>

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTextDocument>

#include <cstdio>

// One "FILE" line, then one "L" line per text line holding runs of "length:Style"
// A definition that fails to load is marked "unloaded" in the FILE line, and its lines are all Normal: CodeEditorWidget shows such a file as plain text
static QByteArray highlightedRuns(const QString& fileName, const QString& text, const QString& syntaxName, const Qutepart::Theme& theme)
{
	// A .syntax file beside the input names the language, as in KDE's test; otherwise CodeEditorWidget::setSourceText's choice
	// applies, without a MIME type
	const auto lang = syntaxName.isEmpty() ? Qutepart::chooseLanguage({}, {}, fileName, firstLineForDetection(text))
	                                       : Qutepart::chooseLanguage({}, syntaxName, {}, {});
	QByteArray out = "FILE\t" + fileName.toUtf8() + '\t' + (lang.isValid() ? lang.id.toUtf8() : QByteArray{ "-" });
	if (!lang.isValid())
		return out + '\n';

	QTextDocument doc;
	doc.setPlainText(text);
	auto* highlighter = static_cast<Qutepart::SyntaxHighlighter*>(Qutepart::makeHighlighter(&doc, lang.id));
	if (highlighter)
		highlighter->setTheme(&theme); // highlights the whole document
	out += highlighter ? "\n" : "\tunloaded\n";
	out += styleRunLines(doc, qutepartStyleNames());
	delete highlighter;
	return out;
}

// Arguments: input directory, output file (appended to), and optionally the input file to resume after
int main(int argc, char* argv[])
{
	QApplication app{ argc, argv };
	Q_INIT_RESOURCE(qutepart_syntax_files);

	const QStringList args = QApplication::arguments();
	if (args.size() < 3)
	{
		std::fprintf(stderr, "Usage: %s <input directory> <output file> [resume after this input file]\n", argv[0]);
		return 2;
	}

	const QDir inputDir{ args[1] };
	QFile out{ args[2] };
	if (!out.open(QIODevice::Append))
	{
		std::fprintf(stderr, "Cannot open %s\n", args[2].toUtf8().constData());
		return 2;
	}

	const QString resumeAfter = args.value(3);
	bool started = resumeAfter.isEmpty();
	const Qutepart::Theme theme = styleIdentifyingTheme();

	// The inputs of KDE's test: hidden files included, .clang-format left out
	for (const QString& fileName : inputDir.entryList(QDir::Files | QDir::Hidden, QDir::Name))
	{
		if (fileName.endsWith(QLatin1String(".syntax")) || fileName == QLatin1String(".clang-format"))
			continue;
		if (!started)
		{
			started = fileName == resumeAfter;
			continue;
		}

		// The runner restarts the harness after a file that makes no progress, so it must see each file start at once
		std::fprintf(stderr, "BEGIN\t%s\n", fileName.toUtf8().constData());
		std::fflush(stderr);

		QFile input{ inputDir.filePath(fileName) };
		if (!input.open(QIODevice::ReadOnly))
			continue;
		QString text = QString::fromUtf8(input.readAll());
		text.replace(QLatin1String("\r\n"), QLatin1String("\n"));

		QString syntaxName;
		QFile syntaxOverride{ inputDir.filePath(fileName + QStringLiteral(".syntax")) };
		if (syntaxOverride.open(QIODevice::ReadOnly))
			syntaxName = QString::fromUtf8(syntaxOverride.readAll()).trimmed();

		// Written only once the file is done: a stalled file leaves nothing behind
		out.write(highlightedRuns(fileName, text, syntaxName, theme));
		out.flush();
	}
	return 0;
}
