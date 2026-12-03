#!/usr/bin/env python3
"""Measures how closely the vendored Qutepart highlights KDE's syntax-highlighting test inputs compared with KDE's own
reference output, and times Qutepart against KDE's library. README.md beside this script explains the method, the
commands and how to read the results."""

import argparse
import collections
import difflib
import html
import itertools
import os
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parent
HARNESS_PRO = TOOL_DIR / 'harness' / 'harness.pro'
BENCH_DIR = TOOL_DIR / 'bench'
SETS = ('bundled', 'kde')
BENCH_ENGINES = ('qutepart', 'kde')
CODE_EDITOR_DIR = TOOL_DIR.parents[1]
QUTEPART_DIR = CODE_EDITOR_DIR / '3rdparty' / 'diegoiast' / 'qutepart-cpp'
# How the vendored definitions differ from KDE's: written by save-patch, applied by vendor
LOCAL_SYNTAX_PATCH = QUTEPART_DIR / 'local-syntax.patch'

# KDE generates these definitions at build time from other definitions: mirrors data/CMakeLists.txt of the checkout
# (generator, source definition, generated definition)
KDE_GENERATED_DEFINITIONS = [
    *(('generate-html.pl', f'{source}.xml', f'{source}-php.xml')
      for source in ('html', 'css', 'javascript', 'javascript-react', 'typescript', 'mustache')),
    *(('generate-html.pl', f'{source}.xml', f'{source}-twig.xml')
      for source in ('html', 'css', 'javascript', 'javascript-react', 'typescript')),
    ('generate-doxygenlua.pl', 'doxygen.xml', 'doxygenlua.xml'),
    ('generate-xslt.pl', 'xml.xml', 'xslt.xml'),
    ('generate-jsonc.pl', 'json.xml', 'jsonc.xml'),
]

# Default styles that CodeEditorWidget paints in the same text color: mirrors qutepartThemeFor() in src/codeeditorwidget.cpp
COLOR_GROUPS = {
    'text': 'Normal Operator', 'keyword': 'Keyword', 'keyword2': 'ControlFlow', 'string': 'String Char',
    'string2': 'VerbatimString SpecialString', 'type': 'DataType', 'type2': 'BuiltIn Extension',
    'number': 'DecVal BaseN Float', 'number2': 'Constant SpecialChar', 'function': 'Function Others',
    'function2': 'Variable', 'meta': 'Preprocessor', 'meta2': 'Import Attribute', 'comment': 'Comment RegionMarker',
    'documentation': 'Documentation', 'commentTag': 'CommentVar Annotation', 'error': 'Error Warning Alert',
    'information': 'Information'}
COLOR_GROUP_OF_STYLE = {style: group for group, styles in COLOR_GROUPS.items() for style in styles.split()}

XML_ATTRIBUTE = re.compile(r'([\w:.-]+)\s*=\s*(["\'])(.*?)\2', re.S)
# Quoted values may hold '>': ftl.xml's author does
LANGUAGE_ELEMENT = re.compile(r'<language\b((?:[^>"\']|"[^"]*"|\'[^\']*\')*)>')


def fail(message):
    sys.exit(f'error: {message}')


def xml_attributes(start_tag):
    """The attributes in the text of an element's start tag, entity references decoded."""
    return {name: html.unescape(value) for name, _, value in XML_ATTRIBUTE.findall(start_tag)}


# ---- Paths ----------------------------------------------------------------------------------------------------------

def kde_syntax_set_dir(work):
    return work / 'kde-syntax'


def harness_executable(work, set_name):
    name = 'syntax_fidelity_harness' + ('.exe' if os.name == 'nt' else '')
    return work / f'build-{set_name}' / name


def built_harness(work, set_name):
    executable = harness_executable(work, set_name)
    if not executable.exists():
        fail(f'{executable} is not built: run the build command first')
    return executable


def results_dir(work):
    path = work / 'results'
    path.mkdir(parents=True, exist_ok=True)
    return path


def kde_test_dirs(kde):
    input_dir, reference_dir = kde / 'autotests' / 'input', kde / 'autotests' / 'reference'
    if not input_dir.is_dir() or not reference_dir.is_dir():
        fail(f'{kde} is not a KDE syntax-highlighting checkout: autotests/input or autotests/reference is missing')
    return input_dir, reference_dir


# ---- stage: a KDE syntax set in the form the harness compiles in ----------------------------------------------------

def check_generator_table(kde):
    cmake = (kde / 'data' / 'CMakeLists.txt').read_text(encoding='utf-8')
    # Skips the macro body's own call, whose file name is a ${...} placeholder
    listed = {name for name in re.findall(r'generate_syntax_definition\(\s*\S+\s+(\S+\.xml)', cmake) if '$' not in name}
    listed |= {f'{merged}-{syntax}.xml' for syntax, merged in
               re.findall(r'generate_syntax_definition_with_html\(\s*(\S+)\s+(\S+)\s*\)', cmake)}
    known = {generated for _, _, generated in KDE_GENERATED_DEFINITIONS}
    if listed - known:
        print(f'warning: the checkout generates definitions this script does not: {sorted(listed - known)}; '
              'update KDE_GENERATED_DEFINITIONS')


def language_headers(syntax_dir):
    """(attributes of the <language> element, file name) of every definition, in file name order."""
    headers = []
    for path in sorted(syntax_dir.glob('*.xml')):
        match = LANGUAGE_ELEMENT.search(path.read_text(encoding='utf-8', errors='replace'))
        if match:
            headers.append((xml_attributes(match.group(1)), path.name))
        else:
            print(f'warning: no <language> element in {path.name}')
    return headers


