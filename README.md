# code-editor

`CodeEditorWidget` (`src/codeeditorwidget.h`): a Qt plain-text editor with line numbers and syntax highlighting, in colors derived from the application palette (qtutils' `theme/csyntaxpalette.h`). Depends on `qtutils` and `cpp-template-utils`.

## Build

Two qmake static libraries; a consumer links both:

| Project | Library |
|---|---|
| `code-editor.pro` | `code_editor`: `CodeEditorWidget` |
| `qutepart/qutepart.pro` | `qutepart`: the vendored highlighter, compiled with warnings off |

## Tools

[`tools/syntax-fidelity`](tools/syntax-fidelity/README.md) measures how closely the vendored Qutepart highlights
KDE's test inputs compared with KDE's own engine, for the vendored definitions and for a KDE checkout's. It also
refreshes the vendored definitions.

## Credits

Syntax highlighting comes from [Qutepart](https://github.com/diegoiast/qutepart-cpp) by Andrei Kopats and Diego Iastrubni, MIT license. A subset of it is vendored in `3rdparty/diegoiast/qutepart-cpp/`, which holds its `LICENSE` and, in `LOCAL_CHANGES.md`, the local edits.

The syntax definitions in its `syntax/` come from [KDE syntax-highlighting](https://invent.kde.org/frameworks/syntax-highlighting); most state their authors and license.
