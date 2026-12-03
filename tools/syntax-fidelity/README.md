# Syntax fidelity

Measures how closely the vendored Qutepart highlights text compared with KDE's syntax-highlighting engine, which the
syntax definitions are written for. Qutepart reads the same definition files with an engine of its own, so a
definition can work in KDE and fail in Qutepart. This tool finds such failures and measures fixes to the engine or a
refresh of the definitions. It also refreshes the vendored definitions from a KDE checkout, and times Qutepart against
KDE's library (see [Benchmark](#benchmark)).

## Method

- **Inputs:** KDE's test inputs (`autotests/input` of a KDE syntax-highlighting checkout), about 330 files in most of
  the languages it supports.
- **Expected result:** KDE's reference output for each input (`autotests/reference`), which names the definition's
  `itemData` of every token.
- **Comparison:** for every non-whitespace character, the default style KDE's `itemData` maps to (`dsKeyword`, ...)
  against the default style Qutepart applied.
  - *Raw mismatch*: the default styles differ.
  - *Visible mismatch*: they differ in text color in `CodeEditorWidget`, which paints some styles alike (`COLOR_GROUPS` in
    `fidelity.py` mirrors `qutepartThemeFor` in `src/codeeditorwidget.cpp` and must follow it).
- **Two definition sets:**
  - `bundled`: the definitions vendored in `3rdparty/diegoiast/qutepart-cpp/syntax`, as the application ships them:
    KDE's, with `local-syntax.patch` applied.
  - `kde`: the definitions of the checkout, unpatched.

The harness (`harness/`) compiles the vendored Qutepart sources with one of the sets, highlights each input with a
theme that gives every default style its own color, and writes the style of every character.

### Limits

- A line whose length differs between the input, the reference and Qutepart's output is skipped; the summary counts
  them.
- The reference names an `itemData` without its definition, and included definitions may give the same name another
  style. Qutepart's style counts as matching when the name has it in the definition Qutepart chose or in one that
  definition includes, transitively. A name none of them has takes the style most definitions give it.
  - This also passes a wrong style that an included definition gives the same name. A definition that includes
    Markdown, directly or not, includes over 150 others. C, C++, Java and JavaScript are such definitions.
- An input whose definition fails to load counts as plain text, which is how `CodeEditorWidget` shows it. The summary
  lists these inputs.
- Both sets lack two kinds of definitions, and an input that needs one gets no language:
  - the test-only definitions in `autotests/input/syntax`;
  - the Jinja mixes, which KDE generates with a Python generator that needs extra packages.
- A stall is an input without progress for `--stall-seconds`, not necessarily an endless loop: regex backtracking in a
  debug build can take that long too.

## Requirements

- Python 3.8 or later.
- Perl, for KDE's definition generators (`stage`). They run from the checkout.
- A Qt kit: `--qt <kit directory>`, else `QT_ROOT_DIR`, else `qmake` on `PATH`. The kit's `bin` goes on `PATH` for the
  runs.
- A C++ toolchain. On Windows the script finds Visual Studio's C++ tools through `vswhere` unless `cl` is on `PATH`, and
  builds with `jom` if it is on `PATH`, else `nmake`.
- A checkout of KDE syntax-highlighting:
  `git clone --depth 1 https://invent.kde.org/frameworks/syntax-highlighting.git`

## Usage

```
python fidelity.py all --kde <checkout> --work <directory> [--qt <kit directory>]
```

The work directory:

- must be outside the repository: qmake searches parent directories for a `.qmake.stash`;
- must have no spaces in its path: qmake splits the `SYNTAX_SET` assignment on them.

A full run takes a few minutes, most of it building the two debug harnesses. The harness runs on Qt's `offscreen`
platform unless `QT_QPA_PLATFORM` is set, so it needs no display.

| Command | Does |
|---|---|
| `stage` | Copies the checkout's definitions, runs KDE's generators for the definitions it builds from others (PHP and Twig mixes, DoxygenLua, XSLT, JSONC), writes Qutepart's language database and the qrc. Warns when the checkout generates a definition the script does not know. |
| `build --set S` | Builds the harness for a set, debug unless `--release`. |
| `run --set S` | Highlights every input. An input that stalls or crashes the harness is recorded, and the harness restarts after it. |
| `score --set S` | Compares the run with the reference output. `--baseline <earlier .scores>` lists the files that changed. |
| `diff --set S FILE` | Prints the first lines of one input where Qutepart and KDE differ, with KDE's `itemData` names. |
| `bisect --set S FILE` | Finds the first line of an input that stalls. |
| `all` | `stage`, then `build`, `run` and `score` for both sets. |
| `vendor` | `stage`, then replaces the vendored definitions with the staged ones, applies `local-syntax.patch`, and writes the vendored language database and qrc. |
| `save-patch` | Writes `local-syntax.patch` from how the vendored definitions differ from the staged ones, and the vendored language database and qrc. |
| `bench FILE...` | Times Qutepart and KDE's library on the given files; see [Benchmark](#benchmark). |

