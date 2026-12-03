# Local changes to qutepart-cpp

Upstream: https://github.com/diegoiast/qutepart-cpp, commit `5dffbcf`.

Only the syntax highlighter subset is vendored, in upstream's layout. `syntaxhighlighter.pri` is ours.

Edits on top of upstream:

1. `src/hl/language_db_generated.cpp`: `Jenkinsfile` and `#!groovy*` map to `groovy.xml`.
2. `src/hl/syntax_highlighter.h`: `SyntaxHighlighter::languageName()` added.
3. `src/hl/language_db.cpp`: `chooseLanguageXmlFileName` checks the MIME type after the file name, so the file name wins.
4. `src/hl/language_db.cpp`: the `qWarning` for an unknown indenter is commented out.
5. `qutepart-theme-data.qrc`: lists only `homunculus` and `monokai`.
6. `themes/monokai.theme` (`Alert`, `RegionMarker`) and `themes/homunculus.theme` (`RegionMarker`): `background-color` added, with the value `defaultFormat()` in `src/hl/style.cpp` picks for the theme's polarity. A theme must set every colour that `defaultFormat()` picks by colour scheme: a language's styles are cached with the scheme current when it loaded.

To update: copy the same files from an upstream checkout, re-apply the edits above, add any new sources to `syntaxhighlighter.pri`.
