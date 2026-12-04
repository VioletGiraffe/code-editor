#include "textfileeditor.h"
#include "codeeditorwidget.h"


// Submodule includes
#include "dialogs/messagedialog.h"
#include "widgets/cfindbar.h"
#include "widgets/searchinterfaces.h"


DISABLE_COMPILER_WARNINGS
#include <QAction>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMimeDatabase>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QStatusBar>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>
RESTORE_COMPILER_WARNINGS

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace {

QByteArray hashOf(const QByteArray& bytes)
{
	return QCryptographicHash::hash(bytes, QCryptographicHash::Sha1);
}

// nullopt where the file does not exist
std::expected<std::optional<QByteArray>, QString> readFile(const QString& path)
{
	const QFileInfo info{ path };
	if (!info.exists())
		return std::optional<QByteArray>{};
	if (!info.isFile())
		return std::unexpected{ TextFileEditor::tr("%1 is not a file.").arg(QDir::toNativeSeparators(path)) };
	if (info.size() > TextFileEditor::maxFileSize)
	{
		const QLocale locale;
		return std::unexpected{ TextFileEditor::tr("The file is too large to edit: %1, over the %2 limit.")
			.arg(locale.formattedDataSize(info.size()), locale.formattedDataSize(TextFileEditor::maxFileSize)) };
	}

	QFile file{ path };
	if (!file.open(QIODevice::ReadOnly))
		return std::unexpected{ TextFileEditor::tr("%1 could not be read: %2").arg(QDir::toNativeSeparators(path), file.errorString()) };
	return std::optional<QByteArray>{ file.readAll() };
}

// The menu label of an entry of editorEncodings()
QString encodingLabel(const EditorEncoding& encoding)
{
	return encodingDisplayName(encoding.encoding, encoding.byteOrderMark);
}

// An entry of editorEncodings(); nullopt where the user cancels
std::optional<EditorEncoding> askForEncoding(QWidget* dialogParent, const QString& reason)
{
	QStringList labels;
	for (const EditorEncoding& encoding : editorEncodings())
		labels << (encoding.group.isEmpty() ? encodingLabel(encoding) : encoding.group + QStringLiteral(": ") + encodingLabel(encoding));

	bool chosen = false;
	const QString label = QInputDialog::getItem(dialogParent, TextFileEditor::tr("Choose the Encoding"),
		reason + QStringLiteral("\n\n") + TextFileEditor::tr("Open the file as:"), labels, 0, false, &chosen);
	if (!chosen)
		return {};
	return editorEncodings()[static_cast<size_t>(labels.indexOf(label))];
}

QString lineEndingMenuLabel(LineEnding ending)
{
	switch (ending)
	{
	case LineEnding::LF:
		return TextFileEditor::tr("LF (Unix and macOS)");
	case LineEnding::CRLF:
		return TextFileEditor::tr("CRLF (Windows)");
	case LineEnding::CR:
		return TextFileEditor::tr("CR (classic Mac OS)");
	}
	return {};
}

QString lineEndingStatusLabel(LineEnding ending)
{
	switch (ending)
	{
	case LineEnding::LF:
		return QStringLiteral("LF");
	case LineEnding::CRLF:
		return QStringLiteral("CRLF");
	case LineEnding::CR:
		return QStringLiteral("CR");
	}
	return {};
}

// Checks the entries matching `format` in a menu buildEncodingMenu() built, its submenus included
void checkMatchingEncodings(const QMenu& menu, const TextFileFormat& format)
{
	for (QAction* action : menu.actions())
	{
		if (const QMenu* submenu = action->menu())
			checkMatchingEncodings(*submenu, format);
		else if (action->isCheckable())
		{
			const EditorEncoding& encoding = editorEncodings()[action->data().toULongLong()];
			action->setChecked(encoding.byteOrderMark == format.byteOrderMark && encoding.encoding.compare(format.encoding, Qt::CaseInsensitive) == 0);
		}
	}
}

} // namespace

// Outside any namespace: Q_INIT_RESOURCE declares the registration function in the scope it is used in
static void registerResources()
{
	Q_INIT_RESOURCE(code_editor_resources);
}

static QString g_iconFile; // empty: the default icon

void TextFileEditor::setIconFile(const QString& path)
{
	g_iconFile = path;
}

