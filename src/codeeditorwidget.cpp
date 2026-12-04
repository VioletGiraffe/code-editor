#include "codeeditorwidget.h"
#include "palettesyntaxhighlighter.h"
#include "syntaxdefinitionlookup.h"


// Submodule includes
#include "compiler/compiler_warnings_control.h"
#include "theme/colorutils.h"


DISABLE_COMPILER_WARNINGS
#include <QEvent>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QList>
#include <QPalette>
#include <QString>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFormat>
RESTORE_COMPILER_WARNINGS

// The current line band's share of the text color, over the background
static constexpr float CurrentLineBandTint = 0.06f;

// More lines start with a space than with a tab
static bool indentsWithSpaces(QStringView text)
{
	qsizetype spaces = 0, tabs = 0;
	bool atLineStart = true;
	for (const QChar c : text)
	{
		if (atLineStart)
		{
			if (c == u' ')
				++spaces;
			else if (c == u'\t')
				++tabs;
		}
		atLineStart = c == u'\n';
	}
	return spaces > tabs;
}

// The whitespace a line starts with
static QStringView leadingWhitespace(QStringView line)
{
	qsizetype length = 0;
	while (length < line.size() && (line[length] == u' ' || line[length] == u'\t'))
		++length;
	return line.first(length);
}

CodeEditorWidget::CodeEditorWidget(QWidget* parent) noexcept :
	CPlainTextEditWithLineNumbers{ parent }
{
	updateTabStopDistance();
	connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditorWidget::updateCurrentLineBand);
	updateCurrentLineBand();
}

void CodeEditorWidget::setSourceText(const QString& text, const QString& mimeType, const QString& filePath)
{
	delete _highlighter.data();
	setPlainText(text);
	_indentWithSpaces = indentsWithSpaces(text);

	if (text.size() > maxHighlightedTextLength)
		return;

	const KSyntaxHighlighting::Definition definition = syntaxDefinitionFor(filePath, mimeType, text);
	if (!definition.isValid())
		return;

	// Created after the text is set: the constructor highlights the whole document, so the text is highlighted once
	_highlighter = new PaletteSyntaxHighlighter(document(), definition);
}

QString CodeEditorWidget::sourceText() const
{
	// Raw text separates the blocks with U+2029
	QString text = document()->toRawText();
	text.replace(QChar::ParagraphSeparator, u'\n');
	return text;
}

QString CodeEditorWidget::languageName() const
{
	return _highlighter ? _highlighter->definition().name() : QString{};
}

void CodeEditorWidget::setTabWidth(int characters)
{
	_tabWidth = characters;
	updateTabStopDistance();
}

void CodeEditorWidget::updateTabStopDistance()
{
	// Unrounded: rounded space widths drift off the spaces they stand for by up to a pixel each
	setTabStopDistance(_tabWidth * QFontMetricsF{ font() }.horizontalAdvance(QLatin1Char{ ' ' }));
}

void CodeEditorWidget::changeEvent(QEvent* event)
{
	CPlainTextEditWithLineNumbers::changeEvent(event);

	// A change of the application palette reaches the widget as PaletteChange
	if (event->type() == QEvent::PaletteChange)
	{
		if (_highlighter)
			_highlighter->applyApplicationPalette();
		updateCurrentLineBand();
	}
	else if (event->type() == QEvent::FontChange)
		updateTabStopDistance();
	else if (event->type() == QEvent::ReadOnlyChange)
		updateCurrentLineBand();
}

void CodeEditorWidget::updateCurrentLineBand()
{
	QList<QTextEdit::ExtraSelection> selections = extraSelections();
	selections.removeIf([](const QTextEdit::ExtraSelection& selection) { return selection.format.boolProperty(QTextFormat::FullWidthSelection); });

	if (!isReadOnly())
	{
		QTextEdit::ExtraSelection band;
		band.format.setBackground(ColorUtils::mix(palette().color(QPalette::Base), palette().color(QPalette::Text), CurrentLineBandTint));
		band.format.setProperty(QTextFormat::FullWidthSelection, true);
		band.cursor = textCursor();
		band.cursor.clearSelection();
		// First: a find highlight on the line paints over it
		selections.prepend(band);
	}
	setExtraSelections(selections);
}

