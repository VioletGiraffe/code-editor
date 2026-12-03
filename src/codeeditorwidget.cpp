#include "codeeditorwidget.h"


// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <hl/syntax_highlighter.h>
#include <hl_factory.h>
#include <qutepart/qutepart.h>
#include <qutepart/theme.h>

#include <QDebug>
#include <QGuiApplication>
#include <QString>
#include <QStyleHints>
RESTORE_COMPILER_WARNINGS

// One theme per color scheme for the whole process: Qutepart shares a language's styles between all its highlighters
static const Qutepart::Theme& themeFor(Qt::ColorScheme scheme)
{
	const auto loadTheme = [](const QString& path) {
		Qutepart::Theme theme;
		theme.loadTheme(path);
		return theme;
	};

	static const Qutepart::Theme darkTheme = loadTheme(QStringLiteral(":/qutepart/themes/monokai.theme"));
	static const Qutepart::Theme lightTheme = loadTheme(QStringLiteral(":/qutepart/themes/homunculus.theme"));
	return scheme == Qt::ColorScheme::Dark ? darkTheme : lightTheme;
}

CodeEditorWidget::CodeEditorWidget(QWidget* parent) noexcept :
	CPlainTextEditWithLineNumbers{ parent }
{
	[[maybe_unused]] static const bool qutepartResourcesRegistered = [] {
		DISABLE_COMPILER_WARNINGS
		Q_INIT_RESOURCE(qutepart_syntax_files);
		Q_INIT_RESOURCE(qutepart_theme_data);
		RESTORE_COMPILER_WARNINGS
		return true;
	}();

	connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme scheme) {
		if (_highlighter)
			_highlighter->setTheme(&themeFor(scheme));
	});
}

void CodeEditorWidget::setSourceText(const QString& text, const QString& mimeType, const QString& filePath)
{
	delete _highlighter.data();
	setPlainText(text);

	if (text.size() > maxHighlightedTextLength)
		return;

	const QString langId = Qutepart::chooseLanguage(mimeType, {}, filePath, text.left(100)).id;
	qInfo() << "Language detected:" << langId;

	// Created after the text is set: setTheme() rehighlights the whole document, so the text is highlighted once
	_highlighter = static_cast<Qutepart::SyntaxHighlighter*>(Qutepart::makeHighlighter(document(), langId));
	if (_highlighter)
		_highlighter->setTheme(&themeFor(QGuiApplication::styleHints()->colorScheme()));
}

QString CodeEditorWidget::languageName() const
{
	return _highlighter ? _highlighter->languageName() : QString{};
}