def write_language_db(syntax_dir, cpp_path, qrc_path):
    """Writes the language database Qutepart compiles in (src/hl/language_db.h declares it), and the qrc of the
    definitions. The definitions are taken in language name order, as KDE's repository holds them: a priority tie goes to
    the first, in a map here and in the file name lookup of src/hl/language_db.cpp."""
    def items(text):
        return [item for item in (text or '').split(';') if item]

    files = sorted(path.name for path in syntax_dir.glob('*.xml'))
    definitions = sorted(language_headers(syntax_dir), key=lambda definition: definition[0]['name'])

    maps = {name: {} for name in ('languageNameToXmlFileName', 'mimeTypeToXmlFileName', 'firstLineToXmlFileName')}
    indenters = {}
    file_name_patterns = []
    for attributes, file in definitions:
        priority = int(attributes.get('priority', '0'))

        def add(map_name, key):
            current = maps[map_name].get(key)
            if current is None or current[0] < priority:
                maps[map_name][key] = (priority, file)

        add('languageNameToXmlFileName', attributes['name'])
        for mimetype in items(attributes.get('mimetype')):
            add('mimeTypeToXmlFileName', mimetype)
        file_name_patterns += [(pattern, file, priority) for pattern in items(attributes.get('extensions'))]
        for glob in items(attributes.get('firstLineGlobs')):
            add('firstLineToXmlFileName', glob)
        if attributes.get('indenter'):
            indenters[file] = (0, attributes['indenter'])

    def quoted(text):
        return '"' + text.replace('\\', '\\\\').replace('"', '\\"') + '"'

    with open(cpp_path, 'w', encoding='utf-8', newline='\n') as out:
        out.write('// Written by code-editor/tools/syntax-fidelity/fidelity.py\n'
                  '#include "hl/language_db.h"\n\nnamespace Qutepart {\n'
                  'QList<FileNamePattern> fileNamePatterns = {\n')
        for pattern, file, priority in file_name_patterns:
            out.write(f'    {{QStringLiteral({quoted(pattern)}), QStringLiteral({quoted(file)}), {priority}}},\n')
        out.write('};\n')
        for name, entries in [*maps.items(), ('xmlFileNameToIndenter', indenters)]:
            out.write(f'QMap<QString, QString> create_{name}() {{\n    QMap<QString, QString> map;\n')
            for key, (_, value) in sorted(entries.items()):
                out.write(f'    map[{quoted(key)}] = {quoted(value)};\n')
            out.write(f'    return map;\n}}\nQMap<QString, QString> {name} = create_{name}();\n')
        out.write('} // namespace Qutepart\n')

    with open(qrc_path, 'w', encoding='utf-8', newline='\n') as out:
        out.write('<!DOCTYPE RCC>\n<RCC version="1.0">\n    <qresource prefix="/qutepart">\n')
        for file in files:
            out.write(f'        <file>syntax/{file}</file>\n')
        out.write('    </qresource>\n</RCC>\n')
    return len(files)


def stage(kde, work):
    out = kde_syntax_set_dir(work)
    syntax_dir = out / 'syntax'
    if out.exists():
        shutil.rmtree(out)
    syntax_dir.mkdir(parents=True)

    for definition in (kde / 'data' / 'syntax').glob('*.xml'):
        shutil.copy2(definition, syntax_dir)

    check_generator_table(kde)
    if not shutil.which('perl'):
        fail('perl is required to run KDE\'s definition generators')
    for generator, source, generated in KDE_GENERATED_DEFINITIONS:
        # Forward slashes: generate-xslt.pl finds its xslt.base.xml by the last "/" of its own path
        subprocess.run(['perl', (kde / 'data' / 'generators' / generator).as_posix(),
                        (kde / 'data' / 'syntax' / source).as_posix(), (syntax_dir / generated).as_posix()], check=True)

    # Not language_db_generated.cpp: nmake would compile the vendored file of that name into the same object instead
    count = write_language_db(syntax_dir, out / 'staged_language_db.cpp', out / 'qutepart-syntax-files.qrc')
    commit = subprocess.run(['git', '-C', str(kde), 'rev-parse', '--short', 'HEAD'], capture_output=True, text=True)
    (out / 'KDE_COMMIT').write_text(commit.stdout.strip() if commit.returncode == 0 else 'unknown', encoding='utf-8')
    print(f'staged {count} definitions into {out}')


# ---- vendor and save-patch: refresh the vendored definitions ------------------------------------------------------

def write_vendored_language_db():
    return write_language_db(QUTEPART_DIR / 'syntax', QUTEPART_DIR / 'src' / 'hl' / 'language_db_generated.cpp',
                             QUTEPART_DIR / 'qutepart-syntax-files.qrc')


def vendor(kde, work):
    stage(kde, work)
    staged = kde_syntax_set_dir(work) / 'syntax'
    target = QUTEPART_DIR / 'syntax'
    for old in target.glob('*.xml'):
        old.unlink()
    for definition in staged.glob('*.xml'):
        shutil.copy2(definition, target)

    if LOCAL_SYNTAX_PATCH.exists():
        apply = ['git', 'apply', f'--directory={QUTEPART_DIR.relative_to(CODE_EDITOR_DIR).as_posix()}', str(LOCAL_SYNTAX_PATCH)]
        if subprocess.run(apply, cwd=CODE_EDITOR_DIR).returncode != 0:
            fail(f'{LOCAL_SYNTAX_PATCH.name} does not apply to the new definitions, which are now in place unpatched: '
                 'redo the local edits by hand, then run save-patch')

    count = write_vendored_language_db()
    commit = (kde_syntax_set_dir(work) / 'KDE_COMMIT').read_text(encoding='utf-8')
    print(f'vendored {count} definitions of KDE syntax-highlighting {commit} into {target}')


