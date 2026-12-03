# Syntax definitions

Maintains the vendored KDE syntax-highlighting library and definitions in `3rdparty/kde/syntax-highlighting`
(`LOCAL_CHANGES.md` there describes what is vendored and how it builds):

- refreshes them from a KDE checkout, applying `local-syntax.patch` to the definitions and compressing them with KDE's
  `katehighlightingindexer` (`indexer/`), as KDE's build does;
- checks that the vendored build reproduces KDE's reference output for KDE's test inputs, byte for byte, as KDE's own
  test does.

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
python definitions.py all --kde <checkout> --work <directory> [--qt <kit directory>]
```

The work directory:

- must be outside the repository: qmake searches parent directories for a `.qmake.stash`;
- must have no spaces in its path: qmake splits the `SYNTAX_SET` assignment on them.

| Command | Does |
|---|---|
| `stage` | Copies the checkout's definitions, runs KDE's generators for the definitions it builds from others (PHP and Twig mixes, DoxygenLua, XSLT, JSONC), then builds KDE's indexer from the checkout and runs it: it checks the definitions, compresses them and writes their index. Warns when the checkout generates a definition the script does not know. |
| `vendor` | `stage`, then replaces the vendored library sources, licenses and version header with the checkout's, applies `local-syntax.patch` to a copy of the staged definitions in `<work>/patched`, and vendors that copy compressed and indexed. |
| `save-patch` | Writes `local-syntax.patch` from how `<work>/patched` differs from the staged definitions, and vendors `<work>/patched` compressed and indexed. |
| `build --set S` | Builds the harness for a set, debug unless `--release`. |
| `run --set S` | Highlights every test input as KDE's test does. |
| `compare --set S` | Compares the run with KDE's reference output. |
| `diff --set S FILE` | Prints the first lines of one input where the run and the reference differ. |
| `all` | `stage`, then `build`, `run` and `compare` for both sets. |

The two sets:

- `bundled`: the vendored definitions, as the application ships them, with `local-syntax.patch` applied;
- `kde`: the staged definitions of the checkout, unpatched, compressed as KDE's build ships them.

The harness (`harness/`) compiles the vendored library with one of the sets. Like KDE's test, it picks each input's
definition by file name or by the `.syntax` file beside it, adds the test-only definitions of `autotests/input/syntax`,
and writes every run of text as `<itemData name>text</itemData name>`.

In `<work>/results`: `<set>.summary.txt` (the inputs identical to the reference, those that differ and from which line,
those without a definition) and `<set>.warnings` (the library's log). The output is in `<work>/output-<set>`.

## Refreshing

1. Update the KDE checkout.
2. Run `vendor`.
   - If `local-syntax.patch` no longer applies: redo the local edits listed in `LOCAL_CHANGES.md` by hand in
     `<work>/patched/syntax`, then run `save-patch`.
   - If KDE's indexer rejects a definition, the script prints its messages; a rejected local edit is fixed in
     `<work>/patched/syntax`.
   - Compare `src/lib` with the previous version: a new source file goes into `syntax-highlighting.pri`, and a new
     generated header or define needs a shim.
3. Run `all`:
   - the `kde` set must match the reference for every input that has a definition;
   - the `bundled` set may differ only where a patched definition highlights, also embedded in another, as in a C++
     block of `test.markdown`.
4. Record the KDE commit in `LOCAL_CHANGES.md`.

To change a local edit, run `vendor` (the vendored definitions are compressed, not for editing), edit the definition in
`<work>/patched/syntax`, and run `save-patch`. It compares with the staged set in the work directory, which must be the
KDE commit the definitions were vendored from.

## Results

| Set | Identical to the reference | Differing | Without a definition |
|---|---|---|---|
| `kde` | 334 of 334 | none | none |
| `bundled` | 329 of 334 | `highlight.cpp`, `highlight.lex`, `highlight.y`, `systemc.c`, `test.markdown` (its C++ block) | none |

The `bundled` differences are the intent of `local-syntax.patch`, such as `const` as a keyword and function calls as
functions. The library logged no warnings for either set.

Measured with KDE syntax-highlighting at commit `a418fce`.
