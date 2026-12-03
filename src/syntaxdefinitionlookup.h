#pragma once

// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <KSyntaxHighlighting/Definition>

#include <QString>
RESTORE_COMPILER_WARNINGS

// The definition to highlight a file with, picked by its name, else its MIME type, else the first line of its text
// Invalid when nothing matches
[[nodiscard]] KSyntaxHighlighting::Definition syntaxDefinitionFor(const QString& filePath, const QString& mimeType, const QString& text);