def save_patch(work):
    staged = kde_syntax_set_dir(work) / 'syntax'
    target = QUTEPART_DIR / 'syntax'
    if not staged.is_dir():
        fail('no staged set: run vendor first, so that the staged set is the one the vendored definitions came from')
    staged_names = {path.name for path in staged.glob('*.xml')}
    vendored_names = {path.name for path in target.glob('*.xml')}
    if staged_names != vendored_names:
        fail(f'the vendored and staged definitions differ in files: {sorted(staged_names ^ vendored_names)}')

    patch = []
    for name in sorted(vendored_names):
        before, after = ((directory / name).read_text(encoding='utf-8') for directory in (staged, target))
        if before == after:
            continue
        if not before.endswith('\n') or not after.endswith('\n'):
            fail(f'{name} does not end with a line break, which a unified diff of it would need to mark')
        patch += difflib.unified_diff(before.splitlines(keepends=True), after.splitlines(keepends=True),
                                      f'a/syntax/{name}', f'b/syntax/{name}')
    if patch:
        with open(LOCAL_SYNTAX_PATCH, 'w', encoding='utf-8', newline='\n') as out:
            out.write(''.join(patch))
        print(f'wrote {LOCAL_SYNTAX_PATCH}: {sum(1 for line in patch if line.startswith("+++ "))} definitions differ from KDE')
    else:
        # git apply rejects an empty patch
        LOCAL_SYNTAX_PATCH.unlink(missing_ok=True)
        print(f'no definition differs from KDE: removed {LOCAL_SYNTAX_PATCH}')
    # An edit to a <language> element changes the database
    write_vendored_language_db()
    print('rewrote the vendored language database and qrc')


# ---- build ----------------------------------------------------------------------------------------------------------

def find_qmake(qt):
    root = qt or os.environ.get('QT_ROOT_DIR')
    if root:
        qmake = Path(root) / 'bin' / ('qmake.exe' if os.name == 'nt' else 'qmake')
        if not qmake.exists():
            fail(f'no qmake in {qmake.parent}')
        return qmake
    found = shutil.which('qmake6') or shutil.which('qmake')
    if not found:
        fail('Qt kit not found: pass --qt <kit directory> or set QT_ROOT_DIR')
    return Path(found)


def build_environment(qmake):
    """The environment for building and running the harness: MSVC's on Windows, with the Qt kit's bin directory on PATH."""
    env = os.environ.copy()
    if os.name == 'nt' and not shutil.which('cl'):
        installer = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')) / 'Microsoft Visual Studio' / 'Installer'
        vswhere = installer / 'vswhere.exe'
        if not vswhere.exists():
            fail('vswhere.exe not found: install Visual Studio with the C++ toolset')
        installation = subprocess.run([str(vswhere), '-latest', '-products', '*', '-requires',
                                       'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                                      capture_output=True, text=True).stdout.strip().splitlines()
        if not installation:
            fail('no Visual Studio with the C++ toolset found')
        vcvars = Path(installation[0]) / 'VC' / 'Auxiliary' / 'Build' / 'vcvars64.bat'
        # vcvars64.bat calls a bare vswhere.exe
        env['PATH'] += os.pathsep + str(installer)
        vcvars_run = subprocess.run(f'"{vcvars}" >nul && set', shell=True, capture_output=True, text=True, env=env)
        if vcvars_run.returncode != 0:
            fail(f'{vcvars} failed with exit code {vcvars_run.returncode}')
        # Upper case, as os.environ has it on Windows: "Path" and "PATH" would otherwise be two entries
        env = {key.upper(): value for key, value in (line.split('=', 1) for line in vcvars_run.stdout.splitlines() if '=' in line)}
    env['PATH'] = str(qmake.parent) + os.pathsep + env.get('PATH', '')
    return env


def build(set_name, work, qt, release):
    arguments = []
    if set_name == 'kde':
        syntax_set = kde_syntax_set_dir(work)
        if not (syntax_set / 'qutepart-syntax-files.qrc').exists():
            fail('the kde set is not staged: run the stage command first')
        arguments.append('SYNTAX_SET=' + syntax_set.as_posix())
    build_project(HARNESS_PRO, work / f'build-{set_name}', qt, release, arguments)
    print(f'built {harness_executable(work, set_name)}')


def build_project(pro, build_dir, qt, release, qmake_arguments):
    qmake = find_qmake(qt)
    env = build_environment(qmake)
    build_dir.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(qmake), str(pro), 'CONFIG+=' + ('release' if release else 'debug'), *qmake_arguments],
                   cwd=build_dir, env=env, check=True)

    if os.name == 'nt':
        # Resolved here: Windows looks up a bare program name on this process's PATH, not on env's
        make_tool = shutil.which('jom', path=env['PATH']) or shutil.which('nmake', path=env['PATH'])
        if not make_tool:
            fail('neither jom nor nmake found in the build environment')
        make = [make_tool, '/nologo']
    else:
        make = ['make', f'-j{os.cpu_count() or 2}']
    subprocess.run(make, cwd=build_dir, env=env, check=True)


# ---- run: the harness over every test input, restarted past any input it stalls on ----------------------------------

def last_begun_file(stderr_path):
    last = None
    with open(stderr_path, encoding='utf-8', errors='replace') as stderr:
        for line in stderr:
            if line.startswith('BEGIN\t'):
                last = line.rstrip('\n').split('\t', 1)[1]
    return last


def harness_environment(qt):
    env = build_environment(find_qmake(qt))
    env['QT_FORCE_STDERR_LOGGING'] = '1'  # Qutepart's load warnings go to stderr, not the debugger
    env.setdefault('QT_QPA_PLATFORM', 'offscreen')  # the harness shows no window, and needs no display
    return env


