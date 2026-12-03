#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"
#include "widgets/cplaintexteditwithlinenumbers.h"


DISABLE_COMPILER_WARNINGS
#include <QPointer>
RESTORE_COMPILER_WARNINGS

namespace Qutepart {
	class SyntaxHighlighter;
}

class QEvent;

// A plain text editor with line numbers and syntax highlighting, in colors derived from the application palette
class CodeEditorWidget : public CPlainTextEditWithLineNumbers
{
public:
	// Longer text is shown without highlighting
	static constexpr qsizetype maxHighlightedTextLength = 3'000'000; // 3 MB of .c code = 800 ms on Core i5-12500

	explicit CodeEditorWidget(QWidget* parent = nullptr) noexcept;

	// Highlights the text as the language picked from the MIME type, the file name and the start of the text
	void setSourceText(const QString& text, const QString& mimeType, const QString& filePath);
	// Empty while the text is not highlighted
	[[nodiscard]] QString languageName() const;

protected:
	void changeEvent(QEvent* event) override;

private:
	// A child of document(): deleting it while the document lives clears every block's formats
	QPointer<Qutepart::SyntaxHighlighter> _highlighter;
};
