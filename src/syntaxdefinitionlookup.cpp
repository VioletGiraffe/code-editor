#include "syntaxdefinitionlookup.h"


DISABLE_COMPILER_WARNINGS
#include <KSyntaxHighlighting/Repository>

#include <QRegularExpression>
RESTORE_COMPILER_WARNINGS

#include <utility>
#include <vector>

// Reads the definition index on first use; each definition loads when first highlighted with
static KSyntaxHighlighting::Repository& repository()
{
	static KSyntaxHighlighting::Repository instance;
	return instance;
}

// For files without a telling name or MIME type: KDE's definitions have no first-line patterns
// Tried in this order; a pattern matches the whole line, case-insensitively, and its * also matches '/'
static const std::pair<const char*, const char*> firstLinePatterns[]{
	{ "#!* sh", "Bash" },
	{ "#!*/sh", "Bash" },
	{ "#!*/sh *", "Bash" },
	{ "#!*bash*", "Bash" },
	{ "#!*perl*", "Perl" },
	{ "#!*python*", "Python" },
	{ "#!*[/ ]sed*", "sed" },
	{ "#!groovy*", "Groovy" },
	{ "<!doctype html*", "HTML" },
	{ "<!doctype*", "XML" },
	{ "<?php*", "PHP (HTML)" },
	{ "<?xml*", "XML" },
	{ "<html*", "HTML" },
	{ "Index: *", "Diff" },
	{ "\\documentclass*", "LaTeX" },
};

static KSyntaxHighlighting::Definition definitionForFirstLine(const QString& text)
{
	static const std::vector<std::pair<QRegularExpression, QString>> matchers = [] {
		std::vector<std::pair<QRegularExpression, QString>> result;
		for (const auto& [pattern, definitionName] : firstLinePatterns)
		{
			const QString expression = QRegularExpression::wildcardToRegularExpression(QString::fromUtf8(pattern),
				QRegularExpression::NonPathWildcardConversion);
			result.emplace_back(QRegularExpression{ QRegularExpression::anchoredPattern(expression), QRegularExpression::CaseInsensitiveOption },
				QString::fromUtf8(definitionName));
		}
		return result;
	}();

	// Capped for a file that is one huge line
	const QString prefix = text.left(100);
	const QString firstLine = prefix.left(prefix.indexOf(u'\n')).trimmed();
	for (const auto& [matcher, definitionName] : matchers)
	{
		if (matcher.match(firstLine).hasMatch())
			return repository().definitionForName(definitionName);
	}
	return {};
}

KSyntaxHighlighting::Definition syntaxDefinitionFor(const QString& filePath, const QString& mimeType, const QString& text)
{
	if (auto definition = repository().definitionForFileName(filePath); definition.isValid())
		return definition;
	if (auto definition = repository().definitionForMimeType(mimeType); definition.isValid())
		return definition;
	return definitionForFirstLine(text);
}
