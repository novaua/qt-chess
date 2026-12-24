#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>
#include <memory>

class QThread;

// Finds chess engines by their file's name (BL-06 step 4, docs/BL-06-EnginesPlan.md point 2): the .exe files
// whose name, without ".exe", matches a known open-source engine (`known-engines.txt`, resource
// `:/engines/known-engines.txt`: `stockfish*`, `lc0*`, …; `!` lines leave installers out), in a few places
// and never deep: `engines\` beside the app and `<data>\engines\` (their folders too), the folders on PATH
// (WinGet's Links, Scoop's shims), or a folder the player picks, two levels down. Nothing is run here: each
// file found is listed once (native separators), and EngineList gives it the quick look.
//
// search() looks where it is called (the tests); start() on a thread of its own, finished() when done.
class EngineSearch : public QObject
{
	Q_OBJECT

public:
	static constexpr int FolderDepth = 2;    // a picked folder: D:\Tools\lc0-v0.32.1\lc0.exe is one down
	static constexpr int MaxFolders = 4000;  // a whole drive picked: the look stays short
	static constexpr int MaxFound = 40;

	// A folder to look in, and how many levels of its folders under it.
	class Place
	{
	public:
		Place(const QString& folder, int depth) : _folder(folder), _depth(depth) {}
		QString folder() const { return _folder; }
		int depth() const { return _depth; }
	private:
		QString _folder;
		int _depth;
	};

	// The usual places: `engines\` beside the app, `<data>\engines\` (one level down each), PATH's folders.
	static QList<Place> usualPlaces();
	// The known names, from the resource (one pattern a line, # comments).
	static QStringList knownNames();
	// The tests': patterns beside the resource's, so that FakeUci.exe is found under its own name.
	static void setExtraNames(const QStringList& patterns);
	// `fileName` (an .exe) is a known engine's: it matches a pattern and no `!` pattern.
	static bool isKnownEngine(const QString& fileName, const QStringList& patterns);
	// The known engines' files in `places`, each once (the first place first), at most MaxFound.
	static QStringList search(const QList<Place>& places, const QStringList& patterns,
	                          const std::atomic<bool>* stop = nullptr);

	explicit EngineSearch(QObject* parent = nullptr);
	~EngineSearch() override; // stops a running search and waits for its thread (3 s at most)

	void start(const QList<Place>& places);
	void stop();
	bool running() const { return _thread != nullptr; }

signals:
	void finished(const QStringList& paths);

private:
	static void searchFolder(const QString& folder, int depth, const QStringList& patterns, const std::atomic<bool>* stop,
	                         QStringList& found, QStringList& seen, int& folders);

	static QStringList _extraNames;
	QThread* _thread = nullptr;
	int _request = 0;
	std::shared_ptr<std::atomic<bool>> _stop;
};
