#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"
#include "widgets/cplaintexteditwithlinenumbers.h"


DISABLE_COMPILER_WARNINGS
#include <QPointer>
RESTORE_COMPILER_WARNINGS

class PaletteSyntaxHighlighter;
class QEvent;

// A plain text editor with line numbers and syntax highlighting, in colors derived from the application palette
class CodeEditorWidget : public CPlainTextEditWithLineNumbers
{
public:
	// Longer text is shown without highlighting
	static constexpr qsizetype maxHighlightedTextLength = 3'000'000; // 3 MB of C++ = about 0.5 s on a Core i5-12600KF

	explicit CodeEditorWidget(QWidget* parent = nullptr) noexcept;

	// Highlights the text as the language picked from the file name, the MIME type and the first line of the text
	void setSourceText(const QString& text, const QString& mimeType, const QString& filePath);
	// Empty while the text is not highlighted
	[[nodiscard]] QString languageName() const;

protected:
	void changeEvent(QEvent* event) override;

private:
	// A child of document(): deleting it while the document lives clears every block's formats
	QPointer<PaletteSyntaxHighlighter> _highlighter;
};
