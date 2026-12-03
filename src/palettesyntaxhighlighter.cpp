#include "palettesyntaxhighlighter.h"


// Submodule includes
#include "theme/csyntaxpalette.h"


DISABLE_COMPILER_WARNINGS
#include <KSyntaxHighlighting/Format>

#include <QFont>
#include <QGuiApplication>
#include <QPalette>
RESTORE_COMPILER_WARNINGS

#include <initializer_list>

using KSyntaxHighlighting::Theme;

PaletteSyntaxHighlighter::PaletteSyntaxHighlighter(QTextDocument* document, const KSyntaxHighlighting::Definition& definition) :
	SyntaxHighlighter{ document },
	_formatOfStyle{ formatsForApplicationPalette() }
{
	setDefinition(definition); // highlights the whole document
}

void PaletteSyntaxHighlighter::applyApplicationPalette()
{
	_formatOfStyle = formatsForApplicationPalette();
	rehighlight();
}

void PaletteSyntaxHighlighter::applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format)
{
	QTextCharFormat charFormat = _formatOfStyle[format.textStyle()];

	// The default Theme overrides nothing: with an override, each flag reads the definition's value
	static const Theme noTheme;
	if (format.hasBoldOverride())
		charFormat.setFontWeight(format.isBold(noTheme) ? QFont::Bold : QFont::Normal);
	if (format.hasItalicOverride())
		charFormat.setFontItalic(format.isItalic(noTheme));
	if (format.hasUnderlineOverride())
		charFormat.setFontUnderline(format.isUnderline(noTheme));
	if (format.hasStrikeThroughOverride())
		charFormat.setFontStrikeOut(format.isStrikeThrough(noTheme));

	setFormat(offset, length, charFormat);
}

PaletteSyntaxHighlighter::FormatOfStyle PaletteSyntaxHighlighter::formatsForApplicationPalette()
{
	const CSyntaxPalette p = syntaxPaletteFor(QGuiApplication::palette());
	const auto style = [](const QColor& text, const QColor& background = {}) {
		QTextCharFormat format;
		format.setForeground(text);
		if (background.isValid())
			format.setBackground(background);
		return format;
	};

	// Styles that share a color seldom meet in one language, or are one category by convention, such as the three number styles.
	// A family's secondary tier holds a sub-category of its primary.
	FormatOfStyle formats;
	formats[Theme::Normal] = style(p.text);
	formats[Theme::Operator] = style(p.text);
	formats[Theme::Keyword] = style(p.keyword.primary);
	formats[Theme::ControlFlow] = style(p.keyword.secondary);
	formats[Theme::String] = style(p.string.primary);
	formats[Theme::Char] = style(p.string.primary);
	formats[Theme::VerbatimString] = style(p.string.secondary);
	formats[Theme::SpecialString] = style(p.string.secondary);
	formats[Theme::DataType] = style(p.type.primary);
	formats[Theme::BuiltIn] = style(p.type.secondary);
	formats[Theme::Extension] = style(p.type.secondary);
	formats[Theme::DecVal] = style(p.number.primary);
	formats[Theme::BaseN] = style(p.number.primary);
	formats[Theme::Float] = style(p.number.primary);
	formats[Theme::Constant] = style(p.number.secondary);
	formats[Theme::SpecialChar] = style(p.number.secondary);
	formats[Theme::Function] = style(p.function.primary);
	formats[Theme::Others] = style(p.function.primary);
	formats[Theme::Variable] = style(p.function.secondary);
	formats[Theme::Preprocessor] = style(p.meta.primary);
	formats[Theme::Import] = style(p.meta.secondary);
	formats[Theme::Attribute] = style(p.meta.secondary);
	formats[Theme::Comment] = style(p.comment);
	formats[Theme::RegionMarker] = style(p.comment, p.regionBackground);
	formats[Theme::Documentation] = style(p.documentation);
	formats[Theme::CommentVar] = style(p.commentTag);
	formats[Theme::Annotation] = style(p.commentTag);
	formats[Theme::Error] = style(p.error);
	formats[Theme::Warning] = style(p.error);
	formats[Theme::Alert] = style(p.error, p.alertBackground);
	formats[Theme::Information] = style(p.information);

	for (const auto boldStyle : { Theme::Keyword, Theme::ControlFlow, Theme::BuiltIn, Theme::Extension, Theme::Constant, Theme::Alert })
		formats[boldStyle].setFontWeight(QFont::Bold);
	formats[Theme::Error].setFontUnderline(true);

	return formats;
}