void CodeEditorWidget::keyPressEvent(QKeyEvent* event)
{
	if (isReadOnly())
	{
		CPlainTextEditWithLineNumbers::keyPressEvent(event);
		return;
	}

	const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
	const int key = event->key();
	if ((key == Qt::Key_Return || key == Qt::Key_Enter) && (modifiers == Qt::NoModifier || modifiers == Qt::ShiftModifier))
	{
		// Shift+Enter too: QPlainTextEdit inserts U+2028 for it, a line break no file format reads back as one
		insertLineBreakKeepingIndentation();
		return;
	}

	if (key == Qt::Key_Tab && modifiers == Qt::NoModifier)
	{
		// A selection that ends at the start of a line indents the lines before it: it holds their line breaks
		const QTextCursor cursor = textCursor();
		if (document()->findBlock(cursor.selectionStart()) != document()->findBlock(cursor.selectionEnd()))
			indentSelectedLines();
		else
			insertIndentation();
		return;
	}

	// Shift+Tab arrives as Backtab
	if (key == Qt::Key_Backtab && (modifiers == Qt::ShiftModifier || modifiers == Qt::NoModifier))
	{
		unindentSelectedLines();
		return;
	}

	CPlainTextEditWithLineNumbers::keyPressEvent(event);
}

void CodeEditorWidget::insertLineBreakKeepingIndentation()
{
	QTextCursor cursor = textCursor();
	QTextCursor start = cursor;
	start.setPosition(cursor.selectionStart());
	// Only the whitespace before the cursor: a break inside the indentation moves the rest of it to the new line
	const QString line = start.block().text();
	const QString indentation = leadingWhitespace(QStringView{ line }.first(start.positionInBlock())).toString();

	cursor.insertText(u'\n' + indentation);
	setTextCursor(cursor);
	ensureCursorVisible();
}

std::pair<QTextBlock, QTextBlock> CodeEditorWidget::selectedBlocks() const
{
	const QTextCursor cursor = textCursor();
	const QTextDocument& doc = *document();
	const QTextBlock first = doc.findBlock(cursor.selectionStart());
	QTextBlock last = doc.findBlock(cursor.selectionEnd());
	if (last != first && cursor.selectionEnd() == last.position())
		last = last.previous();
	return { first, last };
}

void CodeEditorWidget::indentSelectedLines()
{
	const auto [first, last] = selectedBlocks();
	const QString step = _indentWithSpaces ? QString{ _tabWidth, u' ' } : QStringLiteral("\t");

	QTextCursor cursor{ document() };
	cursor.beginEditBlock();
	for (QTextBlock block = first;; block = block.next())
	{
		if (!block.text().isEmpty())
		{
			cursor.setPosition(block.position());
			cursor.insertText(step);
		}
		if (block == last)
			break;
	}
	cursor.endEditBlock();

	selectLines(first, last);
}

void CodeEditorWidget::unindentSelectedLines()
{
	const auto [first, last] = selectedBlocks();

	QTextCursor cursor{ document() };
	cursor.beginEditBlock();
	for (QTextBlock block = first;; block = block.next())
	{
		const QString text = block.text();
		qsizetype length = 0;
		if (text.startsWith(u'\t'))
			length = 1;
		else
		{
			while (length < _tabWidth && length < text.size() && text[length] == u' ')
				++length;
		}

		if (length > 0)
		{
			cursor.setPosition(block.position());
			cursor.setPosition(block.position() + static_cast<int>(length), QTextCursor::KeepAnchor);
			cursor.removeSelectedText();
		}
		if (block == last)
			break;
	}
	cursor.endEditBlock();

	if (textCursor().hasSelection())
		selectLines(first, last);
}

void CodeEditorWidget::insertIndentation()
{
	if (!_indentWithSpaces)
	{
		insertPlainText(QStringLiteral("\t"));
		return;
	}

	// Spaces up to the next tab stop, counting each tab before the cursor as reaching the stop after it
	const QTextCursor cursor = textCursor();
	QTextCursor start = cursor;
	start.setPosition(cursor.selectionStart());
	const QString line = start.block().text();
	int column = 0;
	for (const QChar c : QStringView{ line }.first(start.positionInBlock()))
		column = c == u'\t' ? (column / _tabWidth + 1) * _tabWidth : column + 1;

	insertPlainText(QString{ _tabWidth - column % _tabWidth, u' ' });
}

void CodeEditorWidget::selectLines(const QTextBlock& first, const QTextBlock& last)
{
	QTextCursor selection{ document() };
	selection.setPosition(first.position());
	selection.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
	setTextCursor(selection);
}