def run(set_name, work, kde, qt, stall_seconds):
    executable = built_harness(work, set_name)
    input_dir, _ = kde_test_dirs(kde)
    env = harness_environment(qt)

    results = results_dir(work)
    runs_path, stalls_path = results / f'{set_name}.runs', results / f'{set_name}.stalls'
    runs_path.unlink(missing_ok=True)
    stalls, warnings = [], collections.Counter()
    resume_after = None
    started = time.monotonic()
    with tempfile.TemporaryDirectory() as temp:
        for attempt in itertools.count(1):
            stderr_path = Path(temp) / f'stderr{attempt}.txt'
            arguments = [str(executable), str(input_dir), str(runs_path)] + ([resume_after] if resume_after else [])
            with open(stderr_path, 'w') as stderr:
                process = subprocess.Popen(arguments, stderr=stderr, stdout=subprocess.DEVNULL, env=env)
            last, progress_time, stalled = None, time.monotonic(), False
            while process.poll() is None:
                time.sleep(1)
                current = last_begun_file(stderr_path)
                if current != last:
                    last, progress_time = current, time.monotonic()
                elif time.monotonic() - progress_time > stall_seconds:
                    process.kill()
                    process.wait()
                    stalled = True

            with open(stderr_path, encoding='utf-8', errors='replace') as stderr:
                warnings.update(line.rstrip('\n') for line in stderr if not line.startswith('BEGIN\t'))
            if not stalled and process.returncode == 0:
                break
            culprit = last_begun_file(stderr_path)
            if not culprit or culprit == resume_after:
                fail(f'the harness made no progress (exit code {process.returncode})')
            kind = 'STALL' if stalled else f'CRASH {process.returncode}'
            stalls.append(f'{culprit}\t{kind}')
            print(f'{kind}: {culprit}')
            resume_after = culprit

    stalls_path.write_text(''.join(line + '\n' for line in stalls), encoding='utf-8')
    with open(results / f'{set_name}.warnings', 'w', encoding='utf-8') as out:
        for warning, count in warnings.most_common():
            out.write(f'{count}\t{warning}\n')
    print(f'{set_name}: ran in {time.monotonic() - started:.0f} s, {len(stalls)} stalled or crashed, '
          f'{sum(warnings.values())} warning lines; results in {results}')


# ---- score: Qutepart's styles against KDE's reference output ---------------------------------------------------------

def default_styles_by_item(syntax_dir):
    """Per definition file, each itemData name's default style; plus, per name, the styles it has across all files."""
    item = re.compile(r'<itemData\b([^>]*)>')
    per_file, any_file = {}, collections.defaultdict(collections.Counter)
    for path in sorted(syntax_dir.glob('*.xml')):
        styles = {}
        for start_tag in item.findall(path.read_text(encoding='utf-8', errors='replace')):
            attributes = xml_attributes(start_tag)
            if 'name' in attributes and attributes.get('defStyleNum', '').startswith('ds'):
                styles[attributes['name']] = attributes['defStyleNum'][2:]
        per_file[path.name] = styles
        for name, style in styles.items():
            any_file[name][style] += 1
    return per_file, any_file


def included_definitions(syntax_dir):
    """Per definition file, the files it includes rules or contexts from ("...##Language"), itself among them,
    transitively."""
    reference = re.compile(r'##([^"<!]+?)(?=["<!])')
    # Not a reference: a keyword list takes only the words, and a keyword rule styles them with its own definition's item
    keyword_list_include = re.compile(r'<include>.*?</include>', re.DOTALL)
    file_of_language, referenced = {}, {}
    for path in sorted(syntax_dir.glob('*.xml')):
        text = path.read_text(encoding='utf-8', errors='replace')
        match = LANGUAGE_ELEMENT.search(text)
        if match:
            file_of_language[xml_attributes(match.group(1)).get('name')] = path.name
        referenced[path.name] = {html.unescape(name) for name in reference.findall(keyword_list_include.sub('', text))}

    closure = {}
    for file in referenced:
        seen, pending = {file}, [file]
        while pending:
            for language in referenced.get(pending.pop(), ()):
                included = file_of_language.get(language)
                if included and included not in seen:
                    seen.add(included)
                    pending.append(included)
        closure[file] = seen
    return closure


def read_reference(path):
    """Lines of (itemData name, text) tokens; None if the file does not parse."""
    lines, start_tag = [], re.compile(r'<([^>]*)>')
    for raw in path.read_text(encoding='utf-8').split('<br/>\n')[:-1]:
        tokens, position = [], 0
        while position < len(raw):
            match = start_tag.match(raw, position)
            if not match:
                return None
            name = match.group(1)
            end = raw.find('</' + name + '>', match.end())
            if end < 0:
                return None
            tokens.append((name, raw[match.end():end]))
            position = end + len(name) + 3
        lines.append(tokens)
    return lines


def read_runs(path):
    """Per input: the definition, its lines of runs, and whether the definition failed to load."""
    files, current = {}, None
    with open(path, encoding='utf-8', errors='replace') as runs:
        for line in runs:
            line = line.rstrip('\n')
            if line.startswith('FILE\t'):
                _, name, language, *mark = line.split('\t')
                current = files[name] = (language, [], mark == ['unloaded'])
            elif line.startswith('L'):
                current[1].append(line[1:].split())
    return files


def expand_runs(runs):
    styles = []
    for run in runs:
        length, style = run.split(':')
        styles += [style] * int(length)
    return styles


def utf16_length(text):
    return len(text.encode('utf-16-le')) // 2


