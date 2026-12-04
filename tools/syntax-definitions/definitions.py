#!/usr/bin/env python3
"""Refreshes the vendored KDE syntax-highlighting library and definitions from a KDE checkout, checks that the vendored
build reproduces KDE's reference output for KDE's test inputs, and tests code-editor's own definitions. README.md beside
this script explains the commands."""

import argparse
import difflib
import html
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path
from xml.etree import ElementTree

TOOL_DIR = Path(__file__).resolve().parent
HARNESS_PRO = TOOL_DIR / 'harness' / 'harness.pro'
INDEXER_PRO = TOOL_DIR / 'indexer' / 'indexer.pro'
SETS = ('bundled', 'kde')
CODE_EDITOR_DIR = TOOL_DIR.parents[1]
VENDORED_DIR = CODE_EDITOR_DIR / '3rdparty' / 'kde' / 'syntax-highlighting'
VENDORED_DATA_DIR = VENDORED_DIR / 'data'
# How the vendored definitions differ from KDE's: written by save-patch, applied by vendor
LOCAL_SYNTAX_PATCH = VENDORED_DIR / 'local-syntax.patch'
# Library sources left out of the vendored copy: the HTML and ANSI exporters, and the definition downloader, which needs Qt Network
LIBRARY_SOURCES_LEFT_OUT = ('ansihighlighter', 'htmlhighlighter', 'definitiondownloader')
# code-editor's own definitions, vendored with KDE's; tests/ holds their inputs and reference output
OWN_DEFINITIONS_DIR = CODE_EDITOR_DIR / 'syntax'
OWN_TEST_INPUT_DIR = OWN_DEFINITIONS_DIR / 'tests' / 'input'
OWN_TEST_REFERENCE_DIR = OWN_DEFINITIONS_DIR / 'tests' / 'reference'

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

def fail(message):
    sys.exit(f'error: {message}')


# ---- Paths ----------------------------------------------------------------------------------------------------------

def kde_syntax_set_dir(work):
    """The kde set: KDE's definitions, readable in source/, compressed in syntax/ with their index and qrc."""
    return work / 'kde-syntax'


def patched_syntax_dir(work):
    """The staged definitions with local-syntax.patch applied."""
    return work / 'patched' / 'syntax'


def vendored_syntax_dir(work):
    """The vendored definitions before compression: see assemble_vendored_set()."""
    return work / 'vendored' / 'syntax'


def harness_executable(work, set_name):
    name = 'syntax_definitions_harness' + ('.exe' if os.name == 'nt' else '')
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


def stage(kde, work, qt):
    out = kde_syntax_set_dir(work)
    source_dir = out / 'source'
    if out.exists():
        shutil.rmtree(out)
    source_dir.mkdir(parents=True)

    for definition in (kde / 'data' / 'syntax').glob('*.xml'):
        shutil.copy2(definition, source_dir)

    check_generator_table(kde)
    if not shutil.which('perl'):
        fail('perl is required to run KDE\'s definition generators')
    for generator, source, generated in KDE_GENERATED_DEFINITIONS:
        # Forward slashes: generate-xslt.pl finds its xslt.base.xml by the last "/" of its own path
        subprocess.run(['perl', (kde / 'data' / 'generators' / generator).as_posix(),
                        (kde / 'data' / 'syntax' / source).as_posix(), (source_dir / generated).as_posix()], check=True)

    count = compress_definitions(kde, work, qt, source_dir, out)
    commit = subprocess.run(['git', '-C', str(kde), 'rev-parse', '--short', 'HEAD'], capture_output=True, text=True)
    (out / 'KDE_COMMIT').write_text(commit.stdout.strip() if commit.returncode == 0 else 'unknown', encoding='utf-8')
    print(f'staged {count} definitions into {out}')


# ---- vendor and save-patch: refresh the vendored library and definitions ------------------------------------------