### Output

In `<work>/results`, per set:

| File | Holds |
|---|---|
| `<set>.summary.txt` | The totals, the files by visible mismatch, the worst files. |
| `<set>.scores` | Per input: the definition, characters compared, raw and visible mismatches, skipped lines. |
| `<set>.pairs` | Mismatches by reference style and Qutepart style, with the inputs that have the most. |
| `<set>.stalls` | The inputs that stalled or crashed the harness. |
| `<set>.warnings` | Qutepart's warnings while loading definitions, counted. |
| `<set>.runs` | The harness output: a `FILE` line per input, then per text line its runs of `length:Style`. |

## Benchmark

`bench` times the vendored Qutepart against KDE's syntax-highlighting library, both with the vendored definitions:

```
python fidelity.py bench --kde <checkout> --work <directory> [--qt <kit directory>] FILE...
```

- **Harness** (`bench/`): `main.cpp` with one engine file each, `engine_qutepart.cpp` and `engine_kde.cpp`; `common/` holds
  what it shares with the fidelity harness. Both engines highlight
  through a `QSyntaxHighlighter` on a `QTextDocument`, as `CodeEditorWidget` does, and paint each default style in a
  color of its own.
- **KDE's library** compiles from the checkout's `src/lib` through `bench-kde.pro`, without its HTML and ANSI exporters
  and its definition downloader. `bench/kde/` stands in for two headers KDE's CMake build generates; `bench` writes the
  version header from the checkout's `KF_VERSION`.
- **Definition index:** KDE's library reads the definitions' `<language>` elements from `index.katesyntax` instead of
  every definition. `bench` writes it as KDE's `katehighlightingindexer` does, without the indexer's checks and without
  compressing the definitions.
- **Timed:**
  - *highlighting*: creating the highlighter and highlighting a whole document, the language already loaded. Setting the
    text is outside the clock. One untimed pass first, then `--passes` timed ones.
  - *first use*, one process per run (`--loads` per input): the engine's setup, then creating the first highlighter on an
    empty document, which loads the language and the languages it includes.
  - KDE's setup reads the index and the themes of `theme-data.qrc`, which its repository always loads. Qutepart's language
    database is compiled in and built during static initialization, before the clock starts.
- **Conditions:** release builds. On Windows each harness disables power throttling and pins itself to the performance
  cores (cpp-template-utils), and `bench` refuses to report a run that could not pin itself.
- **Check:** the share of non-space characters both engines paint in the same color, to confirm they did the same work.

In `<work>/results`: `bench.summary.txt`, `bench.raw` (every timing), `bench-<engine>.runs` (the styles, in the format of
the fidelity harness).

### Benchmark results

Medians of 5 passes in ms; the spread between passes was within 5%. Inputs from the Qt 6.12.1 sources.

| Input | KB | Language | Qutepart | KDE | KDE / Qutepart |
|---|---|---|---|---|---|
| `qtbase/src/widgets/kernel/qwidget.cpp` | 459 | C++ | 80 | 70 | 0.87 |
| `qtbase/tests/manual/rhi/shared/imgui/imgui/imgui.cpp` | 661 | C++ | 136 | 113 | 0.83 |
| `qtbase/src/gui/opengl/qopenglext.h` | 836 | C++ | 186 | 139 | 0.75 |
| `qtdeclarative/tests/manual/v4/v8-bench.js` | 460 | JavaScript | 251 | 90 | 0.36 |
| `qtbase/tests/auto/util/androidtestrunner/tst_androidtestrunner.py` | 83 | Python | 11 | 10 | 0.91 |
| `qtbase/src/corelib/mimetypes/3rdparty/tika-mimetypes.xml` | 319 | XML | 45 | 32 | 0.72 |
| `qtdeclarative/src/qmltyperegistrar/jsroot_metatypes.json` | 392 | JSONC | 31 | 25 | 0.81 |
| `qtdeclarative/src/qml/Qt6QmlMacros.cmake` | 266 | CMake | 42 | 38 | 0.90 |
| `qtbase/tests/testserver/apache2/testdata/www/htdocs/rfcs/rfc2616.html` | 409 | HTML | 23 | 22 | 0.94 |
| `qtbase/src/3rdparty/libjpeg/ChangeLog.md` | 143 | Markdown | 25 | 36 | 1.45 |
| Total | 4,028 | | 831 | 576 | 0.69 |