class Scorer:
    def __init__(self, work, kde):
        syntax_dir = kde_syntax_set_dir(work) / 'syntax'
        if not syntax_dir.is_dir():
            fail('scoring maps KDE\'s itemData names through the kde set: run the stage command first')
        self.per_file, self.any_file = default_styles_by_item(syntax_dir)
        self.included = included_definitions(syntax_dir)
        self.input_dir, self.reference_dir = kde_test_dirs(kde)

    def style_of_item(self, language, name):
        """The style a reference item name stands for: as the chosen definition defines it, else as most do."""
        if name == 'dsNormal':
            return 'Normal'
        own = self.per_file.get(language, {})
        if name in own:
            return own[name]
        return self.any_file[name].most_common(1)[0][0] if name in self.any_file else '?'

    def styles_of_item(self, language, name):
        """Every style a reference item name can stand for: the reference names an item without its definition, which
        may be the chosen one or any it includes."""
        styles = {self.per_file[file][name] for file in self.included.get(language, {language})
                  if name in self.per_file.get(file, {})}
        return styles or {self.style_of_item(language, name)}

    def why_not_comparable(self, name, language):
        """None if the input can be compared."""
        if language == '-':
            return 'no language'
        if not (self.reference_dir / (name + '.ref')).exists():
            return 'no reference'
        return None

    def compared_lines(self, name, language, qutepart_lines):
        """Yields (line number, source text, reference tokens, reference styles, Qutepart styles) for lines whose lengths
        agree; None in place of the styles for a line whose lengths do not."""
        reference = read_reference(self.reference_dir / (name + '.ref'))
        if reference is None:
            return None
        # Must drop a BOM: KDE's test and the harness read the input without it
        source = (self.input_dir / name).read_text(encoding='utf-8-sig', errors='replace').split('\n')

        def lines():
            for index, tokens in enumerate(reference):
                qutepart_styles = expand_runs(qutepart_lines[index]) if index < len(qutepart_lines) else []
                reference_styles = []
                for item, text in tokens:
                    # Qutepart's style counts as expected when the item name can stand for it
                    candidates = {'Normal'} if item == 'dsNormal' else self.styles_of_item(language, item)
                    representative = self.style_of_item(language, item)
                    for _ in range(utf16_length(text)):
                        position = len(reference_styles)
                        actual = qutepart_styles[position] if position < len(qutepart_styles) else None
                        reference_styles.append(actual if actual in candidates else representative)
                text = source[index] if index < len(source) else ''
                units = [char for char in text for _ in range(utf16_length(char))]
                if len(reference_styles) != len(qutepart_styles) or len(units) != len(reference_styles):
                    yield index + 1, text, tokens, None, None
                else:
                    yield index + 1, units, tokens, reference_styles, qutepart_styles
        return lines()


def score(set_name, work, kde, baseline):
    scorer = Scorer(work, kde)
    results = results_dir(work)
    runs = read_runs(results / f'{set_name}.runs')
    stalls = (results / f'{set_name}.stalls').read_text(encoding='utf-8').splitlines() \
        if (results / f'{set_name}.stalls').exists() else []

    rows, totals = [], collections.Counter()
    pairs, pair_files = collections.Counter(), collections.defaultdict(collections.Counter)
    unloaded = sorted(name for name, (_, _, failed) in runs.items() if failed)
    for name, (language, qutepart_lines, _) in sorted(runs.items()):
        reason = scorer.why_not_comparable(name, language)
        if reason:
            rows.append((name, language, reason))
            continue
        lines = scorer.compared_lines(name, language, qutepart_lines)
        if lines is None:
            rows.append((name, language, 'unreadable reference'))
            continue
        counts = collections.Counter()
        for _, units, _, reference_styles, qutepart_styles in lines:
            counts['lines'] += 1
            if reference_styles is None:
                counts['skipped'] += 1
                continue
            for unit, expected, actual in zip(units, reference_styles, qutepart_styles):
                if unit.isspace():
                    continue
                counts['chars'] += 1
                if expected != actual:
                    counts['raw'] += 1
                    pairs[(expected, actual)] += 1
                    pair_files[(expected, actual)][name] += 1
                if COLOR_GROUP_OF_STYLE.get(expected, expected) != COLOR_GROUP_OF_STYLE.get(actual, actual):
                    counts['visible'] += 1
        totals.update(counts)
        rows.append((name, language, counts['chars'], counts['raw'], counts['visible'], counts['skipped'], counts['lines']))

    with open(results / f'{set_name}.scores', 'w', encoding='utf-8') as out:
        out.write('# file\tdefinition\tchars\traw mismatches\tvisible mismatches\tskipped lines\tlines\n')
        for row in rows:
            out.write('\t'.join(map(str, row)) + '\n')
    with open(results / f'{set_name}.pairs', 'w', encoding='utf-8') as out:
        out.write('# chars\treference style -> Qutepart style\tfiles with the most\n')
        for (expected, actual), count in pairs.most_common():
            worst = ' '.join(f'{file}:{n}' for file, n in pair_files[(expected, actual)].most_common(6))
            out.write(f'{count}\t{expected} -> {actual}\t{worst}\n')

    scored = [row for row in rows if len(row) > 3 and row[2] > 0]
    visible_rate = {row[0]: 100 * row[4] / row[2] for row in scored}
    buckets = collections.Counter('<1%' if rate < 1 else '1-5%' if rate < 5 else '5-20%' if rate < 20 else '>=20%'
                                  for rate in visible_rate.values())
    commit_path = kde_syntax_set_dir(work) / 'KDE_COMMIT'
    summary = [
        f'set {set_name}, KDE checkout {commit_path.read_text(encoding="utf-8") if commit_path.exists() else "unknown"}',
        f'files scored {len(scored)}, without a language {sum(1 for row in rows if row[2:] == ("no language",))}, '
        f'stalled or crashed {len(stalls)}' + (f': {", ".join(line.split(chr(9))[0] for line in stalls)}' if stalls else ''),
        f'scored as plain text because the definition failed to load {len(unloaded)}'
        + (f': {", ".join(unloaded)}' if unloaded else ''),
        f'characters {totals["chars"]}, raw mismatch {100 * totals["raw"] / max(1, totals["chars"]):.1f}%, '
        f'visible mismatch {100 * totals["visible"] / max(1, totals["chars"]):.1f}%, '
        f'lines skipped for a length mismatch {totals["skipped"]} of {totals["lines"]}',
        'files by visible mismatch: ' + ', '.join(f'{bucket}: {buckets[bucket]}' for bucket in ('<1%', '1-5%', '5-20%', '>=20%')),
        'worst files: ' + ', '.join(f'{name} {rate:.0f}%' for name, rate in
                                    sorted(visible_rate.items(), key=lambda item: -item[1])[:15]),
    ]
    if baseline:
        before = {}
        for line in Path(baseline).read_text(encoding='utf-8').splitlines():
            fields = line.split('\t')
            if not line.startswith('#') and len(fields) > 3 and int(fields[2]) > 0:
                before[fields[0]] = 100 * int(fields[4]) / int(fields[2])
        changed = sorted(((visible_rate[name] - before[name], name) for name in visible_rate.keys() & before.keys()
                          if abs(visible_rate[name] - before[name]) >= 0.05))
        summary.append(f'against {baseline}: {sum(1 for d, _ in changed if d < 0)} files better, '
                       f'{sum(1 for d, _ in changed if d > 0)} worse')
        summary += [f'  {delta:+6.1f}  {before[name]:5.1f}% -> {visible_rate[name]:5.1f}%  {name}' for delta, name in changed]
    (results / f'{set_name}.summary.txt').write_text('\n'.join(summary) + '\n', encoding='utf-8')
    print('\n'.join(summary))