def vendor_library(kde):
    """Replaces the vendored library sources, the licenses and the version header with the checkout's."""
    target = VENDORED_DIR / 'src' / 'lib'
    shutil.rmtree(target)
    target.mkdir(parents=True)
    for source in (kde / 'src' / 'lib').iterdir():
        if source.suffix in ('.cpp', '.h', '.hpp') and source.stem not in LIBRARY_SOURCES_LEFT_OUT:
            shutil.copy2(source, target)

    licenses = VENDORED_DIR / 'LICENSES'
    shutil.rmtree(licenses)
    shutil.copytree(kde / 'LICENSES', licenses)

    # A definition whose kateversion is above the library's version does not load
    version = re.search(r'set\(KF_VERSION "(\d+)\.(\d+)\.(\d+)"\)', (kde / 'CMakeLists.txt').read_text(encoding='utf-8'))
    if not version:
        fail(f'no KF_VERSION in {kde / "CMakeLists.txt"}')
    major, minor, patch = version.groups()
    with open(VENDORED_DIR / 'shims' / 'ksyntaxhighlighting_version.h', 'w', encoding='utf-8', newline='\n') as out:
        out.write('// Written by code-editor/tools/syntax-definitions/definitions.py from the KDE checkout\'s KF_VERSION\n#pragma once\n'
                  f'#define KSYNTAXHIGHLIGHTING_VERSION_STRING "{major}.{minor}.{patch}"\n'
                  f'#define KSYNTAXHIGHLIGHTING_VERSION_MAJOR {major}\n#define KSYNTAXHIGHLIGHTING_VERSION_MINOR {minor}\n'
                  f'#define KSYNTAXHIGHLIGHTING_VERSION_PATCH {patch}\n'
                  f'#define KSYNTAXHIGHLIGHTING_VERSION (({major} << 16) | ({minor} << 8) | {patch})\n')


def vendor(kde, work, qt):
    stage(kde, work, qt)
    vendor_library(kde)
    patched = patched_syntax_dir(work)
    if patched.parent.exists():
        shutil.rmtree(patched.parent)
    shutil.copytree(kde_syntax_set_dir(work) / 'source', patched)

    if LOCAL_SYNTAX_PATCH.exists():
        # The patch's paths are syntax/<file>
        # The ceiling keeps git outside any repository the work directory is in: there, git apply skips the paths outside the
        # current directory and succeeds
        env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(patched.parent.parent))
        if subprocess.run(['git', 'apply', str(LOCAL_SYNTAX_PATCH)], cwd=patched.parent, env=env).returncode != 0:
            fail(f'{LOCAL_SYNTAX_PATCH.name} does not apply to the new definitions: redo the local edits listed in LOCAL_CHANGES.md '
                 f'by hand in {patched}, then run save-patch')

    count = compress_definitions(kde, work, qt, assemble_vendored_set(work), VENDORED_DATA_DIR)
    commit = (kde_syntax_set_dir(work) / 'KDE_COMMIT').read_text(encoding='utf-8')
    print(f'vendored the library and {count} definitions of KDE syntax-highlighting {commit} into {VENDORED_DIR}')


def save_patch(kde, work, qt):
    staged = kde_syntax_set_dir(work) / 'source'
    patched = patched_syntax_dir(work)
    if not staged.is_dir() or not patched.is_dir():
        fail('no staged or patched set: run vendor first, so that the staged set is the one the vendored definitions came from')
    staged_names = {path.name for path in staged.glob('*.xml')}
    patched_names = {path.name for path in patched.glob('*.xml')}
    if staged_names != patched_names:
        fail(f'the patched and staged definitions differ in files: {sorted(staged_names ^ patched_names)}')

    patch = []
    for name in sorted(patched_names):
        before, after = ((directory / name).read_text(encoding='utf-8') for directory in (staged, patched))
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
    count = compress_definitions(kde, work, qt, assemble_vendored_set(work), VENDORED_DATA_DIR)
    print(f'vendored {count} definitions into {VENDORED_DATA_DIR}')


def license_statements(path, language):
    """A definition's license attribute and the SPDX-License-Identifier lines before its <language> element."""
    text = path.read_text(encoding='utf-8')
    prologue = text[:text.find('<language')]
    identifiers = [identifier.removesuffix('-->').strip() for identifier in re.findall(r'SPDX-License-Identifier:(.*)', prologue)]
    return [language.get('license', ''), *identifiers]


def is_gpl_only(license_statement):
    """Whether a license statement names the GPL, not the LGPL, and no other license: "GPL,BSD" offers BSD, while
    "GPL-2.0-or-later" offers only the GPL. A license not named here does not count as an alternative."""
    if not re.search(r'(?<!L)GPL', license_statement, re.IGNORECASE):
        return False
    # Not after a letter, so that "Smith" holds no MIT; "GPL_OR_BSD" still offers BSD
    return not re.search(r'(?<![A-Za-z])(?:LGPL|MIT|BSD|Apache|MPL|zlib|ISC|WTFPL|Artistic|CC0|Public Domain|Unlicense|X11|Expat)',
                         license_statement, re.IGNORECASE)


