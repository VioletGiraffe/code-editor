#include "codeeditorwidget.h"
#include "palettesyntaxhighlighter.h"
#include "syntaxdefinitionlookup.h"


// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <QDebug>
#include <QEvent>
#include <QString>
RESTORE_COMPILER_WARNINGS

CodeEditorWidget::CodeEditorWidget(QWidget* parent) noexcept :
	CPlainTextEditWithLineNumbers{ parent }
{
}

void CodeEditorWidget::setSourceText(const QString& text, const QString& mimeType, const QString& filePath)
{
	delete _highlighter.data();
	setPlainText(text);

	if (text.size() > maxHighlightedTextLength)
		return;

	const KSyntaxHighlighting::Definition definition = syntaxDefinitionFor(filePath, mimeType, text);
	qInfo() << "Language detected:" << definition.name();
	if (!definition.isValid())
		return;

	// Created after the text is set: the constructor highlights the whole document, so the text is highlighted once
	_highlighter = new PaletteSyntaxHighlighter(document(), definition);
}

QString CodeEditorWidget::languageName() const
{
	return _highlighter ? _highlighter->definition().name() : QString{};
}

void CodeEditorWidget::changeEvent(QEvent* event)
{
	CPlainTextEditWithLineNumbers::changeEvent(event);

	// A change of the application palette reaches the widget as PaletteChange
	if (event->type() == QEvent::PaletteChange && _highlighter)
		_highlighter->applyApplicationPalette();
}
