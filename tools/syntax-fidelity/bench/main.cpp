// Times one highlighting engine on whole files; built once per engine and run by ../fidelity.py bench, see ../README.md
#include "engine.h"
#include "harness_io.h"

#include "utility/performance_cores.hpp"
#include "utility/power_throttling.hpp"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextDocument>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

namespace {

struct Input
{
	QString path;
	QString text;
	QString language;
};

Input readInput(const QString& path)
{
	QFile file{ path };
	if (!file.open(QIODevice::ReadOnly))
	{
		std::fprintf(stderr, "Cannot read %s\n", qPrintable(path));
		std::exit(2);
	}
	QString text = QString::fromUtf8(file.readAll());
	text.replace(QLatin1String("\r\n"), QLatin1String("\n"));

	const QString language = Engine::languageFor(path, firstLineForDetection(text));
	return { path, std::move(text), language };
}

using Clock = std::chrono::steady_clock;

long long nanosecondsSince(Clock::time_point start)
{
	return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
}

// One process per measurement: a language loads once per process
int measureLoad(const QString& path)
{
	const auto initializeStart = Clock::now();
	Engine::initialize();
	const long long initializeTime = nanosecondsSince(initializeStart);

	const Input input = readInput(path);
	QTextDocument document;
	const auto loadStart = Clock::now();
	std::unique_ptr<QSyntaxHighlighter> highlighter{ Engine::highlightDocument(document, input.language) };
	const long long loadTime = nanosecondsSince(loadStart);
	if (!highlighter)
	{
		std::fprintf(stderr, "No highlighter for %s (%s)\n", qPrintable(path), qPrintable(input.language));
		return 1;
	}

	std::printf("LOAD\t%s\t%s\t%lld\t%lld\n", qPrintable(QFileInfo(path).fileName()), qPrintable(input.language), initializeTime, loadTime);
	return 0;
}

// A first untimed pass loads every language and writes the style runs; each timed pass then highlights every file in a new document
int measureHighlighting(int passes, const QString& runsPath, const QStringList& paths)
{
	Engine::initialize();
	std::vector<Input> inputs;
	for (const QString& path : paths)
		inputs.push_back(readInput(path));

	QFile runs{ runsPath };
	if (!runs.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		std::fprintf(stderr, "Cannot write %s\n", qPrintable(runsPath));
		return 2;
	}

	for (int pass = 0; pass <= passes; ++pass)
	{
		for (const Input& input : inputs)
		{
			auto document = std::make_unique<QTextDocument>();
			document->setPlainText(input.text);

			const auto start = Clock::now();
			std::unique_ptr<QSyntaxHighlighter> highlighter{ Engine::highlightDocument(*document, input.language) };
			const long long time = nanosecondsSince(start);
			if (!highlighter)
			{
				std::fprintf(stderr, "No highlighter for %s (%s)\n", qPrintable(input.path), qPrintable(input.language));
				return 1;
			}

			if (pass == 0)
			{
				// The format of the fidelity harness's runs
				QByteArray fileRuns = "FILE\t" + QFileInfo(input.path).fileName().toUtf8() + '\t' + input.language.toUtf8() + '\n';
				fileRuns += styleRunLines(*document, Engine::styleNames());
				runs.write(fileRuns);
			}
			else
				std::printf("HIGHLIGHT\t%d\t%s\t%s\t%lld\t%lld\n", pass, qPrintable(QFileInfo(input.path).fileName()),
					qPrintable(input.language), static_cast<long long>(input.text.size()), time);
		}
	}
	return 0;
}

} // namespace

// Arguments: "load <file>", or "highlight <timed passes> <style runs output> <file>..."
int main(int argc, char* argv[])
{
	disablePowerThrottling();
	const int performanceCores = pinToPerformanceCores();

	QGuiApplication app{ argc, argv };
	const QStringList args = QGuiApplication::arguments();

#ifdef QT_NO_DEBUG
	const char* const build = "release";
#else
	const char* const build = "debug";
#endif
	std::printf("CONDITIONS\t%s\t%d\n", build, performanceCores);

	if (args.size() == 3 && args[1] == QLatin1String("load"))
		return measureLoad(args[2]);
	if (args.size() >= 5 && args[1] == QLatin1String("highlight"))
		return measureHighlighting(args[2].toInt(), args[3], args.mid(4));

	std::fprintf(stderr, "Usage: %s load <file> | highlight <timed passes> <style runs output> <file>...\n", argv[0]);
	return 2;
}
