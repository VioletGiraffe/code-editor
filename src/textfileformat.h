#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <QByteArray>
#include <QString>
RESTORE_COMPILER_WARNINGS

#include <expected>
#include <vector>

enum class LineEnding { LF, CRLF, CR };

// How a text file's bytes encode its text
struct TextFileFormat
{
	QString encoding = QStringLiteral("UTF-8"); // a name QStringDecoder and QStringEncoder accept
	bool byteOrderMark = false;
	LineEnding lineEnding = LineEnding::LF; // the most common one in the file: a file with mixed endings is written with this one

	[[nodiscard]] bool operator==(const TextFileFormat&) const = default;
};

struct DecodedTextFile
{
	QString text; // every line ending is '\n'
	TextFileFormat format;
};

struct TextDecodingError
{
	enum class Kind {
		UnsupportedEncoding,
		InvalidText, // bytes that encoding the decoded text does not give back: an invalid sequence, or one the end of the file cuts short
		Binary,      // a NUL character, which only binary content holds
	};

	Kind kind;
	QString message;
};

// encoding empty: a byte order mark decides it, UTF-8 without one
[[nodiscard]] std::expected<DecodedTextFile, TextDecodingError> decodeTextFile(const QByteArray& bytes, const QString& encoding = {});

// `text` ends its lines with '\n', as decodeTextFile() returns it.
// Fails with a message where the encoding cannot represent a character of the text, naming the first one and its line.
[[nodiscard]] std::expected<QByteArray, QString> encodeTextFile(const QString& text, const TextFileFormat& format);

// "UTF-8 with BOM", "Windows-1251"
[[nodiscard]] QString encodingDisplayName(const QString& encoding, bool byteOrderMark);

// An entry of the encoding menus
struct EditorEncoding
{
	QString group; // the submenu; empty for the entries at the top of the menu
	QString encoding;
	bool byteOrderMark = false;
};

// The encodings an editor offers, in menu order: a fixed list, less those this Qt build cannot convert
[[nodiscard]] const std::vector<EditorEncoding>& editorEncodings();
