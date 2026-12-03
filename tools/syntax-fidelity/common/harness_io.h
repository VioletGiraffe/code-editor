// Shared by the fidelity harness and the benchmark: how both read an input's first line and write the styles a document got
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include <vector>

// The line a language's first-line globs match, as CodeEditorWidget::setSourceText takes it: capped for a file that is one huge line
inline QString firstLineForDetection(const QString& text)
{
	const QString prefix = text.left(100);
	return prefix.left(prefix.indexOf(u'\n')).trimmed();
}

// One "L" line per text line, holding runs of "length:Style"
// Requires the highlighter to paint style i in QColor(0, 0, i + 1); a character in no other color counts as style 0
inline QByteArray styleRunLines(const QTextDocument& document, const QStringList& styleNames)
{
	QByteArray out;
	for (QTextBlock block = document.begin(); block.isValid(); block = block.next())
	{
		const int length = int(block.text().size());
		std::vector<int> styleOfChar(static_cast<size_t>(length), 0);
		for (const auto& range : block.layout()->formats())
		{
			const int style = range.format.foreground().color().blue() - 1;
			for (int i = range.start; i < range.start + range.length && i < length; ++i)
				styleOfChar[size_t(i)] = style >= 0 && style < styleNames.size() ? style : 0;
		}

		out += 'L';
		for (int i = 0; i < length;)
		{
			int end = i;
			while (end < length && styleOfChar[size_t(end)] == styleOfChar[size_t(i)])
				++end;
			out += ' ' + QByteArray::number(end - i) + ':' + styleNames[styleOfChar[size_t(i)]].toLatin1();
			i = end;
		}
		out += '\n';
	}
	return out;
}
