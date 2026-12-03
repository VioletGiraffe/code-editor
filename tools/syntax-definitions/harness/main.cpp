// Highlights every input of KDE's syntax-highlighting test as that test does, so that the output compares byte for byte with KDE's
// reference output; see ../README.md
#include <abstracthighlighter.h>
#include <definition.h>
#include <format.h>
#include <repository.h>
#include <state.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTextStream>

#include <cstdio>

namespace {

// Writes each run as <itemData name>text</itemData name> and ends each line with <br/>, as KDE's TestHighlighter
class ReferenceHighlighter final : public KSyntaxHighlighting::AbstractHighlighter
{
public:
	void highlightFile(QFile& input, QFile& output)
	{
		QTextStream in{ &input };
		_out.setDevice(&output);
		KSyntaxHighlighting::State state;
		while (in.readLineInto(&_currentLine))
		{
			state = highlightLine(_currentLine, state);
			_out << "<br/>\n";
		}
		_out.flush();
	}

protected:
	void applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format) override
	{
		const QString name = format.name().isEmpty() ? QStringLiteral("dsNormal") : format.name();
		_out << '<' << name << '>' << QStringView{ _currentLine }.mid(offset, length) << "</" << name << '>';
	}

private:
	QTextStream _out;
	QString _currentLine;
};

} // namespace

// Arguments: KDE's autotests/input directory, and the directory to write <input>.ref files to
// Prints a line per input: its name and the definition's name, "-" for none
int main(int argc, char* argv[])
{
	QCoreApplication app{ argc, argv };
	const QStringList args = QCoreApplication::arguments();
	if (args.size() != 3)
	{
		std::fprintf(stderr, "Usage: %s <input directory> <output directory>\n", argv[0]);
		return 2;
	}

	const QDir inputDir{ args[1] };
	const QDir outputDir{ args[2] };
	KSyntaxHighlighting::Repository repository;
	// The test-only definitions in input/syntax, as KDE's test adds them
	repository.addCustomSearchPath(inputDir.absolutePath());

	for (const QString& fileName : inputDir.entryList(QDir::Files | QDir::NoSymLinks | QDir::Readable | QDir::Hidden, QDir::Name))
	{
		if (fileName == QLatin1String(".clang-format") || fileName.endsWith(QLatin1String(".syntax")))
			continue;

		auto definition = repository.definitionForFileName(inputDir.filePath(fileName));
		QFile syntaxOverride{ inputDir.filePath(fileName + QStringLiteral(".syntax")) };
		if (syntaxOverride.open(QIODevice::ReadOnly))
		{
			// An empty .syntax file keeps the definition by file name, as in KDE's test
			const QString syntaxName = QString::fromUtf8(syntaxOverride.readAll()).trimmed();
			if (!syntaxName.isEmpty())
				definition = repository.definitionForName(syntaxName);
		}

		std::printf("%s\t%s\n", qPrintable(fileName), definition.isValid() ? qPrintable(definition.name()) : "-");
		if (!definition.isValid())
			continue;

		QFile input{ inputDir.filePath(fileName) };
		QFile output{ outputDir.filePath(fileName + QStringLiteral(".ref")) };
		if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly | QIODevice::Truncate))
		{
			std::fprintf(stderr, "Cannot read %s or write its output\n", qPrintable(fileName));
			return 1;
		}

		ReferenceHighlighter highlighter;
		highlighter.setDefinition(definition);
		highlighter.highlightFile(input, output);
	}
	return 0;
}
