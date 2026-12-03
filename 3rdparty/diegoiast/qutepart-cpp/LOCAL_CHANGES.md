# Local changes to qutepart-cpp

Upstream: https://github.com/diegoiast/qutepart-cpp, commit `5dffbcf`.

Only the syntax highlighter subset is vendored, in upstream's layout, without the bundled themes: `CodeEditorWidget` builds
its theme from the application palette. `syntaxhighlighter.pri` is ours.

Edits on top of upstream:

1. `src/hl/language_db_generated.cpp`: `Jenkinsfile` and `#!groovy*` map to `groovy.xml`.
2. `src/hl/syntax_highlighter.h`: `SyntaxHighlighter::languageName()` added.
3. `src/hl/language_db.cpp`: `chooseLanguageXmlFileName` checks the MIME type after the file name, so the file name wins.
4. `src/hl/language_db.cpp`: the `qWarning` for an unknown indenter is commented out.
5. `syntax/isocpp.xml`:
   - type modifiers (`const`, `static`, ...) use the Keyword style;
   - an identifier followed by `(` is a Function;
   - `_lower` is a data member, and only the other `_` forms (`_Upper`, `__x`, `_1`) and `x__` are Internals;
   - data members are underlined.
6. `src/hl/loader.cpp`:
   - a context falls through exactly when its `fallthroughContext` is set and is not `#stay`, and the `fallthrough`
     attribute is ignored, as in KDE;
   - a keyword list's `<include>` elements are resolved, from the same language or from another (`name##Language`).
7. `src/hl/rules.cpp`, dynamic rules as in KDE:
   - `StringDetect` takes the captures unescaped; only `RegExpr` escapes them;
   - `DetectChar` with `char="N"` takes the first character of capture group N.
8. `src/hl/language.cpp`: a line stops highlighting after 1024 context switches without progress, and the line end context switches stop after 1024, as in KDE.

To update: copy the same files from an upstream checkout, re-apply the edits above, add any new sources to `syntaxhighlighter.pri`.