def referenced_languages(language):
    """The languages a definition switches to, includes rules from or includes keywords from: what follows ## in a context
    reference, each part of a chain such as #pop!Context##Language, and in a keyword list's <include>."""
    references = [value for element in language.iter() for name, value in element.attrib.items()
                  if name in ('context', 'fallthroughContext', 'lineEndContext', 'lineEmptyContext')]
    references += [element.text or '' for element in language.iter('include')]
    return {part.split('##', 1)[1] for reference in references for part in reference.split('!') if '##' in part}


def assemble_vendored_set(work):
    """Writes the vendored definitions before compression: the patched ones except those licensed under the GPL alone, which
    an Apache-2.0 application cannot ship, plus code-editor's own. Fails when an own definition defines a language a KDE one
    still defines, or when a definition references a language the set lacks."""
    out = vendored_syntax_dir(work)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    own_languages = {}
    for path in OWN_DEFINITIONS_DIR.glob('*.xml'):
        name = ElementTree.parse(path).getroot().get('name')
        if name in own_languages:
            fail(f'{own_languages[name]} and {path} both define {name}')
        own_languages[name] = path
    left_out = []
    for path in patched_syntax_dir(work).glob('*.xml'):
        language = ElementTree.parse(path).getroot()
        if any(is_gpl_only(statement) for statement in license_statements(path, language)):
            left_out.append(path.name)
            continue
        if language.get('name') in own_languages:
            fail(f'{own_languages[language.get("name")]} and KDE\'s {path.name} both define {language.get("name")}: keep one of them')
        shutil.copy2(path, out)
    for path in own_languages.values():
        if (out / path.name).exists():
            fail(f'{path} has the file name of KDE\'s {path.name}, which defines another language')
        shutil.copy2(path, out)

    languages = {path.name: ElementTree.parse(path).getroot() for path in out.glob('*.xml')}
    defined = {language.get('name') for language in languages.values()}
    unresolved = sorted(f'{name}: {referenced}' for name, language in languages.items()
                        for referenced in referenced_languages(language) - defined)
    if unresolved:
        fail('definitions reference languages the vendored set lacks; local-syntax.patch removes such references:\n  ' +
             '\n  '.join(unresolved))
    print(f'left out {len(left_out)} definitions licensed under the GPL alone: {", ".join(sorted(left_out))}')
    return out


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
        if not (syntax_set / 'syntax-data.qrc').exists():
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


# ---- run, compare and diff: the harness's output against KDE's reference output ----------------------------------

def output_dir(work, set_name):
    return work / f'output-{set_name}'


def run_environment(qt):
    """The environment for running a program built against the Qt kit."""
    env = os.environ.copy()
    env['PATH'] = str(find_qmake(qt).parent) + os.pathsep + env.get('PATH', '')
    env['QT_FORCE_STDERR_LOGGING'] = '1'  # on Windows, Qt logs to the debugger otherwise
    return env


def run(set_name, work, kde, qt):
    """Highlights every test input as KDE's test does, into <input>.ref files, and records each input's definition."""
    executable = built_harness(work, set_name)
    input_dir, _ = kde_test_dirs(kde)
    out = output_dir(work, set_name)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    process = subprocess.run([str(executable), str(input_dir), str(out)], capture_output=True, text=True, encoding='utf-8',
                             errors='replace', env=run_environment(qt))
    if process.returncode != 0:
        fail(f'the harness failed with exit code {process.returncode}: {process.stderr.strip()}')
    (out / 'definitions.txt').write_text(process.stdout, encoding='utf-8')
    (results_dir(work) / f'{set_name}.warnings').write_text(process.stderr, encoding='utf-8')
    print(f'{set_name}: highlighted into {out}, {len(process.stderr.splitlines())} warning lines')


def output_and_reference_lines(set_name, work, kde, name):
    _, reference_dir = kde_test_dirs(kde)
    # The checkout's line endings depend on git's autocrlf; the harness writes LF
    return [(path.read_bytes().replace(b'\r\n', b'\n').decode('utf-8', errors='replace').split('\n') if path.exists() else None)
            for path in (output_dir(work, set_name) / f'{name}.ref', reference_dir / f'{name}.ref')]


def first_differing_line(output, reference):
    return next((number for number, (a, b) in enumerate(zip(output, reference), 1) if a != b), min(len(output), len(reference)) + 1)


