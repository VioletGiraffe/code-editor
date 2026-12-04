# code-editor

`CodeEditorWidget` (`src/codeeditorwidget.h`): a Qt plain-text editor with line numbers and syntax highlighting, in colors derived from the application palette (qtutils' `theme/csyntaxpalette.h`). Depends on `qtutils` and `cpp-template-utils`.

## Build

Two qmake static libraries; a consumer links both:

| Project | Library |
|---|---|
| `code-editor.pro` | `code_editor`: `CodeEditorWidget` |
| `ksyntaxhighlighting/ksyntaxhighlighting.pro` | `ksyntaxhighlighting`: the vendored KDE syntax-highlighting library and definitions, compiled with warnings off |

## Highlighting

- `src/syntaxdefinitionlookup.h`: picks a file's definition by its name, its MIME type, then its first line. KDE's
  definitions have no first-line patterns, so the patterns are in this file.
- `src/palettesyntaxhighlighter.h`: paints a definition's default styles in the palette's colors; the definitions' own
  colors never apply.
- `syntax/`: code-editor's own definitions, MIT, for languages whose KDE definition is licensed under the GPL alone:
  JSON, JSONC, Go, R, sed, Roff, manual pages, and the GNU, NASM, FASM and AVR assemblers. `syntax/tests` holds their
  test inputs and reference output.

## Tools

[`tools/syntax-definitions`](tools/syntax-definitions/README.md) refreshes the vendored library and definitions from a KDE
checkout, checks that the vendored build reproduces KDE's reference output, and tests code-editor's own definitions.

## Credits

Syntax highlighting comes from [KDE syntax-highlighting](https://invent.kde.org/frameworks/syntax-highlighting), MIT
license for the library. It is vendored in `3rdparty/kde/syntax-highlighting/`, which holds the licenses in `LICENSES/`
and, in `LOCAL_CHANGES.md`, what is vendored and the local edits. Most syntax definitions state their authors and
license; the definitions licensed under the GPL alone are not vendored.
