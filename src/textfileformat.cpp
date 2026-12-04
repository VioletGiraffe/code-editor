#include "textfileformat.h"


DISABLE_COMPILER_WARNINGS
#include <QCoreApplication>
#include <QStringDecoder>
#include <QStringEncoder>
RESTORE_COMPILER_WARNINGS

#include <optional>

static QString translated(const char* text)
{
	return QCoreApplication::translate("TextFileFormat", text);
}

// Every encoder here is stateful: with Flag::Stateless, Qt's Latin-1 encoder counts no unencodable character as an error

// The encoding's form of U+FEFF; empty for an encoding without a byte order mark
static QByteArray byteOrderMarkBytes(const QString& encoding)
{
	static constexpr QChar mark = QChar::ByteOrderMark;
	QStringEncoder encoder{ encoding };
	const QByteArray bytes = encoder(QStringView{ &mark, 1 });
	return encoder.hasError() ? QByteArray{} : bytes;
}

static LineEnding mostCommonLineEnding(QStringView text)
{
	qsizetype lf = 0, crlf = 0, cr = 0;
	for (qsizetype i = 0; i < text.size(); ++i)
	{
		if (text[i] == u'\n')
			++lf;
		else if (text[i] == u'\r')
		{
			if (i + 1 < text.size() && text[i + 1] == u'\n')
			{
				++crlf;
				++i;
			}
			else
				++cr;
		}
	}

	// A tie goes to LF
	if (crlf > lf && crlf >= cr)
		return LineEnding::CRLF;
	if (cr > lf && cr > crlf)
		return LineEnding::CR;
	return LineEnding::LF;
}

std::expected<DecodedTextFile, TextDecodingError> decodeTextFile(const QByteArray& bytes, const QString& encoding)
{
	using Kind = TextDecodingError::Kind;

	DecodedTextFile result;
	if (!encoding.isEmpty())
		result.format.encoding = encoding;
	else if (const std::optional<QStringConverter::Encoding> markedEncoding = QStringConverter::encodingForData(bytes))
		result.format.encoding = QString::fromLatin1(QStringConverter::nameForEncoding(*markedEncoding));

	// The mark is removed here, exactly once: the decoder keeps a U+FEFF that follows it, which is text
	QStringDecoder decoder{ result.format.encoding, QStringConverter::Flag::ConvertInitialBom };
	QStringEncoder encoder{ result.format.encoding };
	if (!decoder.isValid() || !encoder.isValid())
		return std::unexpected{ TextDecodingError{ Kind::UnsupportedEncoding, translated("%1 is not an encoding this application can convert.").arg(result.format.encoding) } };

	const QByteArray mark = byteOrderMarkBytes(result.format.encoding);
	result.format.byteOrderMark = !mark.isEmpty() && bytes.startsWith(mark);
	const QByteArrayView body = QByteArrayView{ bytes }.sliced(result.format.byteOrderMark ? mark.size() : 0);
	result.text = decoder(body);
	// Checked first: binary content is mostly invalid text as well, and is reported as binary
	if (result.text.contains(QChar{ 0 }))
		return std::unexpected{ TextDecodingError{ Kind::Binary, translated("The file is binary: it holds a NUL character.") } };
	// Exact only where encoding the text gives the bytes back: a decoder replaces an invalid sequence, and Qt's UTF-16 and UTF-32
	// decoders drop one the end of the input cuts short without an error
	const QByteArray reencoded = encoder(result.text);
	if (decoder.hasError() || encoder.hasError() || QByteArrayView{ reencoded } != body)
	{
		return std::unexpected{ TextDecodingError{ Kind::InvalidText,
			translated("The file is not %1 text: reading it as %1 and saving it would change its bytes.").arg(result.format.encoding) } };
	}

	result.format.lineEnding = mostCommonLineEnding(result.text);
	result.text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
	result.text.replace(u'\r', u'\n');
	return result;
}

// Only called once encoding the whole text has failed: encodes line by line, then character by character within the failing line
static QString firstUnencodableCharacterMessage(const QString& text, const QString& encoding)
{
	const auto encodes = [&encoding](QStringView part) {
		QStringEncoder encoder{ encoding };
		(void)QByteArray{ encoder(part) };
		return !encoder.hasError();
	};

	qsizetype lineNumber = 1;
	for (qsizetype lineStart = 0; lineStart <= text.size(); ++lineNumber)
	{
		qsizetype lineEnd = text.indexOf(u'\n', lineStart);
		if (lineEnd < 0)
			lineEnd = text.size();

		const QStringView line = QStringView{ text }.sliced(lineStart, lineEnd - lineStart);
		if (!encodes(line))
		{
			for (qsizetype i = 0; i < line.size();)
			{
				const qsizetype length = line[i].isHighSurrogate() && i + 1 < line.size() ? 2 : 1;
				const QStringView character = line.sliced(i, length);
				if (!encodes(character))
				{
					return translated("%1 cannot represent the character %2 (U+%3) on line %4.")
						.arg(encoding, character.toString(), QString::number(character.toUcs4().value(0), 16).toUpper().rightJustified(4, u'0'))
						.arg(lineNumber);
				}
				i += length;
			}
		}

		lineStart = lineEnd + 1;
	}

	return translated("The text cannot be encoded as %1.").arg(encoding);
}

