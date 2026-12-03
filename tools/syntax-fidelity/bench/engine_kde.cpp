// KDE's syntax-highlighting library, painting each default style in a color of its own, as the application would
#include "engine.h"

#include <definition.h>
#include <format.h>
#include <repository.h>
#include <syntaxhighlighter.h>
#include <theme.h>

#include <QColor>
#include <QFileInfo>
#include <QHash>
#include <QMetaEnum>
#include <QTextCharFormat>

#include <memory>
#include <vector>

namespace {

using KSyntaxHighlighting::Theme;

const QStringList& kdeStyleNames()
{
	static const QStringList names = [] {
		const QMetaEnum styles = QMetaEnum::fromType<Theme::TextStyle>();
		QStringList result;
		for (int i = 0; i < styles.keyCount(); ++i)
			result.append(QString::fromLatin1(styles.valueToKey(i)));
		return result;
	}();
	return names;
}

const std::vector<QTextCharFormat>& formatOfStyle()
{
	static const std::vector<QTextCharFormat> formats = [] {
		std::vector<QTextCharFormat> result(static_cast<size_t>(kdeStyleNames().size()));
		for (size_t i = 0; i < result.size(); ++i)
			result[i].setForeground(QColor(0, 0, int(i) + 1));
		return result;
	}();
	return formats;
}

class StyleColoringHighlighter final : public KSyntaxHighlighting::SyntaxHighlighter
{
public:
	using SyntaxHighlighter::SyntaxHighlighter;

protected:
	void applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format) override
	{
		if (length > 0)
			setFormat(offset, length, formatOfStyle()[size_t(format.textStyle())]);
	}
};

std::unique_ptr<KSyntaxHighlighting::Repository> repository;
QHash<QString, KSyntaxHighlighting::Definition> definitionOfFile;

} // namespace

// Q_INIT_RESOURCE declares a function, so it must not run inside a namespace
static void initializeDefinitionResource()
{
	Q_INIT_RESOURCE(kde_syntax_data);
}

void Engine::initialize()
{
	initializeDefinitionResource();
	repository = std::make_unique<KSyntaxHighlighting::Repository>();
	for (const auto& definition : repository->definitions())
		definitionOfFile.insert(QFileInfo(definition.filePath()).fileName(), definition);
	formatOfStyle();
}

QString Engine::languageFor(const QString& fileName, [[maybe_unused]] const QString& firstLine)
{
	const auto definition = repository->definitionForFileName(fileName);
	return definition.isValid() ? QFileInfo(definition.filePath()).fileName() : QString{};
}

QSyntaxHighlighter* Engine::highlightDocument(QTextDocument& document, const QString& language)
{
	const auto definition = definitionOfFile.value(language);
	if (!definition.isValid())
		return nullptr;
	auto* highlighter = new StyleColoringHighlighter(&document);
	highlighter->setDefinition(definition); // highlights the whole document
	return highlighter;
}

const QStringList& Engine::styleNames()
{
	return kdeStyleNames();
}
