#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>

#include <QTextCharFormat>
RESTORE_COMPILER_WARNINGS

#include <array>

// Highlights with a KDE syntax definition in colors derived from the application palette
// A definition's own colors never apply; its bold, italic, underline and strike-out flags do
class PaletteSyntaxHighlighter final : public KSyntaxHighlighting::SyntaxHighlighter
{
public:
	// Highlights the whole document before returning
	PaletteSyntaxHighlighter(QTextDocument* document, const KSyntaxHighlighting::Definition& definition);

	// Re-derives the colors from the application palette and rehighlights
	void applyApplicationPalette();

protected:
	void applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format) override;

private:
	using FormatOfStyle = std::array<QTextCharFormat, KSyntaxHighlighting::Theme::Others + 1>; // by Theme::TextStyle
	[[nodiscard]] static FormatOfStyle formatsForApplicationPalette();

	FormatOfStyle _formatOfStyle;
};