std::expected<QByteArray, QString> encodeTextFile(const QString& text, const TextFileFormat& format)
{
	QStringEncoder encoder{ format.encoding };
	if (!encoder.isValid())
		return std::unexpected{ translated("%1 is not an encoding this application can write.").arg(format.encoding) };

	QString textWithEndings = text;
	if (format.lineEnding == LineEnding::CRLF)
		textWithEndings.replace(u'\n', QStringLiteral("\r\n"));
	else if (format.lineEnding == LineEnding::CR)
		textWithEndings.replace(u'\n', u'\r');

	QByteArray bytes = format.byteOrderMark ? byteOrderMarkBytes(format.encoding) : QByteArray{};
	bytes += QByteArray{ encoder(textWithEndings) };
	if (encoder.hasError())
		return std::unexpected{ firstUnencodableCharacterMessage(text, format.encoding) };
	return bytes;
}

QString encodingDisplayName(const QString& encoding, bool byteOrderMark)
{
	return byteOrderMark ? translated("%1 with BOM").arg(encoding) : encoding;
}

const std::vector<EditorEncoding>& editorEncodings()
{
	static const std::vector<EditorEncoding> available = [] {
		const QString western = translated("Western European");
		const QString central = translated("Central European");
		const QString cyrillic = translated("Cyrillic");
		const QString greek = translated("Greek");
		const QString turkish = translated("Turkish");
		const QString hebrew = translated("Hebrew");
		const QString arabic = translated("Arabic");
		const QString baltic = translated("Baltic");
		const QString vietnamese = translated("Vietnamese");
		const QString eastAsian = translated("East Asian");

		const std::vector<EditorEncoding> candidates{
			{ {}, QStringLiteral("UTF-8"), false },
			{ {}, QStringLiteral("UTF-8"), true },
			{ {}, QStringLiteral("UTF-16LE"), true },
			{ {}, QStringLiteral("UTF-16BE"), true },
			{ western, QStringLiteral("Windows-1252"), false },
			{ western, QStringLiteral("ISO-8859-1"), false },
			{ western, QStringLiteral("ISO-8859-15"), false },
			{ western, QStringLiteral("macintosh"), false },
			{ central, QStringLiteral("Windows-1250"), false },
			{ central, QStringLiteral("ISO-8859-2"), false },
			{ cyrillic, QStringLiteral("Windows-1251"), false },
			{ cyrillic, QStringLiteral("KOI8-R"), false },
			{ cyrillic, QStringLiteral("KOI8-U"), false },
			{ cyrillic, QStringLiteral("IBM866"), false },
			{ cyrillic, QStringLiteral("ISO-8859-5"), false },
			{ greek, QStringLiteral("Windows-1253"), false },
			{ greek, QStringLiteral("ISO-8859-7"), false },
			{ turkish, QStringLiteral("Windows-1254"), false },
			{ turkish, QStringLiteral("ISO-8859-9"), false },
			{ hebrew, QStringLiteral("Windows-1255"), false },
			{ arabic, QStringLiteral("Windows-1256"), false },
			{ baltic, QStringLiteral("Windows-1257"), false },
			{ baltic, QStringLiteral("ISO-8859-13"), false },
			{ vietnamese, QStringLiteral("Windows-1258"), false },
			{ eastAsian, QStringLiteral("Shift_JIS"), false },
			{ eastAsian, QStringLiteral("EUC-JP"), false },
			{ eastAsian, QStringLiteral("GB18030"), false },
			{ eastAsian, QStringLiteral("Big5"), false },
			{ eastAsian, QStringLiteral("EUC-KR"), false },
		};

		std::vector<EditorEncoding> result;
		for (const EditorEncoding& candidate : candidates)
		{
			// A build without ICU converts only UTF and Latin-1
			if (QStringEncoder{ candidate.encoding }.isValid() && QStringDecoder{ candidate.encoding }.isValid())
				result.push_back(candidate);
		}
		return result;
	}();
	return available;
}