TextFileEditor::TextFileEditor(const QString& findSettingsKey, QWidget* parent) :
	QWidget{ parent }
{
	registerResources();
	setWindowIcon(QIcon{ g_iconFile.isEmpty() ? QStringLiteral(":/code-editor/editor-icon.svg") : g_iconFile });

	_editor = new CodeEditorWidget;
	setFocusProxy(_editor);

	_findBar = new CFindBar{ CFindBar::Keys{ .find = QKeySequence::Find, .findNext = QKeySequence::FindNext, .findPrevious = QKeySequence::FindPrevious },
		findSettingsKey };
	_findBar->setSearchInterface(std::make_unique<CTextEditSearchInterface<QPlainTextEdit>>(*_editor));

	_diskChangeBar = new QFrame;
	_diskChangeBar->setFrameShape(QFrame::StyledPanel);
	_diskChangeLabel = new QLabel;
	_diskChangeLabel->setWordWrap(true);
	_reloadButton = new QPushButton{ tr("&Reload") };
	_dismissButton = new QPushButton;
	auto* barLayout = new QHBoxLayout{ _diskChangeBar };
	barLayout->addWidget(_diskChangeLabel, 1);
	barLayout->addWidget(_reloadButton);
	barLayout->addWidget(_dismissButton);
	_diskChangeBar->hide();
	connect(_reloadButton, &QPushButton::clicked, this, &TextFileEditor::reloadFromDisk);
	connect(_dismissButton, &QPushButton::clicked, _diskChangeBar, &QWidget::hide);

	_statusLabel = new QLabel;
	auto* statusBar = new QStatusBar;
	statusBar->setSizeGripEnabled(false);
	statusBar->addPermanentWidget(_statusLabel);

	auto* layout = new QVBoxLayout{ this };
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	layout->addWidget(_diskChangeBar);
	layout->addWidget(_editor, 1);
	layout->addWidget(_findBar);
	layout->addWidget(statusBar);

	_watcher = new QFileSystemWatcher{ this };
	connect(_watcher, &QFileSystemWatcher::fileChanged, this, &TextFileEditor::onFileChanged);
	connect(_watcher, &QFileSystemWatcher::directoryChanged, this, &TextFileEditor::onFileChanged);

	QTextDocument* const document = _editor->document();
	connect(document, &QTextDocument::modificationChanged, this, &TextFileEditor::modificationChanged);
	connect(document, &QTextDocument::contentsChange, this, [this](int /*position*/, int charsRemoved, int charsAdded) {
		// The match count and the highlights describe the text before the edit
		if (charsRemoved != 0 || charsAdded != 0)
			_findBar->clearStatus();
	});
	connect(_editor, &QPlainTextEdit::cursorPositionChanged, this, &TextFileEditor::updateStatus);

	buildActions();
	updateStatus();
}

TextFileEditor::~TextFileEditor() = default;

bool TextFileEditor::open(const QString& path, QWidget* dialogParent, const QString& encoding)
{
	const QString title = tr("Cannot Open the File");
	const std::expected<std::optional<QByteArray>, QString> bytes = readFile(path);
	if (!bytes)
	{
		MessageDialog::notice(dialogParent, title, bytes.error(), {});
		return false;
	}

	QString usedEncoding = encoding;
	std::expected<DecodedTextFile, TextDecodingError> decoded = *bytes ? decodeTextFile(**bytes, encoding) : DecodedTextFile{};
	if (!decoded && decoded.error().kind == TextDecodingError::Kind::InvalidText && encoding.isEmpty())
	{
		const std::optional<EditorEncoding> chosen = askForEncoding(dialogParent, decoded.error().message);
		if (!chosen)
			return false;

		usedEncoding = chosen->encoding;
		decoded = decodeTextFile(**bytes, usedEncoding);
	}
	if (!decoded)
	{
		MessageDialog::notice(dialogParent, title, decoded.error().message, {});
		return false;
	}

	_path = path;
	_openedEncoding = usedEncoding;
	_mimeType = QMimeDatabase{}.mimeTypeForFileNameAndData(path, bytes->value_or(QByteArray{})).name();
	showDecodedText(std::move(*decoded), *bytes ? &**bytes : nullptr, false);
	return true;
}

bool TextFileEditor::isModified() const
{
	return _editor->document()->isModified();
}

bool TextFileEditor::save()
{
	return write(_format);
}

bool TextFileEditor::resolveUnsavedChanges()
{
	if (!isModified())
		return true;

	const std::optional<int> choice = MessageDialog::question(this, tr("Unsaved Changes"),
		tr("Save the changes to %1?").arg(QFileInfo{ _path }.fileName()), { tr("&Save"), tr("&Discard") });
	if (!choice)
		return false;
	return *choice == 1 || save();
}