def compare(set_name, work, kde):
    out = output_dir(work, set_name)
    if not (out / 'definitions.txt').exists():
        fail(f'no output of the {set_name} set: run the run command first')
    definitions = dict(line.split('\t', 1) for line in (out / 'definitions.txt').read_text(encoding='utf-8').splitlines())

    identical, differing, without_definition, without_reference = [], [], [], []
    for name, definition in sorted(definitions.items()):
        if definition == '-':
            without_definition.append(name)
            continue
        output, reference = output_and_reference_lines(set_name, work, kde, name)
        if reference is None:
            without_reference.append(name)
        elif output == reference:
            identical.append(name)
        else:
            differing.append(f'{name} ({definition}) from line {first_differing_line(output, reference)}')

    commit_path = kde_syntax_set_dir(work) / 'KDE_COMMIT'
    summary = [f'set {set_name}, KDE checkout {commit_path.read_text(encoding="utf-8") if commit_path.exists() else "unknown"}',
               f'identical to the reference: {len(identical)} of {len(definitions)} inputs',
               f'differing: {len(differing)}' + ''.join(f'\n  {entry}' for entry in differing),
               f'without a definition: {len(without_definition)}' + (f': {", ".join(without_definition)}' if without_definition else ''),
               f'without a reference: {len(without_reference)}' + (f': {", ".join(without_reference)}' if without_reference else '')]
    (results_dir(work) / f'{set_name}.summary.txt').write_text('\n'.join(summary) + '\n', encoding='utf-8')
    print('\n'.join(summary))


def diff(set_name, work, kde, name, count):
    output, reference = output_and_reference_lines(set_name, work, kde, name)
    if output is None or reference is None:
        fail(f'{name} has no {"output" if output is None else "reference"}: it has no definition, or is not an input')
    shown = 0
    for number, (produced, expected) in enumerate(zip(output, reference), 1):
        if produced != expected:
            print(f'line {number}:\n  KDE : {expected}\n  ours: {produced}')
            shown += 1
            if shown == count:
                return
    if len(output) != len(reference):
        print(f'line counts differ: KDE {len(reference)}, ours {len(output)}')
    elif shown == 0:
        print(f'{name}: identical to the reference')


def check_own(work, qt, update):
    """Highlights the test inputs of code-editor's own definitions with the bundled set and compares the output with their
    reference output, or with update, makes the output the reference."""
    executable = built_harness(work, 'bundled')
    out = work / 'output-own'
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    process = subprocess.run([str(executable), str(OWN_TEST_INPUT_DIR), str(out)], capture_output=True, text=True, encoding='utf-8',
                             errors='replace', env=run_environment(qt))
    if process.returncode != 0:
        fail(f'the harness failed with exit code {process.returncode}: {process.stderr.strip()}')
    if process.stderr.strip():
        print(f'library warnings:\n{process.stderr.strip()}')

    definitions = dict(line.split('\t', 1) for line in process.stdout.splitlines())
    without_definition = sorted(name for name, definition in definitions.items() if definition == '-')
    if without_definition:
        fail(f'no definition highlights {", ".join(without_definition)}: give the input a known extension or a .syntax file')
    if update:
        shutil.rmtree(OWN_TEST_REFERENCE_DIR, ignore_errors=True)
        shutil.copytree(out, OWN_TEST_REFERENCE_DIR)
        print(f'wrote the reference output of {len(definitions)} inputs into {OWN_TEST_REFERENCE_DIR}')
        return
    differing = []
    for name in sorted(definitions):
        output, reference = ((directory / f'{name}.ref').read_bytes() if (directory / f'{name}.ref').exists() else None
                             for directory in (out, OWN_TEST_REFERENCE_DIR))
        if output != reference:
            differing.append(name)
    if differing:
        fail(f'differing from the reference: {", ".join(differing)}; the output is in {out}')
    orphans = sorted({path.name for path in OWN_TEST_REFERENCE_DIR.glob('*.ref')} - {f'{name}.ref' for name in definitions})
    if orphans:
        fail(f'references without an input: {", ".join(orphans)}; run check-own --update')
    print(f'own definitions: {len(definitions)} inputs identical to the reference')


# ---- compression: KDE's definition data, as KDE's build makes it ------------------------------------------------------

def build_indexer(kde, work, qt):
    build_dir = work / 'build-indexer'
    build_project(INDEXER_PRO, build_dir, qt, False, ['KDE_SOURCES=' + kde.as_posix()])
    return build_dir / ('katehighlightingindexer' + ('.exe' if os.name == 'nt' else ''))


