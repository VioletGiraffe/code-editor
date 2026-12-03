// The vendored Qutepart, highlighting as CodeEditorWidget::setSourceText does
#include "engine.h"
#include "qutepart_style_theme.h"

#include <hl/syntax_highlighter.h>
#include <hl_factory.h>
#include <qutepart/qutepart.h>
#include <qutepart/theme.h>

// One for the process, as in CodeEditorWidget: Qutepart shares a language's styles between all its highlighters
static const Qutepart::Theme& processTheme()
{
	static const Qutepart::Theme theme = styleIdentifyingTheme();
	return theme;
}

// Q_INIT_RESOURCE declares a function, so it must not run inside a namespace
static void initializeDefinitionResource()
{
	Q_INIT_RESOURCE(qutepart_syntax_files);
}

void Engine::initialize()
{
	initializeDefinitionResource();
	processTheme();
}

QString Engine::languageFor(const QString& fileName, const QString& firstLine)
{
	return Qutepart::chooseLanguage({}, {}, fileName, firstLine).id;
}

QSyntaxHighlighter* Engine::highlightDocument(QTextDocument& document, const QString& language)
{
	auto* highlighter = static_cast<Qutepart::SyntaxHighlighter*>(Qutepart::makeHighlighter(&document, language));
	if (highlighter)
		highlighter->setTheme(&processTheme()); // highlights the whole document
	return highlighter;
}

const QStringList& Engine::styleNames()
{
	return qutepartStyleNames();
}