# ---- diff: where one input diverges --------------------------------------------------------------------------------

def diff(set_name, work, kde, file_name, count):
    scorer = Scorer(work, kde)
    runs = read_runs(results_dir(work) / f'{set_name}.runs')
    if file_name not in runs:
        fail(f'{file_name} has no output in the {set_name} run: it stalled, or is not an input')
    language, qutepart_lines, _ = runs[file_name]
    reason = scorer.why_not_comparable(file_name, language)
    if reason:
        fail(f'{file_name} cannot be compared: {reason}')
    lines = scorer.compared_lines(file_name, language, qutepart_lines)
    if lines is None:
        fail(f'the reference output of {file_name} does not parse')
    shown = 0
    for number, units, tokens, reference_styles, qutepart_styles in lines:
        if reference_styles is None:
            continue
        if any(expected != actual for unit, expected, actual in zip(units, reference_styles, qutepart_styles)
               if not unit.isspace()):
            print(f'line {number}: {"".join(units)!r}')
            print('  KDE     :', ' '.join(f'{text!r}={item}({scorer.style_of_item(language, item)})' for item, text in tokens))
            print('  Qutepart:', ' '.join(qutepart_lines[number - 1]))
            shown += 1
            if shown == count:
                break
    if shown == 0:
        print(f'{file_name} ({language}): no diverging line')


# ---- bisect: the first line an input stalls on ----------------------------------------------------------------------

