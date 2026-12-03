# Local changes to qutepart-cpp

Upstream:

- The highlighter: https://github.com/diegoiast/qutepart-cpp, commit `5dffbcf`. Only its syntax highlighter subset is
  vendored, in upstream's layout, without the bundled themes: `CodeEditorWidget` builds its theme from the application
  palette. `syntaxhighlighter.pri` is ours.
- The syntax definitions: https://invent.kde.org/frameworks/syntax-highlighting, commit `a418fce`, including the
  definitions KDE generates at build time except the Jinja ones.

## Syntax definitions

`tools/syntax-fidelity/fidelity.py vendor` (code-editor) writes `syntax/`, `qutepart-syntax-files.qrc` and
`src/hl/language_db_generated.cpp` from a KDE checkout, and applies `local-syntax.patch`. The patch holds every
difference from KDE's definitions:

- `firstLineGlobs`, Qutepart's attribute for detecting a language by the first line, on Bash, Diff, HTML, HTML/PHP,
  LaTeX, Perl, Python, XML and Groovy;
- `isocpp.xml`:
  - type modifiers (`const`, `static`, ...) use the Keyword style;
  - an identifier followed by `(` is a Function;
  - `_lower` is a data member, and only the other `_` forms (`_Upper`, `__x`, `_1`) and `x__` are Internals;
  - data members are underlined.

To change a definition: edit it in `syntax/`, then run `fidelity.py save-patch`. The tool's README describes both
commands.

## Highlighter

Edits on top of upstream:

1. `src/hl/syntax_highlighter.h`: `SyntaxHighlighter::languageName()` added.
2. `src/hl/language_db.cpp`: `chooseLanguageXmlFileName` checks the MIME type after the file name, so the file name wins.
3. `src/hl/language_db.cpp`: the `qWarning` for an unknown indenter is commented out.
4. `src/hl/loader.cpp`:
   - a context falls through exactly when its `fallthroughContext` is set and is not `#stay`, and the `fallthrough`
     attribute is ignored, as in KDE;
   - a keyword list's `<include>` elements are resolved, from the same language or from another (`name##Language`);
   - a context switch pushes a chain of contexts (`#pop!A!B`), as in KDE; `ContextSwitcher` holds a list of contexts,
     and `ContextStack::switchTo` pushes them all with the same captures;
   - `<keywords>` applies `weakDeliminator` after `additionalDeliminator`, as in KDE;
   - an `IncludeRules` with `includeAttrib` gives the including context the attribute of the included one, as in KDE
     (`Context::resolveIncludedAttribute`, in `context.cpp`);
   - a `keyword` rule's own `insensitive` overrides the language's case sensitivity, as in KDE; the keyword lists keep
     their case, and each rule lowers its own copy.
5. `src/hl/rules.cpp`, dynamic rules as in KDE:
   - `%N` is replaced for every capture group the match had, not only `%1` to `%4`; `%0` stays as it is;
   - `StringDetect` takes the captures unescaped; only `RegExpr` escapes them;
   - `DetectChar` with `char="N"` takes the first character of capture group N.
   And as in KDE:
   - `StringDetect` honors `insensitive`;
   - `LineContinue` honors `char`;
   - `WordDetect` matches its string where a word starts and ends, so the string may contain deliminators;
   - `keyword` takes the word from the current position, without checking the character before. Once a keyword rule
     has not matched a word, neither it nor any rule matching the same words matches inside that word, in any context
     (`TextToMatch::keywordSkipEnd`, `KeywordRule::skipId`). Keyword rules are therefore tried at every
     position, without a first-character index;
   - `keyword` and `WordDetect` rules apply their own `additionalDeliminator` and `weakDeliminator` to the language's
     deliminators (`AbstractRule::ruleDeliminators`).
6. `src/hl/language.cpp`: a line stops highlighting after 1024 context switches without progress, and the line end context switches stop after 1024, as in KDE.
7. `src/hl/language_db.cpp`, and `src/hl/language_db.h`, which is ours:
   - a file name maps to a definition as in KDE: the highest priority among the definitions with a matching pattern,
     the first in language name order on a tie, the patterns matched case-sensitively by KDE's wildcard rules (`*`, `?`);
     the generated database lists every definition's patterns for this (`fileNamePatterns`);
   - in a first-line glob, `*` also matches `/`.

To update: copy the same files from an upstream checkout, re-apply the edits above, add any new sources to `syntaxhighlighter.pri`.
Upstream's own syntax definitions, language database and qrc are not used.
