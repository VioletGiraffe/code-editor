# code-editor

A Qt text editor with syntax highlighting, in colors derived from the application palette (qtutils' `theme/csyntaxpalette.h`). Depends on `qtutils` and `cpp-template-utils`.

| Header | |
|---|---|
| `src/textfileeditor.h` | `TextFileEditor`: the complete editor of one file, a widget for the host to put in its window and menus. The find bar, the status line, saving and reopening with another encoding, line endings, reloading a file changed on disk, the unsaved changes prompt. Its window icon is `resources/editor-icon.svg` unless the application sets another |
| `src/codeeditorwidget.h` | `CodeEditorWidget`: the text widget, with line numbers, highlighting and indentation; also usable read-only, as a viewer |
| `src/textfileformat.h` | A file's bytes to text and back, reproducing its encoding, byte order mark and line endings; the encodings the menus offer. No widgets |

## Build

Two qmake static libraries; a consumer links both:

| Project | Library |
|---|---|
| `code-editor.pro` | `code_editor`: everything in `src/` |
| `ksyntaxhighlighting/ksyntaxhighlighting.pro` | `ksyntaxhighlighting`: the vendored KDE syntax-highlighting library and definitions, compiled with warnings off |

## Encodings

The encoding menus list a fixed set of encodings, less those the Qt build cannot convert: Qt converts the non-Unicode
ones through ICU, which a build may leave out. Detecting a non-Unicode encoding is the caller's: `TextFileEditor::open()`
takes it, and without one asks the user for text that is not UTF-8.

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

`tools/editor-icon/generate_editor_icon.py` writes `resources/editor-icon.svg`. Edit the script, not the SVG.

## Credits

Syntax highlighting comes from [KDE syntax-highlighting](https://invent.kde.org/frameworks/syntax-highlighting), MIT
license for the library. It is vendored in `3rdparty/kde/syntax-highlighting/`, which holds the licenses in `LICENSES/`
and, in `LOCAL_CHANGES.md`, what is vendored and the local edits. Most syntax definitions state their authors and
license; the definitions licensed under the GPL alone are not vendored.