First use, medians of 3 processes in ms:

| | Qutepart | KDE |
|---|---|---|
| Engine setup | 0.1 | 4.8 |
| Loading C++ / JavaScript / Python | 14 / 9 / 16 | 5 / 4 / 4 |
| Loading XML / JSONC / CMake / HTML | 3 / 3 / 23 / 26 | 2 / 1 / 9 / 9 |
| Loading Markdown | 178 | 56 |

Both engines paint at least 99.9% of the non-space characters of every input in the same color.

Measured with KDE syntax-highlighting at commit `a418fce` and the vendored definitions, release builds with Qt 6.12.1 and
MSVC, on an i5-12600KF pinned to its 6 performance cores.

## Refreshing the vendored definitions

1. Update the KDE checkout.
2. Run `vendor`.
   - If `local-syntax.patch` no longer applies, the new definitions are in place unpatched: redo the local edits listed
     in `3rdparty/diegoiast/qutepart-cpp/LOCAL_CHANGES.md` by hand, then run `save-patch`.
3. Run `all`: the `bundled` set should score as the `kde` set, except in the inputs of the patched definitions.
4. Record the KDE commit in `LOCAL_CHANGES.md`.

To change a local edit, edit the definition in `syntax/` and run `save-patch`. It compares with the staged set in the
work directory, which must be the KDE commit the definitions were vendored from.

## Diagnosing a mismatch

1. `<set>.pairs` shows which styles are confused, and in which inputs.
2. `diff` shows where an input first diverges.
   - Everything plain from the first line: the definition did not load, or a construct of it is not supported. Check
     `<set>.warnings`.
   - Correct up to some token, then wrong for the rest of the line or file: a context switch went wrong there. Find the
     rule in the definition, and compare how KDE's engine treats it.
3. KDE's engine is in the checkout's `src/lib`: `abstracthighlighter.cpp` switches contexts and guards against endless
   loops; `rule.cpp` matches the rules, dynamic ones included; `definition.cpp` and `keywordlist.cpp` load the
   definitions.
4. Engine fixes go into the vendored sources and are recorded in `3rdparty/diegoiast/qutepart-cpp/LOCAL_CHANGES.md`.
   Measure them with `score --baseline`.

## Diagnosing a stall

1. `bisect` finds the first line the input stalls on.
2. To name the cycle, count the iterations without progress, and print the context names (`Context::name()`) once
   the count passes a few hundred, in three places:
   - the loop in `Language::highlightBlock`, for context switches that consume no text;
   - the loop in `Context::parseBlock`, for a rule that matches without consuming text and stays in the context;
   - the loop in `Language::switchAtEndOfLine`, for line end contexts that lead to each other.
3. The engine stops a cycle after 1024 switches, as KDE's does, so a cycle shows up as a mismatch, the rest of the
   line plain, and no longer as a stall. Remove these guards temporarily to see one stall again.

## Results

| Set | Characters | Raw mismatch | Visible mismatch | Files under 1% / 1-5% / 5-20% / over 20% | Stalls |
|---|---|---|---|---|---|
| `bundled` | 1,295,271 | 1.9% | 1.9% | 303 / 15 / 9 / 4 | none |
| `kde` | 1,295,271 | 1.8% | 1.8% | 307 / 14 / 6 / 4 | none |

Measured with KDE syntax-highlighting at commit `a418fce`, which the vendored definitions also come from, the vendored
Qutepart with the local changes in `LOCAL_CHANGES.md`, debug builds with Qt 6.12.1 and MSVC. Of the 334 inputs, both
sets have no definition for 3, and every definition loads.

The `bundled` set differs from the `kde` set only in 4 inputs that the patched C++ definition highlights:
`highlight.cpp`, `systemc.c`, `highlight.y`, `highlight.lex`. The differences are the patch's intent, such as `const`
as a keyword and function calls as functions.

The inputs with the most visible mismatch: `test.smali` 48%, `test.clist` 36%, `todo.txt` 32%, `test.toit` 21%,
`test.yara` 15%, `highlight.raku` 11%, `test.sequenceDiagram.mmd` 10%, `test.json.witherror` 9%, `highlight.mup` 7%,
`gitolite.conf` 6%.