def compress_definitions(kde, work, qt, source_dir, data_dir):
    """Runs KDE's katehighlightingindexer over the readable definitions of source_dir, as KDE's build does: it checks them,
    writes them compressed into data_dir/syntax, and writes their index, data_dir/index.katesyntax. Then writes
    data_dir/syntax-data.qrc, which holds both."""
    indexer = build_indexer(kde, work, qt)
    syntax_dir = data_dir / 'syntax'
    if syntax_dir.exists():
        shutil.rmtree(syntax_dir)
    syntax_dir.mkdir(parents=True)

    listing = work / 'indexer-listing.qrc'
    listing.write_text('<RCC>' + ''.join(f'<file>{html.escape(str(path), quote=False)}</file>'
                                         for path in sorted(source_dir.glob('*.xml'))) + '</RCC>', encoding='utf-8')
    # Without Xerces the indexer does not validate against the schema, but takes its path
    process = subprocess.run([str(indexer), str(data_dir / 'index.katesyntax'), str(kde / 'data' / 'schema' / 'language.xsd'),
                              str(listing), str(syntax_dir)], capture_output=True, text=True, encoding='utf-8', errors='replace',
                             env=run_environment(qt))
    if process.returncode != 0:
        fail(f'KDE\'s indexer rejected the definitions of {source_dir} (exit code {process.returncode}):\n{process.stderr.strip()}')

    definitions = sorted(path.name for path in syntax_dir.glob('*.xml'))
    with open(data_dir / 'syntax-data.qrc', 'w', encoding='utf-8', newline='\n') as qrc:
        qrc.write('<!DOCTYPE RCC>\n<RCC version="1.0">\n    <qresource prefix="/org.kde.syntax-highlighting/syntax">\n'
                  '        <file>index.katesyntax</file>\n')
        for name in definitions:
            qrc.write(f'        <file alias="{name}">syntax/{name}</file>\n')
        qrc.write('    </qresource>\n</RCC>\n')
    return len(definitions)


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

    command('stage', 'copy the checkout\'s definitions, run KDE\'s generators, compress and index the definitions with KDE\'s '
                     'indexer', needs_qt=True)
    command('build', 'build the harness for one set', needs_set=True, needs_kde=False, needs_qt=True) \
        .add_argument('--release', action='store_true', help='build optimized; the default is debug')
    command('run', 'highlight every test input as KDE\'s test does', needs_set=True, needs_qt=True)
    command('compare', 'compare the run with KDE\'s reference output', needs_set=True)
    diff_command = command('diff', 'print the first lines of one input where the run and KDE\'s reference differ', needs_set=True)
    diff_command.add_argument('file', help='input file name, as in autotests/input')
    diff_command.add_argument('--lines', type=int, default=3, help='how many differing lines to print')
    command('vendor', 'replace the vendored library and definitions with the checkout\'s: the definitions with '
                      'local-syntax.patch applied, without those licensed under the GPL alone, plus code-editor\'s own, '
                      'compressed and indexed', needs_qt=True)
    command('save-patch', 'write local-syntax.patch from how the patched definitions differ from the staged ones, and vendor '
                          'the patched definitions, without those licensed under the GPL alone, plus code-editor\'s own',
            needs_qt=True)
    command('check-own', 'compare the bundled set\'s output for the test inputs of code-editor\'s own definitions with their '
                         'reference output', needs_kde=False, needs_qt=True) \
        .add_argument('--update', action='store_true', help='make the output the reference')
    command('all', 'stage, then build, run and compare both sets, and check code-editor\'s own definitions', needs_qt=True) \
        .add_argument('--release', action='store_true', help='build optimized; the default is debug')

    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    kde = args.kde.resolve() if getattr(args, 'kde', None) else None

    if args.command == 'stage':
        stage(kde, work, args.qt)
    elif args.command == 'vendor':
        vendor(kde, work, args.qt)
    elif args.command == 'save-patch':
        save_patch(kde, work, args.qt)
    elif args.command == 'build':
        build(args.set, work, args.qt, args.release)
    elif args.command == 'run':
        run(args.set, work, kde, args.qt)
    elif args.command == 'compare':
        compare(args.set, work, kde)
    elif args.command == 'diff':
        diff(args.set, work, kde, args.file, args.lines)
    elif args.command == 'check-own':
        check_own(work, args.qt, args.update)
    elif args.command == 'all':
        stage(kde, work, args.qt)
        for set_name in SETS:
            build(set_name, work, args.qt, args.release)
            run(set_name, work, kde, args.qt)
            compare(set_name, work, kde)
        check_own(work, args.qt, False)


if __name__ == '__main__':
    main()