void TextFileEditor::setEditorFont(const QFont& font)
{
	_editor->setFont(font);
}

void TextFileEditor::setTabWidth(int characters)
{
	_editor->setTabWidth(characters);
}

QList<QAction*> TextFileEditor::fileActions() const
{
	return { _saveAction, _saveWithEncodingMenu->menuAction(), _reopenWithEncodingMenu->menuAction(), _lineEndingMenu->menuAction() };
}

QList<QAction*> TextFileEditor::editActions() const
{
	return _editActions;
}

void TextFileEditor::buildActions()
{
	_saveAction = new QAction{ tr("&Save"), this };
	_saveAction->setShortcut(QKeySequence::Save);
	connect(_saveAction, &QAction::triggered, this, [this] { save(); });

	_saveWithEncodingMenu = buildEncodingMenu(tr("Save with &Encoding"), &TextFileEditor::saveWithEncoding);
	_reopenWithEncodingMenu = buildEncodingMenu(tr("Re&open with Encoding"), &TextFileEditor::reopenWithEncoding);

	_lineEndingMenu = new QMenu{ tr("&Line Endings"), this };
	for (const LineEnding ending : { LineEnding::LF, LineEnding::CRLF, LineEnding::CR })
	{
		QAction* const action = _lineEndingMenu->addAction(lineEndingMenuLabel(ending), this, [this, ending] { setLineEnding(ending); });
		action->setCheckable(true);
		action->setData(static_cast<int>(ending));
	}
	connect(_lineEndingMenu, &QMenu::aboutToShow, this, &TextFileEditor::updateMenuChecks);

	const auto addEditAction = [this](const QString& text, const QKeySequence& shortcut, void (QPlainTextEdit::*slot)()) {
		auto* const action = new QAction{ text, this };
		action->setShortcut(shortcut);
		connect(action, &QAction::triggered, _editor, slot);
		_editActions.push_back(action);
		return action;
	};
	const auto addSeparator = [this] {
		auto* const separator = new QAction{ this };
		separator->setSeparator(true);
		_editActions.push_back(separator);
	};

	QAction* const undo = addEditAction(tr("&Undo"), QKeySequence::Undo, &QPlainTextEdit::undo);
	QAction* const redo = addEditAction(tr("&Redo"), QKeySequence::Redo, &QPlainTextEdit::redo);
	addSeparator();
	QAction* const cut = addEditAction(tr("Cu&t"), QKeySequence::Cut, &QPlainTextEdit::cut);
	QAction* const copy = addEditAction(tr("&Copy"), QKeySequence::Copy, &QPlainTextEdit::copy);
	addEditAction(tr("&Paste"), QKeySequence::Paste, &QPlainTextEdit::paste);
	addEditAction(tr("Select &All"), QKeySequence::SelectAll, &QPlainTextEdit::selectAll);
	for (QAction* const action : { undo, redo, cut, copy })
		action->setEnabled(false);
	connect(_editor, &QPlainTextEdit::undoAvailable, undo, &QAction::setEnabled);
	connect(_editor, &QPlainTextEdit::redoAvailable, redo, &QAction::setEnabled);
	connect(_editor, &QPlainTextEdit::copyAvailable, cut, &QAction::setEnabled);
	connect(_editor, &QPlainTextEdit::copyAvailable, copy, &QAction::setEnabled);
	addSeparator();
	_editActions += _findBar->findActions();
	addSeparator();
	auto* const goToLineAction = new QAction{ tr("&Go to Line..."), this };
	// Ctrl+G is Find Next on macOS and GNOME
	const QKeySequence ctrlG{ Qt::CTRL | Qt::Key_G };
	const QList<QAction*> findActions = _findBar->findActions();
	const bool findUsesCtrlG = std::ranges::any_of(findActions, [&ctrlG](const QAction* action) { return action->shortcuts().contains(ctrlG); });
	goToLineAction->setShortcut(findUsesCtrlG ? QKeySequence{ Qt::CTRL | Qt::Key_L } : ctrlG);
	connect(goToLineAction, &QAction::triggered, this, &TextFileEditor::goToLine);
	_editActions.push_back(goToLineAction);

	_lineWrapAction = new QAction{ tr("&Wrap Lines"), this };
	_lineWrapAction->setCheckable(true);
	connect(_lineWrapAction, &QAction::toggled, this, [this](bool wrap) {
		_editor->setLineWrapMode(wrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
	});
	_lineWrapAction->setChecked(true); // through the handler above, so the editor and the action agree
}

QMenu* TextFileEditor::buildEncodingMenu(const QString& title, void (TextFileEditor::*onChosen)(const EditorEncoding&))
{
	auto* const menu = new QMenu{ title, this };
	QMenu* groupMenu = nullptr;
	const std::vector<EditorEncoding>& encodings = editorEncodings();
	for (size_t i = 0; i < encodings.size(); ++i)
	{
		const EditorEncoding& encoding = encodings[i];
		QMenu* target = menu;
		if (!encoding.group.isEmpty())
		{
			if (!groupMenu)
				menu->addSeparator();
			if (!groupMenu || groupMenu->title() != encoding.group)
				groupMenu = menu->addMenu(encoding.group);
			target = groupMenu;
		}

		QAction* const action = target->addAction(encodingLabel(encoding), this, [this, onChosen, encoding] { (this->*onChosen)(encoding); });
		action->setCheckable(true);
		action->setData(static_cast<qulonglong>(i));
	}
	connect(menu, &QMenu::aboutToShow, this, &TextFileEditor::updateMenuChecks);
	return menu;
}

void TextFileEditor::showDecodedText(DecodedTextFile decoded, const QByteArray* diskBytes, bool keepPosition)
{
	const int position = _editor->textCursor().position();
	const int verticalScroll = _editor->verticalScrollBar()->value();
	const int horizontalScroll = _editor->horizontalScrollBar()->value();

	_format = decoded.format;
	_diskHash = diskBytes ? hashOf(*diskBytes) : QByteArray{};
	_editor->setSourceText(decoded.text, _mimeType, _path);
	// Explicit: QPlainTextEdit::setPlainText() is not documented to clear the flag
	_editor->document()->setModified(false);

	if (keepPosition)
	{
		QTextCursor cursor = _editor->textCursor();
		// characterCount() counts the separator after the last block
		cursor.setPosition(std::min(position, _editor->document()->characterCount() - 1));
		_editor->setTextCursor(cursor);
		_editor->verticalScrollBar()->setValue(verticalScroll);
		_editor->horizontalScrollBar()->setValue(horizontalScroll);
	}

	_diskChangeBar->hide();
	watchFile();
	updateStatus();
}

bool TextFileEditor::write(const TextFileFormat& format)
{
	const QString title = tr("Cannot Save the File");
	const std::expected<QByteArray, QString> bytes = encodeTextFile(_editor->sourceText(), format);
	if (!bytes)
	{
		MessageDialog::notice(this, title, bytes.error(), {});
		return false;
	}

	QSaveFile file{ _path };
	// Writes in place where the directory does not allow creating the temporary file beside it
	file.setDirectWriteFallback(true);
	if (!file.open(QIODevice::WriteOnly) || file.write(*bytes) != bytes->size() || !file.commit())
	{
		MessageDialog::notice(this, title, tr("%1 could not be written: %2").arg(QDir::toNativeSeparators(_path), file.errorString()), {});
		return false;
	}

	_format = format;
	_diskHash = hashOf(*bytes);
	_editor->document()->setModified(false);
	_diskChangeBar->hide();
	watchFile();
	updateStatus();
	return true;
}

void TextFileEditor::saveWithEncoding(const EditorEncoding& encoding)
{
	TextFileFormat format = _format;
	format.encoding = encoding.encoding;
	format.byteOrderMark = encoding.byteOrderMark;
	if (write(format))
		_openedEncoding = encoding.encoding;
}

void TextFileEditor::reopenWithEncoding(const EditorEncoding& encoding)
{
	if (isModified() && !MessageDialog::question(this, tr("Reopen with Encoding"), tr("Reopening discards the unsaved changes."), { tr("&Discard and Reopen") }))
		return;

	const QString title = tr("Cannot Reopen the File");
	const std::expected<std::optional<QByteArray>, QString> bytes = readFile(_path);
	if (!bytes || !*bytes)
	{
		MessageDialog::notice(this, title, bytes ? tr("The file does not exist on disk.") : bytes.error(), {});
		return;
	}

	std::expected<DecodedTextFile, TextDecodingError> decoded = decodeTextFile(**bytes, encoding.encoding);
	if (!decoded)
	{
		MessageDialog::notice(this, title, decoded.error().message, {});
		return;
	}

	_openedEncoding = encoding.encoding;
	showDecodedText(std::move(*decoded), &**bytes, true);
}

void TextFileEditor::setLineEnding(LineEnding ending)
{
	if (ending == _format.lineEnding)
		return;

	_format.lineEnding = ending;
	// The text is unchanged, but the file is not
	_editor->document()->setModified(true);
	updateStatus();
}

void TextFileEditor::goToLine()
{
	const int lineCount = _editor->document()->blockCount();
	bool chosen = false;
	const int line = QInputDialog::getInt(this, tr("Go to Line"), tr("Line (1 to %1):").arg(lineCount), _editor->textCursor().blockNumber() + 1,
		1, lineCount, 1, &chosen);
	if (!chosen)
		return;

	_editor->setTextCursor(QTextCursor{ _editor->document()->findBlockByNumber(line - 1) });
	_editor->centerCursor();
	_editor->setFocus();
}

void TextFileEditor::stopWatchingFile()
{
	_watchingFile = false;
	if (const QStringList watched = _watcher->files() + _watcher->directories(); !watched.isEmpty())
		_watcher->removePaths(watched);
}

void TextFileEditor::watchFile()
{
	// Watched anew after every read, write and change: the watcher drops a file that is deleted or replaced.
	// The directory instead while the file does not exist: a file created there is the one edited.
	stopWatchingFile();
	_watchingFile = true;
	const QFileInfo file{ _path };
	if (file.exists())
		_watcher->addPath(_path);
	else if (QFileInfo::exists(file.absolutePath()))
		_watcher->addPath(file.absolutePath());
}

void TextFileEditor::onFileChanged()
{
	if (!_watchingFile)
		return;

	watchFile();

	const std::expected<std::optional<QByteArray>, QString> bytes = readFile(_path);
	if (!bytes)
	{
		showDiskChangeBar(DiskChange::Modified); // reloading reports the error
		return;
	}
	if (!*bytes)
	{
		if (!_diskHash.isEmpty())
		{
			_diskHash.clear();
			showDiskChangeBar(DiskChange::Deleted);
		}
		return;
	}

	// The same bytes: this editor's own write, or a write that changed nothing
	const QByteArray hash = hashOf(**bytes);
	if (hash == _diskHash)
		return;

	if (!isModified())
	{
		reloadFromDisk();
		return;
	}

	// Recorded so that more writes of the same bytes do not ask again
	_diskHash = hash;
	showDiskChangeBar(DiskChange::Modified);
}

void TextFileEditor::reloadFromDisk()
{
	const QString title = tr("Cannot Reload the File");
	const std::expected<std::optional<QByteArray>, QString> bytes = readFile(_path);
	if (!bytes || !*bytes)
	{
		MessageDialog::notice(this, title, bytes ? tr("The file does not exist on disk.") : bytes.error(), {});
		return;
	}

	std::expected<DecodedTextFile, TextDecodingError> decoded = decodeTextFile(**bytes, _openedEncoding);
	if (!decoded)
	{
		MessageDialog::notice(this, title, decoded.error().message, {});
		return;
	}

	showDecodedText(std::move(*decoded), &**bytes, true);
}

void TextFileEditor::showDiskChangeBar(DiskChange change)
{
	if (change == DiskChange::Modified)
	{
		_diskChangeLabel->setText(tr("The file has changed on disk."));
		_dismissButton->setText(tr("&Keep My Changes"));
	}
	else
	{
		_diskChangeLabel->setText(tr("The file has been deleted on disk. Saving creates it again."));
		_dismissButton->setText(tr("&Dismiss"));
	}
	_reloadButton->setVisible(change == DiskChange::Modified);
	_diskChangeBar->show();
}

void TextFileEditor::updateStatus()
{
	const QTextCursor cursor = _editor->textCursor();
	QStringList parts{ tr("Line %1, Column %2").arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1) };
	if (const QString language = _editor->languageName(); !language.isEmpty())
		parts << language;
	parts << encodingDisplayName(_format.encoding, _format.byteOrderMark) << lineEndingStatusLabel(_format.lineEnding);
	_statusLabel->setText(parts.join(QStringLiteral("   ")));
}

void TextFileEditor::updateMenuChecks()
{
	checkMatchingEncodings(*_saveWithEncodingMenu, _format);
	checkMatchingEncodings(*_reopenWithEncodingMenu, _format);
	for (QAction* const action : _lineEndingMenu->actions())
		action->setChecked(action->data().toInt() == static_cast<int>(_format.lineEnding));
}
