// Qutepart's default styles, and a theme that gives each a color of its own, so that a character's color identifies its style
#pragma once

#include <qutepart/theme.h>

#include <QColor>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

inline const QStringList& qutepartStyleNames()
{
	static const QStringList names{ "Normal", "Operator", "Keyword", "ControlFlow", "String", "Char", "VerbatimString", "SpecialString",
		"DataType", "BuiltIn", "Extension", "DecVal", "BaseN", "Float", "Constant", "SpecialChar", "Function", "Others", "Variable",
		"Preprocessor", "Import", "Attribute", "Comment", "RegionMarker", "Documentation", "CommentVar", "Annotation", "Error", "Warning",
		"Alert", "Information" };
	return names;
}

// Paints style i in QColor(0, 0, i + 1), as styleRunLines() in harness_io.h requires
inline Qutepart::Theme styleIdentifyingTheme()
{
	QJsonObject styles;
	for (int i = 0; i < qutepartStyleNames().size(); ++i)
		styles.insert(qutepartStyleNames()[i], QJsonObject{ { QStringLiteral("text-color"), QColor(0, 0, i + 1).name() } });

	Qutepart::Theme theme;
	theme.loadTheme(QJsonDocument{ QJsonObject{ { QStringLiteral("text-styles"), styles } } });
	return theme;
}
