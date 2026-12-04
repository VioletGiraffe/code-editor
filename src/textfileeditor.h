#pragma once

#include "textfileformat.h"


// Submodule includes
#include "compiler/compiler_warnings_control.h"


DISABLE_COMPILER_WARNINGS
#include <QByteArray>
#include <QList>
#include <QString>
#include <QWidget>
RESTORE_COMPILER_WARNINGS

class CFindBar;
class CodeEditorWidget;
class QAction;
class QFileSystemWatcher;
class QFont;
class QFrame;
class QLabel;
class QMenu;
class QPushButton;

// A text file in a CodeEditorWidget, with a find bar and a status line: opening, saving, the encodings and line endings, and
// changes made to the file on disk.
//   A change on disk reloads the file, keeping the cursor; with unsaved changes, a bar above the text offers to reload instead.
//   The host puts the actions in its menus: the find shortcuts only fire from a visible widget, see CFindBar.
//   The host calls resolveUnsavedChanges() before it closes, and sets the font; the tab width is 4 unless the host sets it.
//   Focusing the widget focuses the text.
class TextFileEditor final : public QWidget
{
	Q_OBJECT

public:
	// Larger files are not opened
	static constexpr qint64 maxFileSize = 64LL * 1024 * 1024;

	// findSettingsKey: the QSettings group of the find bar's history and options; empty for none
	explicit TextFileEditor(const QString& findSettingsKey, QWidget* parent = nullptr);
	~TextFileEditor() override;

	// A path that does not exist opens an empty document, which save() creates.
	// encoding empty: a byte order mark decides it, else UTF-8; text that is not valid UTF-8 asks the user for its encoding.
	// Reports a failure in a dialog parented to dialogParent: the editor may not be shown yet. False when nothing was opened.
	bool open(const QString& path, QWidget* dialogParent, const QString& encoding = {});

	[[nodiscard]] const QString& filePath() const { return _path; }
	[[nodiscard]] bool isModified() const;

	// Reports a failure; false when nothing was saved
	bool save();
	// Asks whether to save unsaved changes. False where the user cancels or the save fails: the host must not close.
	[[nodiscard]] bool resolveUnsavedChanges();
	// The icon file a window hosting an editor shows: an SVG in code-editor's resources unless the application sets another.
	// Editors created afterwards put it on themselves with setWindowIcon(); empty restores the default.
	static void setIconFile(const QString& path);

	// Must precede moving or renaming a folder above the file's folder: on Windows, the watch holds the file's folder open, which blocks that.
	// The next save, reload or reopen watches the file again.
	void stopWatchingFile();

	void setEditorFont(const QFont& font);
	void setTabWidth(int characters);

	// Save, then the Save with Encoding, Reopen with Encoding and Line Endings submenus
	[[nodiscard]] QList<QAction*> fileActions() const;
	// Undo to Select All, the find actions, Go to Line; separators between the groups
	[[nodiscard]] QList<QAction*> editActions() const;
	[[nodiscard]] QAction* lineWrapAction() const { return _lineWrapAction; }

signals:
	void modificationChanged(bool modified);

private:
	enum class DiskChange { Modified, Deleted };

	void buildActions();
	[[nodiscard]] QMenu* buildEncodingMenu(const QString& title, void (TextFileEditor::*onChosen)(const EditorEncoding&));

	// Puts the text in the editor and makes it the saved state; keepPosition: the cursor and the scroll position stay
	void showDecodedText(DecodedTextFile decoded, const QByteArray* diskBytes, bool keepPosition);
	// Encodes and writes the text, making `format` the file's
	bool write(const TextFileFormat& format);
	void saveWithEncoding(const EditorEncoding& encoding);
	void reopenWithEncoding(const EditorEncoding& encoding);
	void setLineEnding(LineEnding ending);
	void goToLine();

	void watchFile();
	void onFileChanged();
	void reloadFromDisk();
	void showDiskChangeBar(DiskChange change);

	void updateStatus();
	void updateMenuChecks();

private:
	CodeEditorWidget* _editor = nullptr;
	CFindBar* _findBar = nullptr;
	QFrame* _diskChangeBar = nullptr;
	QLabel* _diskChangeLabel = nullptr;
	QPushButton* _reloadButton = nullptr;
	QPushButton* _dismissButton = nullptr;
	QLabel* _statusLabel = nullptr;
	QFileSystemWatcher* _watcher = nullptr;

	QAction* _saveAction = nullptr;
	QMenu* _saveWithEncodingMenu = nullptr;
	QMenu* _reopenWithEncodingMenu = nullptr;
	QMenu* _lineEndingMenu = nullptr;
	QList<QAction*> _editActions;
	QAction* _lineWrapAction = nullptr;

	QString _path;
	QString _mimeType;
	QString _openedEncoding; // as open() or Reopen with Encoding was given it: reloading decodes the same way
	TextFileFormat _format;
	QByteArray _diskHash; // of the bytes last read or written; empty while the file does not exist
	bool _watchingFile = false; // false after stopWatchingFile(), which a change signal already queued must not undo
};