def bisect(set_name, work, kde, qt, file_name, timeout):
    executable = built_harness(work, set_name)
    input_dir, _ = kde_test_dirs(kde)
    env = harness_environment(qt)
    lines = (input_dir / file_name).read_text(encoding='utf-8', errors='replace').split('\n')
    syntax_override = input_dir / (file_name + '.syntax')

    def stalls(line_count):
        with tempfile.TemporaryDirectory() as temp:
            # The output stays out of the input directory, which the harness reads whole
            prefix_dir = Path(temp) / 'input'
            prefix_dir.mkdir()
            (prefix_dir / file_name).write_text('\n'.join(lines[:line_count]), encoding='utf-8')
            if syntax_override.exists():
                shutil.copy2(syntax_override, prefix_dir)
            process = subprocess.Popen([str(executable), str(prefix_dir), str(Path(temp) / 'out.runs')],
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
            try:
                process.wait(timeout)
                return False
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
                return True

    if not stalls(len(lines)):
        print(f'{file_name} finishes within {timeout} s')
        return
    finishes, stalls_from = 0, len(lines)
    while stalls_from - finishes > 1:
        middle = (finishes + stalls_from) // 2
        if stalls(middle):
            stalls_from = middle
        else:
            finishes = middle
    print(f'{file_name} stalls from line {stalls_from}:')
    for number in range(max(1, stalls_from - 2), stalls_from + 1):
        print(f'  {number:4}: {lines[number - 1]}')


# ---- KDE's definition data: what KDE's library reads its definitions from ------------------------------------------

def cbor(value):
    """The CBOR encoding of the value types a definition index holds."""
    def head(major_type, number):
        if number < 24:
            return bytes([major_type << 5 | number])
        for additional, size in ((24, 1), (25, 2), (26, 4), (27, 8)):
            if number < 1 << (8 * size):
                return bytes([major_type << 5 | additional]) + number.to_bytes(size, 'big')
        raise ValueError(f'{number} does not fit CBOR')

    # bool before int: a bool is an int
    if isinstance(value, bool):
        return b'\xf5' if value else b'\xf4'
    if isinstance(value, int):
        return head(0, value) if value >= 0 else head(1, -1 - value)
    if isinstance(value, str):
        encoded = value.encode('utf-8')
        return head(3, len(encoded)) + encoded
    if isinstance(value, dict):
        return head(5, len(value)) + b''.join(cbor(key) + cbor(item) for key, item in value.items())
    raise TypeError(f'no CBOR encoding for {type(value).__name__}')


def write_kde_definition_data(syntax_dir, kde, out):
    """Writes into `out` what KDE's library loads definitions with: the index of their <language> elements
    (index.katesyntax, as KDE's katehighlightingindexer writes it), a qrc that holds it beside the definitions, and the
    version header the library compiles against."""
    def as_int(text):
        # As QString::toInt: 0 for what does not parse
        try:
            return int(text)
        except ValueError:
            return 0

    def as_bool(text):
        return text == '1' or text.lower() == 'true'

    index = {}
    for attributes, file in language_headers(syntax_dir):
        entry = {name: attributes.get(name, '') for name in
                 ('name', 'alternativeNames', 'section', 'mimetype', 'extensions', 'style', 'author', 'license', 'indenter')}
        entry.update(version=as_int(attributes.get('version', '')), priority=as_int(attributes.get('priority', '')),
                     hidden=as_bool(attributes.get('hidden', '')))
        index[file] = entry

    out.mkdir(parents=True, exist_ok=True)
    (out / 'index.katesyntax').write_bytes(cbor(index))
    with open(out / 'kde-syntax-data.qrc', 'w', encoding='utf-8', newline='\n') as qrc:
        qrc.write('<!DOCTYPE RCC>\n<RCC version="1.0">\n    <qresource prefix="/org.kde.syntax-highlighting/syntax">\n'
                  '        <file>index.katesyntax</file>\n')
        for path in sorted(syntax_dir.glob('*.xml')):
            qrc.write(f'        <file alias="{path.name}">{path.as_posix()}</file>\n')
        qrc.write('    </qresource>\n</RCC>\n')

    # A definition whose kateversion is above the library's version does not load
    version = re.search(r'set\(KF_VERSION "(\d+)\.(\d+)\.(\d+)"\)', (kde / 'CMakeLists.txt').read_text(encoding='utf-8'))
    if not version:
        fail(f'no KF_VERSION in {kde / "CMakeLists.txt"}')
    major, minor, patch = version.groups()
    (out / 'ksyntaxhighlighting_version.h').write_text(
        '// Written by code-editor/tools/syntax-fidelity/fidelity.py from the checkout\'s KF_VERSION\n#pragma once\n'
        f'#define KSYNTAXHIGHLIGHTING_VERSION_STRING "{major}.{minor}.{patch}"\n'
        f'#define KSYNTAXHIGHLIGHTING_VERSION_MAJOR {major}\n#define KSYNTAXHIGHLIGHTING_VERSION_MINOR {minor}\n'
        f'#define KSYNTAXHIGHLIGHTING_VERSION_PATCH {patch}\n'
        f'#define KSYNTAXHIGHLIGHTING_VERSION (({major} << 16) | ({minor} << 8) | {patch})\n', encoding='utf-8')
    return len(index)


# ---- bench: Qutepart's and KDE's highlighting speed --------------------------------------------------------------------

def bench_executable(work, engine):
    return work / f'build-bench-{engine}' / (f'syntax_bench_{engine}' + ('.exe' if os.name == 'nt' else ''))


def run_bench(executable, arguments, env):
    """The harness's output lines, split at tabs; fails unless it ran as a release build pinned to the performance cores."""
    process = subprocess.run([str(executable), *arguments], capture_output=True, text=True, env=env)
    if process.returncode != 0:
        fail(f'{executable.name} {" ".join(arguments[:2])} failed with exit code {process.returncode}: {process.stderr.strip()}')
    lines = [line.split('\t') for line in process.stdout.splitlines()]
    conditions = next(line for line in lines if line[0] == 'CONDITIONS')
    if conditions[1] != 'release':
        fail(f'{executable.name} is a {conditions[1]} build')
    if os.name == 'nt' and conditions[2] == '0':
        fail(f'{executable.name} could not pin itself to the performance cores')
    return lines


def spread_of(values):
    """Median, minimum, maximum."""
    return statistics.median(values), min(values), max(values)


def visible_agreement(paths, runs_a, runs_b):
    """Per input: the share of non-space characters the two engines paint in the same color, as CodeEditorWidget does."""
    agreement = {}
    for path in paths:
        name = Path(path).name
        text = Path(path).read_text(encoding='utf-8', errors='replace').replace('\r\n', '\n').split('\n')
        same = total = 0
        for line, line_a, line_b in zip(text, runs_a[name][1], runs_b[name][1]):
            units = [char for char in line for _ in range(utf16_length(char))]
            for unit, style_a, style_b in zip(units, expand_runs(line_a), expand_runs(line_b)):
                if not unit.isspace():
                    total += 1
                    same += COLOR_GROUP_OF_STYLE.get(style_a, style_a) == COLOR_GROUP_OF_STYLE.get(style_b, style_b)
        agreement[name] = 100 * same / max(1, total)
    return agreement


def bench(kde, work, qt, passes, loads, inputs):
    if passes < 2 or loads < 2:
        fail('a spread needs at least 2 passes and 2 load runs')
    # Results are keyed by file name
    duplicates = [name for name, count in collections.Counter(path.name for path in inputs).items() if count > 1]
    if duplicates:
        fail(f'inputs share a file name: {", ".join(duplicates)}')
    data = work / 'bench-kde-data'
    count = write_kde_definition_data(QUTEPART_DIR / 'syntax', kde, data)
    print(f'indexed {count} vendored definitions for KDE\'s library into {data}')
    build_project(BENCH_DIR / 'bench-qutepart.pro', work / 'build-bench-qutepart', qt, True, [])
    build_project(BENCH_DIR / 'bench-kde.pro', work / 'build-bench-kde', qt, True,
                  ['KDE_SOURCES=' + kde.as_posix(), 'KDE_DATA=' + data.as_posix()])

    env = harness_environment(qt)
    results = results_dir(work)
    paths = [str(path.resolve()) for path in inputs]
    raw, highlight_times, load_times, initialize_times, languages = [], {}, {}, {}, {}
    for engine in BENCH_ENGINES:
        executable = bench_executable(work, engine)
        lines = run_bench(executable, ['highlight', str(passes), str(results / f'bench-{engine}.runs'), *paths], env)
        for _, _, name, language, _, nanoseconds in (line for line in lines if line[0] == 'HIGHLIGHT'):
            highlight_times.setdefault((engine, name), []).append(int(nanoseconds) / 1e6)
            languages[(engine, name)] = language
        raw += lines
        for path in paths:
            for _ in range(loads):
                lines = run_bench(executable, ['load', path], env)
                _, name, _, initialize, load = next(line for line in lines if line[0] == 'LOAD')
                initialize_times.setdefault(engine, []).append(int(initialize) / 1e6)
                load_times.setdefault((engine, name), []).append(int(load) / 1e6)
                raw += lines
    (results / 'bench.raw').write_text(''.join('\t'.join(line) + '\n' for line in raw), encoding='utf-8')

    names = [Path(path).name for path in paths]
    sizes = {Path(path).name: Path(path).stat().st_size for path in paths}
    agreement = visible_agreement(paths, *(read_runs(results / f'bench-{engine}.runs') for engine in BENCH_ENGINES))

    def timing(values):
        median, low, high = spread_of(values)
        return f'{median:8.1f} ({low:.1f}-{high:.1f})'

    summary = [f'{passes} timed passes, {loads} load runs per input; times in ms: median (minimum-maximum)', '',
               'Highlighting a whole document, the language loaded:',
               f'{"input":28} {"KB":>6} {"Qutepart":>22} {"KDE":>22} {"KDE/Q":>6} {"same color":>10}  language']
    totals = {engine: 0.0 for engine in BENCH_ENGINES}
    for name in names:
        medians = {engine: spread_of(highlight_times[(engine, name)])[0] for engine in BENCH_ENGINES}
        for engine in BENCH_ENGINES:
            totals[engine] += medians[engine]
        chosen = {languages[(engine, name)] for engine in BENCH_ENGINES}
        summary.append(f'{name:28} {sizes[name] / 1024:6.0f} {timing(highlight_times[("qutepart", name)]):>22} '
                       f'{timing(highlight_times[("kde", name)]):>22} {medians["kde"] / medians["qutepart"]:6.2f} '
                       f'{agreement.get(name, 0):9.1f}%  {" / ".join(sorted(chosen))}')
    summary.append(f'{"total of medians":28} {sum(sizes.values()) / 1024:6.0f} {totals["qutepart"]:8.1f}{"":14} '
                   f'{totals["kde"]:8.1f}{"":14} {totals["kde"] / totals["qutepart"]:6.2f}')
    summary += ['', 'First use, one process per run:',
                f'{"engine setup":28} {"":6} {timing(initialize_times["qutepart"]):>22} {timing(initialize_times["kde"]):>22}']
    for name in names:
        summary.append(f'{"load " + languages[("qutepart", name)]:28} {"":6} {timing(load_times[("qutepart", name)]):>22} '
                       f'{timing(load_times[("kde", name)]):>22}')
    (results / 'bench.summary.txt').write_text('\n'.join(summary) + '\n', encoding='utf-8')
    print('\n'.join(summary))


# ---- command line -------------------------------------------------------------------------------------------------

def main():
    # Input text may hold characters the console's code page lacks
    sys.stdout.reconfigure(errors='backslashreplace')
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)

    def command(name, help_text, needs_set=False, needs_kde=True, needs_qt=False):
        sub = commands.add_parser(name, help=help_text, description=help_text)
        sub.add_argument('--work', type=Path, required=True, help='directory for the staged set, builds and results')
        if needs_kde:
            sub.add_argument('--kde', type=Path, required=True, help='a checkout of KDE syntax-highlighting')
        if needs_set:
            sub.add_argument('--set', choices=SETS, required=True,
                             help='bundled: the vendored definitions; kde: the definitions of the checkout')
        if needs_qt:
            sub.add_argument('--qt', type=Path, help='Qt kit directory (default: QT_ROOT_DIR, then qmake on PATH)')
        return sub

    command('stage', 'copy the checkout\'s definitions, run KDE\'s generators, write the language database and qrc')
    command('build', 'build the harness for one set', needs_set=True, needs_kde=False, needs_qt=True) \
        .add_argument('--release', action='store_true', help='build optimized; the default is debug')
    command('run', 'highlight every test input, restarting past inputs that stall', needs_set=True, needs_qt=True) \
        .add_argument('--stall-seconds', type=int, default=30, help='seconds without progress that count as a stall')
    command('score', 'compare the run with KDE\'s reference output', needs_set=True) \
        .add_argument('--baseline', type=Path, help='an earlier .scores file to list per-file changes against')
    diff_command = command('diff', 'print the first lines of one input where Qutepart and KDE differ', needs_set=True)
    diff_command.add_argument('file', help='input file name, as in autotests/input')
    diff_command.add_argument('--lines', type=int, default=3, help='how many diverging lines to print')
    bisect_command = command('bisect', 'find the first line of an input that stalls', needs_set=True, needs_qt=True)
    bisect_command.add_argument('file', help='input file name, as in autotests/input')
    bisect_command.add_argument('--timeout', type=int, default=10, help='seconds after which a prefix counts as stalled')
    command('vendor', 'replace the vendored definitions with the checkout\'s, apply local-syntax.patch, write the '
                      'vendored language database and qrc')
    command('save-patch', 'write local-syntax.patch from how the vendored definitions differ from the staged ones, '
                          'write the vendored language database and qrc', needs_kde=False)
    everything = command('all', 'stage, then build, run and score both sets', needs_qt=True)
    everything.add_argument('--release', action='store_true', help='build optimized; the default is debug')
    everything.add_argument('--stall-seconds', type=int, default=30, help='seconds without progress that count as a stall')
    bench_command = command('bench', 'time Qutepart and KDE\'s library highlighting whole files with the vendored definitions, '
                                     'in release builds', needs_qt=True)
    bench_command.add_argument('inputs', nargs='+', type=Path, help='files to highlight')
    bench_command.add_argument('--passes', type=int, default=5, help='timed passes over all inputs, after a warm-up pass')
    bench_command.add_argument('--loads', type=int, default=3, help='processes per input that time loading its language')

    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    kde = args.kde.resolve() if getattr(args, 'kde', None) else None

    if args.command == 'stage':
        stage(kde, work)
    elif args.command == 'vendor':
        vendor(kde, work)
    elif args.command == 'save-patch':
        save_patch(work)
    elif args.command == 'build':
        build(args.set, work, args.qt, args.release)
    elif args.command == 'run':
        run(args.set, work, kde, args.qt, args.stall_seconds)
    elif args.command == 'score':
        score(args.set, work, kde, args.baseline)
    elif args.command == 'diff':
        diff(args.set, work, kde, args.file, args.lines)
    elif args.command == 'bisect':
        bisect(args.set, work, kde, args.qt, args.file, args.timeout)
    elif args.command == 'bench':
        bench(kde, work, args.qt, args.passes, args.loads, args.inputs)
    elif args.command == 'all':
        stage(kde, work)
        for set_name in SETS:
            build(set_name, work, args.qt, args.release)
            run(set_name, work, kde, args.qt, args.stall_seconds)
            score(set_name, work, kde, None)


if __name__ == '__main__':
    main()
