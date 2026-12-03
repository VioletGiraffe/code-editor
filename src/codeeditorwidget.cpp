#include "codeeditorwidget.h"


// Submodule includes
#include "compiler/compiler_warnings_control.h"
#include "theme/csyntaxpalette.h"


DISABLE_COMPILER_WARNINGS
#include <hl/syntax_highlighter.h>
#include <hl_factory.h>
#include <qutepart/qutepart.h>
#include <qutepart/theme.h>

#include <QDebug>
#include <QEvent>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QString>
RESTORE_COMPILER_WARNINGS

#include <optional>

// Must set every color Qutepart's defaultFormat() picks by color scheme: a language keeps the formats of the scheme current when it loaded
static Qutepart::Theme qutepartThemeFor(const CSyntaxPalette& p)
{
	const auto style = [](const QColor& text, const QColor& background = {}) {
		QJsonObject properties{ { QStringLiteral("text-color"), text.name() } };
		if (background.isValid())
			properties.insert(QStringLiteral("background-color"), background.name());
		return properties;
	};

	// Styles that share a color seldom meet in one language, or are one category by convention, such as the three number styles.
	// A family's secondary tier holds a sub-category of its primary.
	const QJsonObject textStyles{
		{ QStringLiteral("Normal"), style(p.text) },
		{ QStringLiteral("Operator"), style(p.text) },
		{ QStringLiteral("Keyword"), style(p.keyword.primary) },
		{ QStringLiteral("ControlFlow"), style(p.keyword.secondary) },
		{ QStringLiteral("String"), style(p.string.primary) },
		{ QStringLiteral("Char"), style(p.string.primary) },
		{ QStringLiteral("VerbatimString"), style(p.string.secondary) },
		{ QStringLiteral("SpecialString"), style(p.string.secondary) },
		{ QStringLiteral("DataType"), style(p.type.primary) },
		{ QStringLiteral("BuiltIn"), style(p.type.secondary) },
		{ QStringLiteral("Extension"), style(p.type.secondary) },
		{ QStringLiteral("DecVal"), style(p.number.primary) },
		{ QStringLiteral("BaseN"), style(p.number.primary) },
		{ QStringLiteral("Float"), style(p.number.primary) },
		{ QStringLiteral("Constant"), style(p.number.secondary) },
		{ QStringLiteral("SpecialChar"), style(p.number.secondary) },
		{ QStringLiteral("Function"), style(p.function.primary) },
		{ QStringLiteral("Others"), style(p.function.primary) },
		{ QStringLiteral("Variable"), style(p.function.secondary) },
		{ QStringLiteral("Preprocessor"), style(p.meta.primary) },
		{ QStringLiteral("Import"), style(p.meta.secondary) },
		{ QStringLiteral("Attribute"), style(p.meta.secondary) },
		{ QStringLiteral("Comment"), style(p.comment) },
		{ QStringLiteral("RegionMarker"), style(p.comment, p.regionBackground) },
		{ QStringLiteral("Documentation"), style(p.documentation) },
		{ QStringLiteral("CommentVar"), style(p.commentTag) },
		{ QStringLiteral("Annotation"), style(p.commentTag) },
		{ QStringLiteral("Error"), style(p.error) },
		{ QStringLiteral("Warning"), style(p.error) },
		{ QStringLiteral("Alert"), style(p.error, p.alertBackground) },
		{ QStringLiteral("Information"), style(p.information) },
	};

	Qutepart::Theme theme;
	theme.loadTheme(QJsonDocument{ QJsonObject{ { QStringLiteral("text-styles"), textStyles } } });
	return theme;
}

// One theme for the whole process: Qutepart shares a language's styles between all its highlighters.
// Derived from the application palette, which every editor shares.
// Rebuilt in place when the palette changes: Qutepart reads a theme only within setTheme().
static const Qutepart::Theme& themeForApplicationPalette()
{
	static Qutepart::Theme theme;
	static std::optional<qint64> themePaletteKey;

	const QPalette palette = QGuiApplication::palette();
	if (themePaletteKey != palette.cacheKey())
	{
		theme = qutepartThemeFor(syntaxPaletteFor(palette));
		themePaletteKey = palette.cacheKey();
	}

	return theme;
}

CodeEditorWidget::CodeEditorWidget(QWidget* parent) noexcept :
	CPlainTextEditWithLineNumbers{ parent }
{
	[[maybe_unused]] static const bool qutepartResourcesRegistered = [] {
		DISABLE_COMPILER_WARNINGS
		Q_INIT_RESOURCE(qutepart_syntax_files);
		RESTORE_COMPILER_WARNINGS
		return true;
	}();
}

void CodeEditorWidget::setSourceText(const QString& text, const QString& mimeType, const QString& filePath)
{
	delete _highlighter.data();
	setPlainText(text);

	if (text.size() > maxHighlightedTextLength)
		return;

	// A language's first-line globs match the first line, which is capped for a file that is one huge line
	const QString prefix = text.left(100);
	const QString firstLine = prefix.left(prefix.indexOf(u'\n')).trimmed();
	const QString langId = Qutepart::chooseLanguage(mimeType, {}, filePath, firstLine).id;
	qInfo() << "Language detected:" << langId;

	// Created after the text is set: setTheme() rehighlights the whole document, so the text is highlighted once
	_highlighter = static_cast<Qutepart::SyntaxHighlighter*>(Qutepart::makeHighlighter(document(), langId));
	if (_highlighter)
		_highlighter->setTheme(&themeForApplicationPalette());
}

QString CodeEditorWidget::languageName() const
{
	return _highlighter ? _highlighter->languageName() : QString{};
}

void CodeEditorWidget::changeEvent(QEvent* event)
{
	CPlainTextEditWithLineNumbers::changeEvent(event);

	// A change of the application palette reaches the widget as PaletteChange
	if (event->type() == QEvent::PaletteChange && _highlighter)
		_highlighter->setTheme(&themeForApplicationPalette());
}
