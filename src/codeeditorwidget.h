#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"
#include "widgets/cplaintexteditwithlinenumbers.h"


DISABLE_COMPILER_WARNINGS
#include <QPointer>
#include <QTextBlock>
RESTORE_COMPILER_WARNINGS

#include <utility>

class PaletteSyntaxHighlighter;
class QEvent;
class QKeyEvent;

// A plain text editor with line numbers and syntax highlighting, in colors derived from the application palette.
// While editable:
//   - the cursor's line has a band behind it
//   - Enter keeps the indentation of the line it breaks; Shift+Enter does the same instead of inserting a line separator
//   - Tab and Shift+Tab indent and unindent every line of a selection spanning lines, and Shift+Tab the cursor's line without one
//   - an indentation step is a tab, or spaces up to the next tab stop where more lines of the text start with a space than with a tab
class CodeEditorWidget : public CPlainTextEditWithLineNumbers
{
public:
	// Longer text is shown without highlighting
	static constexpr qsizetype maxHighlightedTextLength = 3'000'000; // 3 MB of C++ = about 0.5 s on a Core i5-12600KF

	explicit CodeEditorWidget(QWidget* parent = nullptr) noexcept;

	// Highlights the text as the language picked from the file name, the MIME type and the first line of the text.
	// Clears the undo history.
	void setSourceText(const QString& text, const QString& mimeType, const QString& filePath);
	// The text exactly, its lines ending with '\n': toPlainText() replaces no-break spaces with spaces
	[[nodiscard]] QString sourceText() const;
	// Empty while the text is not highlighted
	[[nodiscard]] QString languageName() const;

	// A tab stop every `characters` spaces of the current font, kept as the font changes. 4 until set.
	void setTabWidth(int characters);

protected:
	void changeEvent(QEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;

private:
	void updateTabStopDistance();
	// The band is the one full-width extra selection; the others, such as the find bar's highlights, stay
	void updateCurrentLineBand();

	void insertLineBreakKeepingIndentation();
	// The blocks the selection covers, without the one it ends at the start of; the cursor's block without a selection
	[[nodiscard]] std::pair<QTextBlock, QTextBlock> selectedBlocks() const;
	void indentSelectedLines();
	void unindentSelectedLines();
	void insertIndentation();
	// Selects from the start of `first` to the end of `last`
	void selectLines(const QTextBlock& first, const QTextBlock& last);

private:
	// A child of document(): deleting it while the document lives clears every block's formats
	QPointer<PaletteSyntaxHighlighter> _highlighter;
	int _tabWidth = 4;
	bool _indentWithSpaces = false;
};
