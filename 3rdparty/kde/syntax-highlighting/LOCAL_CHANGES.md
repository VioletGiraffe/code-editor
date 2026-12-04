# KDE syntax-highlighting, vendored

[KDE syntax-highlighting](https://invent.kde.org/frameworks/syntax-highlighting) at commit `a418fce` (KF 6.33.0). The
library is MIT; each definition names its license, and `LICENSES/` holds their texts. `tools/syntax-definitions`
refreshes everything here from a KDE checkout; its README has the procedure.

## The library

- `src/lib`: KDE's library sources, unmodified, without the HTML and ANSI exporters and the definition downloader, which
  needs Qt Network.
- Built by qmake instead of KDE's CMake: `syntax-highlighting.pri` lists the sources and the defines, and
  code-editor's `ksyntaxhighlighting/ksyntaxhighlighting.pro` makes the static library, with warnings off.
- `shims/` stands in for what KDE's CMake build generates:
  - `ksyntaxhighlighting_export.h`: empty export macros; the deprecated API is left out.
  - `ksyntaxhighlighting_logging.h/.cpp`: the `kf.syntaxhighlighting` logging category.
  - `ksyntaxhighlighting_version.h`: written by `vendor` from the checkout's `KF_VERSION`.
  - `KSyntaxHighlighting/`: forwarding headers for the public include spelling, such as `<KSyntaxHighlighting/Repository>`.
    Users of the library put `shims/` on their include path, not `src/lib`, whose file names are generic.
- Requirements the sources impose:
  - `QT_USE_QSTRINGBUILDER`, as KDE's framework build defines it: without it, `QChar + QChar` is ambiguous.
  - `Repository`'s constructor always registers the `theme_data` resource. `data/themes/theme-data.qrc` holds no theme:
    the application derives its colors from its palette.
  - A definition whose `kateversion` is above the library's version does not load, so the version header must come from
    the same checkout as the definitions.

## The definitions

- The set: KDE's `data/syntax`, plus the definitions KDE generates from others at build time (the PHP and Twig mixes,
  DoxygenLua, XSLT, JSONC). Left out:
  - the Jinja mixes: KDE generates them with a Python generator that needs extra packages;
  - the definitions licensed under the GPL alone, such as JSON, Go and R. code-editor's own definitions, in `syntax/`,
    replace the most used ones; `tools/syntax-definitions/README.md` describes both.
- `data/syntax` holds them as KDE's build ships them: compressed by KDE's `katehighlightingindexer`, which also checks
  them and writes `data/index.katesyntax`, the index of their `<language>` elements that the repository reads instead of
  every definition.
  - The compression is required, not an optimization: the engine's results depend on the order of a definition's
    contexts, which the indexer changes. Uncompressed, Markdown and the formats that embed it lose all inline highlighting
    (code spans, escapes, line breaks), and KDE's reference output assumes the compressed form.
  - The readable definitions are in a KDE checkout. `tools/syntax-definitions` applies `local-syntax.patch` to them
    before compressing.
- `data/syntax-data.qrc`: the index and the definitions, at the resource path the repository reads.
- `local-syntax.patch`, applied to `latex.xml`: its code environments of left-out languages no longer include those
  languages, and show their code unhighlighted.
- `local-syntax.patch`, applied to `isocpp.xml`:
  - `const`, `static` and the other type modifiers take the Keyword style.
  - An identifier followed by `(` takes the Function style.
  - A name starting with `_` and a lower-case letter is a data member; `_` and an upper-case letter or digit stays
    internal.
  - Data members are underlined.
