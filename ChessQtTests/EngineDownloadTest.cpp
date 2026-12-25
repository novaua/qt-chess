#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <CppUnitTest.h>
#include "AppConfig.h"
#include "enginecatalog.h"
#include "enginedownloads.h"
#include "engineinstaller.h"
#include "enginelist.h"
#include "UciConnector.h"
#include "enginesearch.h"
#include "FakeLichess.h"
#include "FakeUciSupport.h"
#include "filedownload.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-53: engines and networks downloaded from a server of the test's own on 127.0.0.1 (never GitHub): the catalog, one
// file's download, and the installer from the address to the engine in its place. The zip holds FakeUci.
namespace EngineDownloadTests
{
	using Kind = EngineDownload::Kind;
	using State = EngineCatalog::State;
	using Step = EngineInstaller::Step;

	template <typename F>
	static bool waitFor(F done, int ms = 20000)
	{
		QElapsedTimer t;
		t.start();
		while (!done() && t.elapsed() < ms)
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		return done();
	}

	static QByteArray sha256(const QByteArray& data)
	{
		return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
	}

	static void redirect(QTcpSocket* socket, const QByteArray& target)
	{
		socket->write("HTTP/1.1 302 Found\r\nLocation: " + target + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		LichessTests::FakeLichess::leaveToClient(socket);
	}

	// ── The catalog ──────────────────────────────────────────────────────────

	TEST_CLASS(EngineCatalogTest)
	{
		std::unique_ptr<LichessTests::FakeLichess> _web;

		static QJsonObject asset(const QString& name, const QString& url, const QString& digest)
		{
			return { { "name", name }, { "browser_download_url", url }, { "digest", digest }, { "size", 1234 } };
		}
		QJsonObject stockfish(const QString& tag, const QString& file = "stockfish-windows-x86-64-universal.zip") const
		{
			return { { "tag_name", tag }, { "prerelease", false }, { "assets", QJsonArray{
				asset("stockfish-linux-x86-64-universal.tar.gz", _web->url() + "/other", "sha256:" + QString(64, 'b')),
				asset(file, _web->url() + "/official-stockfish/Stockfish/releases/download/" + tag + "/" + file,
				      "sha256:" + QString(64, 'a')) } } };
		}
		static QByteArray text(const QJsonObject& o) { return QJsonDocument(o).toJson(); }

	public:
		TEST_METHOD_INITIALIZE(Start)
		{
			_web = std::make_unique<LichessTests::FakeLichess>();
			FileDownload::allowLocalHttpForTest(true);
			EngineCatalog::setSitesForTest(_web->url(), _web->url());
		}
		TEST_METHOD_CLEANUP(Stop)
		{
			FileDownload::allowLocalHttpForTest(false);
			EngineCatalog::setSitesForTest("https://api.github.com", "https://github.com");
			_web.reset();
		}

		TEST_METHOD(TheListIsWhole)
		{
			FileDownload::allowLocalHttpForTest(false); // as in the app
			EngineCatalog catalog;
			Assert::AreEqual(2, (int)catalog.engines().size());
			Assert::AreEqual(3, (int)catalog.networks().size());
			for (const EngineDownload& d : catalog.engines()) {
				Assert::IsTrue(d.isValid());
				Assert::IsFalse(d.isReady()); // not before GitHub was asked
				Assert::IsTrue(catalog.state(d.id()) == State::NotAsked);
			}
			for (const EngineDownload& d : catalog.networks()) {
				Assert::IsTrue(d.isReady());
				Assert::AreEqual(QString("https"), d.url().scheme());
				Assert::AreEqual(d.id() + ".pb.gz", d.name()); // the name its character asks for
			}
			Assert::AreEqual(0, (int)_web->requests.size()); // making it asks nothing
		}

		// The names as GitHub gave them on 2026-12-25.
		TEST_METHOD(RealReleaseNamesAreFound)
		{
			EngineCatalog catalog;
			const QString lc0 = "/LeelaChessZero/lc0/releases/download/v0.32.1/";
			QJsonArray assets;
			for (const char* name : { "lc0-v0.32.1-android.apk", "lc0-v0.32.1-windows-gpu-nvidia-cuda12.zip",
			                          "lc0-v0.32.1-windows-cpu-openblas.zip", "lc0-v0.32.1-windows-cpu-dnnl.zip" })
				assets.append(asset(name, "https://github.com" + lc0 + name, "sha256:" + QString(64, 'c')));
			const EngineDownload d = catalog.find("lc0").withRelease(
				{ { "tag_name", "v0.32.1" }, { "assets", assets } }, "https://github.com");
			Assert::IsTrue(d.isReady());
			Assert::AreEqual(QString("0.32.1"), d.version());
			Assert::AreEqual(QString("lc0-0.32.1"), d.folderName());
			Assert::IsTrue(d.url().toString().endsWith("windows-cpu-dnnl.zip"));
		}

		TEST_METHOD(OnlyAReleaseThatFitsIsTaken)
		{
			EngineCatalog catalog;
			const EngineDownload sf = catalog.find("stockfish");
			const QString site = _web->url();
			Assert::IsTrue(sf.withRelease(stockfish("sf_19"), site).isReady());
			Assert::AreEqual(QString("19"), sf.withRelease(stockfish("sf_19"), site).version());
			Assert::AreEqual(QString("17.1"), sf.withRelease(stockfish("sf_17.1"), site).version());

			Assert::IsFalse(sf.withRelease({}, site).isReady());
			Assert::IsFalse(sf.withRelease(stockfish("stockfish-dev-20261225"), site).isReady());
			Assert::IsFalse(sf.withRelease(stockfish("sf_..\\..\\x"), site).isReady()); // it names a folder
			Assert::IsFalse(sf.withRelease(stockfish("sf_19", "stockfish-windows-x86-64-avx2.zip"), site).isReady());
			QJsonObject pre = stockfish("sf_19");
			pre["prerelease"] = true;
			Assert::IsFalse(sf.withRelease(pre, site).isReady());
			// Another place than the repository's releases, or no SHA-256.
			Assert::IsFalse(sf.withRelease(stockfish("sf_19"), "https://github.com").isReady());
			QJsonObject bare = stockfish("sf_19");
			QJsonArray assets = bare["assets"].toArray();
			QJsonObject zip = assets[1].toObject();
			zip["digest"] = QJsonValue::Null;
			assets[1] = zip;
			bare["assets"] = assets;
			Assert::IsFalse(sf.withRelease(bare, site).isReady());
		}

		TEST_METHOD(RefreshAsksOncePerEngine)
		{
			_web->onRequest = [this](QTcpSocket* socket, const QString&, const QString& path) {
				if (path.contains("Stockfish"))
					LichessTests::FakeLichess::json(socket, text(stockfish("sf_19")));
				else
					LichessTests::FakeLichess::json(socket, R"({"message":"API rate limit exceeded"})", 403);
			};
			EngineCatalog catalog;
			QSignalSpy refreshed(&catalog, &EngineCatalog::refreshed);
			catalog.refresh();
			catalog.refresh(); // while asking: nothing more
			Assert::IsTrue(catalog.refreshing());
			Assert::IsTrue(refreshed.wait(10000));
			Assert::AreEqual(1, (int)refreshed.count());
			Assert::AreEqual(1, _web->count("GET /repos/official-stockfish/Stockfish/releases/latest"));
			Assert::AreEqual(1, _web->count("GET /repos/LeelaChessZero/lc0/releases/latest"));
			Assert::IsTrue(catalog.state("stockfish") == State::Ready);
			Assert::IsTrue(catalog.find("stockfish").isReady());
			Assert::IsTrue(catalog.state("lc0") == State::Failed);
			Assert::AreEqual(QString("127.0.0.1 asks to wait. Try again later."), catalog.error("lc0"));

			// Try again: only the one that failed.
			_web->onRequest = [](QTcpSocket* socket, const QString&, const QString&) {
				LichessTests::FakeLichess::json(socket, R"({"tag_name":"v9.9","assets":[]})");
			};
			catalog.refresh();
			Assert::IsTrue(refreshed.wait(10000));
			Assert::AreEqual(3, (int)_web->requests.size());
			Assert::IsTrue(catalog.state("lc0") == State::NotFound);
		}

		TEST_METHOD(GoneWhileItAsks)
		{
			auto catalog = std::make_unique<EngineCatalog>();
			catalog->refresh(); // no answer comes
			Assert::IsTrue(waitFor([&] { return _web->requests.size() == 2; }));
			catalog.reset();
		}
	};

	// ── One file ─────────────────────────────────────────────────────────────

	TEST_CLASS(FileDownloadTest)
	{
		std::unique_ptr<LichessTests::FakeLichess> _web;
		std::unique_ptr<QTemporaryDir> _dir;
		QByteArray _body;

		QString file() const { return _dir->filePath("file.bin"); }

		// The error, "" when ok.
		QString fetch(FileDownload& download, const QString& path = "/file", qint64 size = -1, const QByteArray& hash = {})
		{
			QSignalSpy finished(&download, &FileDownload::finished);
			download.start(QUrl(path.startsWith('/') ? _web->url() + path : path), file(), size < 0 ? _body.size() : size,
			               hash.isEmpty() ? sha256(_body) : hash);
			Assert::AreEqual(0, (int)finished.count()); // never from inside start()
			Assert::IsTrue(finished.wait(15000));
			Assert::AreEqual(1, (int)finished.count());
			Assert::IsFalse(download.running());
			const bool ok = finished[0][0].toBool();
			Assert::AreEqual(ok, QFile::exists(file())); // a failed one leaves nothing
			Assert::AreEqual(ok, finished[0][1].toString().isEmpty());
			return finished[0][1].toString();
		}

	public:
		TEST_METHOD_INITIALIZE(Start)
		{
			_web = std::make_unique<LichessTests::FakeLichess>();
			_dir = std::make_unique<QTemporaryDir>();
			_body = QByteArray("engine\0data", 11).repeated(50000);
			_web->onRequest = [this](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == "/file")
					LichessTests::FakeLichess::bytes(socket, _body, "application/octet-stream");
				else if (path == "/moved")
					redirect(socket, _web->url().toLatin1() + "/file");
				else if (path == "/unsafe")
					redirect(socket, "http://example.invalid/file");
				else if (path == "/cut") {
					socket->write("HTTP/1.1 200 OK\r\nContent-Length: 550000\r\nConnection: close\r\n\r\n" + _body.left(1000));
					LichessTests::FakeLichess::close(socket);
				} else if (path == "/stalls")
					socket->write("HTTP/1.1 200 OK\r\nContent-Length: 550000\r\n\r\n" + _body.left(1000));
				else if (path == "/busy")
					LichessTests::FakeLichess::answer(socket, 429, "Too Many Requests");
				else
					LichessTests::FakeLichess::answer(socket, 404, "Not Found");
			};
			FileDownload::allowLocalHttpForTest(true);
		}
		TEST_METHOD_CLEANUP(Stop)
		{
			FileDownload::allowLocalHttpForTest(false);
			_web.reset();
			_dir.reset();
		}

		TEST_METHOD(TheFileComesWhole)
		{
			FileDownload download;
			QSignalSpy progress(&download, &FileDownload::progress);
			Assert::AreEqual(QString(), fetch(download));
			QFile f(file());
			Assert::IsTrue(f.open(QIODevice::ReadOnly));
			Assert::IsTrue(f.readAll() == _body);
			Assert::AreEqual((qint64)_body.size(), progress.last()[0].toLongLong());
			f.close();
			Assert::AreEqual(QString(), fetch(download, "/moved")); // GitHub sends to another address; and again, over the first
		}

		TEST_METHOD(AnythingElseFailsAndLeavesNothing)
		{
			FileDownload download;
			Assert::IsTrue(fetch(download, "/file", -1, QByteArray(64, 'a')).contains("SHA-256"));
			Assert::IsTrue(fetch(download, "/file", 1000).contains("bigger"));
			Assert::IsTrue(fetch(download, "/file", _body.size() + 1).contains("isn't complete"));
			Assert::IsFalse(fetch(download, "/cut").isEmpty());
			Assert::AreEqual(QString("127.0.0.1 doesn't have the file any more."), fetch(download, "/none"));
			Assert::AreEqual(QString("127.0.0.1 asks to wait. Try again later."), fetch(download, "/busy"));
			Assert::AreEqual(QString(), fetch(download)); // and the same object still works
		}

		TEST_METHOD(OnlySafeAddresses)
		{
			FileDownload download;
			Assert::IsTrue(fetch(download, "/unsafe").contains("HTTPS"));
			Assert::IsTrue(fetch(download, "http://example.invalid/file").contains("HTTPS"));
			Assert::IsTrue(fetch(download, "file:///C:/Windows/notepad.exe").contains("HTTPS"));
			FileDownload::allowLocalHttpForTest(false); // as in the app
			const int asked = (int)_web->requests.size();
			Assert::IsTrue(fetch(download).contains("HTTPS"));
			Assert::AreEqual(asked, (int)_web->requests.size());
		}

		TEST_METHOD(AServerThatStopsAnswering)
		{
			FileDownload download;
			download.setStallTimeout(500);
			Assert::AreEqual(QString("127.0.0.1 stopped answering."), fetch(download, "/stalls"));
		}

		TEST_METHOD(CancelLeavesNothing)
		{
			FileDownload download;
			QSignalSpy finished(&download, &FileDownload::finished);
			QSignalSpy progress(&download, &FileDownload::progress);
			download.start(QUrl(_web->url() + "/stalls"), file(), 550000, QByteArray(64, 'a'));
			Assert::IsTrue(progress.wait(10000));
			download.cancel();
			Assert::IsFalse(download.running());
			Assert::IsFalse(QFile::exists(file()));
			download.start(QUrl("http://example.invalid/"), file(), 1, QByteArray(64, 'a')); // refused, to be told later
			download.cancel();
			waitFor([] { return false; }, 200);
			Assert::AreEqual(0, (int)finished.count());
		}
	};

	// ── The installer ────────────────────────────────────────────────────────

	TEST_CLASS(EngineInstallerTest)
	{
		std::unique_ptr<LichessTests::FakeLichess> _web;
		std::unique_ptr<QTemporaryDir> _data; // <data>, its name with other letters
		std::unique_ptr<QTemporaryDir> _source;
		QMap<QString, QByteArray> _files; // what the server has

		// A zip of `folder`/FakeUci.exe with its modes, made by Windows' own tar, served at /<name>.
		EngineDownload engineZip(const QString& name, const QString& version, const QByteArray& env = {},
		                         const QString& exe = "FakeUci*.exe")
		{
			const QString folder = _source->filePath(name + "/engine");
			QDir().mkpath(folder);
			Assert::IsTrue(QFile::copy(FakeUciRun::Source(), folder + "/FakeUci.exe"));
			write(folder + "/fakeuci.env", "FAKEUCI_NAME=Downloaded " + version.toUtf8() + "\n" + env + "\n");
			write(folder + "/Copying.txt", "the licence");
			QProcess tar;
			tar.setWorkingDirectory(_source->filePath(name));
			tar.start(qEnvironmentVariable("SystemRoot") + "\\System32\\tar.exe", { "-a", "-cf", "../" + name + ".zip", "engine" });
			Assert::IsTrue(tar.waitForFinished(30000) && tar.exitCode() == 0);
			QFile zip(_source->filePath(name + ".zip"));
			Assert::IsTrue(zip.open(QIODevice::ReadOnly));
			const QByteArray data = zip.readAll();
			Assert::IsTrue(data.startsWith("PK"));
			_files["/" + name] = data;
			return served(Kind::Engine, name, name, version, exe, data);
		}
		EngineDownload served(Kind kind, const QString& id, const QString& name, const QString& version, const QString& exe,
		                      const QByteArray& data)
		{
			_files["/" + id] = data;
			return EngineDownload::forTest(kind, id, name, version, exe, QUrl(_web->url() + "/" + id), data.size(), sha256(data));
		}
		static void write(const QString& path, const QByteArray& data)
		{
			QFile f(path);
			Assert::IsTrue(f.open(QIODevice::WriteOnly));
			f.write(data);
		}

		// The error, "" when ok; `path` where it was put.
		static QString installed(EngineInstaller& installer, const EngineDownload& d, QString* path = nullptr,
		                         const QString& engine = QString())
		{
			QSignalSpy finished(&installer, &EngineInstaller::finished);
			QSignalSpy put(&installer, &EngineInstaller::installed);
			Assert::IsTrue(installer.install(d, engine));
			Assert::AreEqual(0, (int)finished.count());
			Assert::IsTrue(finished.wait(60000));
			Assert::IsFalse(installer.running());
			const bool ok = finished[0][1].toBool();
			Assert::AreEqual(ok ? 1 : 0, (int)put.count());
			if (ok && path)
				*path = put[0][1].toString();
			Assert::IsTrue(nothingLeft());
			return finished[0][2].toString();
		}

		// No job's folder in .partial; a killed engine may hold its files a moment more.
		static bool nothingLeft()
		{
			return waitFor([] {
				return QDir(EngineInstaller::enginesDir() + "/.partial").entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty();
			}, 10000);
		}
		static QStringList engineFolders()
		{
			return QDir(EngineInstaller::enginesDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)
				.filter(QRegularExpression("^[^.]"));
		}

	public:
		TEST_METHOD_INITIALIZE(Start)
		{
			_web = std::make_unique<LichessTests::FakeLichess>();
			_web->onRequest = [this](QTcpSocket* socket, const QString&, const QString& path) {
				if (_files.contains(path))
					LichessTests::FakeLichess::bytes(socket, _files[path], "application/zip");
				else if (path != "/silent")
					LichessTests::FakeLichess::answer(socket, 404, "Not Found");
			};
			FileDownload::allowLocalHttpForTest(true);
			_source = std::make_unique<QTemporaryDir>(FakeUciRun::DirTemplate());
			_data = std::make_unique<QTemporaryDir>(FakeUciRun::DirTemplate() + QString::fromUtf8("-\xD0\x96 \xC3\xA9"));
			Assert::IsTrue(_source->isValid() && _data->isValid());
			AppConfig::setAppDataDir(_data->path());
		}
		TEST_METHOD_CLEANUP(Stop)
		{
			FileDownload::allowLocalHttpForTest(false);
			AppConfig::setAppDataDir(QString());
			_web.reset();
			_files.clear();
			_data.reset();
			_source.reset();
		}

		TEST_METHOD(FromTheAddressToItsPlace)
		{
			EngineInstaller installer;
			QList<Step> steps;
			QObject::connect(&installer, &EngineInstaller::stepChanged, [&] { steps.append(installer.step()); });
			EngineCheckResult check;
			QObject::connect(&installer, &EngineInstaller::installed,
				[&](const EngineDownload&, const QString&, const EngineCheckResult& c) { check = c; });
			QString path;
			Assert::AreEqual(QString(), installed(installer, engineZip("fake", "19"), &path));
			Assert::AreEqual(QDir::toNativeSeparators(_data->path() + "/engines/fake-19/engine/FakeUci.exe"), path);
			Assert::IsTrue(QFile::exists(path));
			Assert::IsTrue(QFile::exists(_data->path() + "/engines/fake-19/engine/Copying.txt")); // the licence stays with it
			Assert::IsTrue(steps == QList<Step>{ Step::Downloading, Step::Unpacking, Step::Checking, Step::Moving, Step::None });
			Assert::IsTrue(check.ok());
			Assert::AreEqual(QString("Downloaded 19"), check.name());
			Assert::IsTrue(check.sameFile(QFileInfo(path))); // still the file that was checked
		}

		// An update beside the old version, whose engine is running; the same version again, beside it too.
		TEST_METHOD(AnUpdateWhileTheOldOneRuns)
		{
			EngineInstaller installer;
			QString old, next, again;
			Assert::AreEqual(QString(), installed(installer, engineZip("fake", "18"), &old));
			QProcess running;
			running.setWorkingDirectory(QFileInfo(old).absolutePath());
			running.start(old, QStringList());
			Assert::IsTrue(running.waitForStarted());
			EngineDownload d19 = EngineDownload::forTest(Kind::Engine, "fake", "fake", "19", "FakeUci*.exe",
				QUrl(_web->url() + "/fake"), _files["/fake"].size(), sha256(_files["/fake"]));
			Assert::AreEqual(QString(), installed(installer, d19, &next));
			Assert::AreEqual(QString(), installed(installer, d19, &again));
			Assert::IsTrue(running.state() == QProcess::Running);
			Assert::IsTrue(engineFolders() == QStringList{ "fake-18", "fake-19", "fake-19-2" });
			Assert::IsTrue(again.contains("fake-19-2"));
			running.kill();
			running.waitForFinished();
		}

		TEST_METHOD(AFailureLeavesNothing)
		{
			EngineInstaller installer;
			const EngineDownload good = engineZip("fake", "19");
			const auto changed = [&](const char* id, qint64 size, const QByteArray& hash) {
				return EngineDownload::forTest(Kind::Engine, "fake", "fake", "19", "FakeUci*.exe", QUrl(_web->url() + "/" + id), size, hash);
			};
			Assert::IsTrue(installed(installer, changed("fake", good.size(), QByteArray(64, 'a'))).contains("SHA-256"));
			Assert::IsTrue(installed(installer, changed("none", 10, QByteArray(64, 'a'))).contains("doesn't have the file"));
			Assert::IsTrue(installed(installer, changed("fake", 1000000000000000, QByteArray(64, 'a'))).contains("enough room"));
			// The right file, but no zip, a zip cut in half, or one without the engine.
			Assert::IsTrue(installed(installer, served(Kind::Engine, "text", "t", "1", "*.exe", "not a zip at all")).contains("unpacked"));
			const QByteArray half = _files["/fake"].left(_files["/fake"].size() / 2);
			Assert::IsTrue(installed(installer, served(Kind::Engine, "half", "h", "1", "*.exe", half)).contains("unpacked"));
			Assert::IsTrue(installed(installer, engineZip("other", "1", {}, "stockfish*.exe")).contains("no engine in the download"));
			// An engine that fails its check.
			Assert::IsTrue(installed(installer, engineZip("bad", "1", "FAKEUCI_BREAK=illegal")).contains("didn't pass its check"));
			Assert::IsTrue(engineFolders().isEmpty());
		}

		TEST_METHOD(CancelAtEachStep)
		{
			const EngineDownload fake = engineZip("fake", "19", "FAKEUCI_DELAY_MS=300");
			const EngineDownload silent = EngineDownload::forTest(Kind::Engine, "fake", "fake", "19", "*.exe",
				QUrl(_web->url() + "/silent"), 10, QByteArray(64, 'a'));
			for (const Step step : { Step::Downloading, Step::Unpacking, Step::Checking }) {
				EngineInstaller installer;
				QSignalSpy finished(&installer, &EngineInstaller::finished);
				Assert::IsTrue(installer.install(step == Step::Downloading ? silent : fake));
				Assert::IsFalse(installer.install(fake)); // one at a time
				Assert::IsTrue(waitFor([&] { return installer.step() == step; }));
				if (step == Step::Downloading)
					Assert::IsTrue(waitFor([&] { return _web->requests.contains("GET /silent"); }));
				installer.cancel();
				Assert::IsFalse(installer.running());
				Assert::AreEqual(1, (int)finished.count());
				Assert::IsFalse(finished[0][1].toBool());
				Assert::AreEqual(QString(), finished[0][2].toString());
				Assert::IsTrue(nothingLeft());
				Assert::IsTrue(engineFolders().isEmpty());
				waitFor([] { return false; }, 300);
				Assert::AreEqual(1, (int)finished.count()); // nothing comes later
			}
			// The app quits while an engine is checked.
			auto installer = std::make_unique<EngineInstaller>();
			installer->install(fake);
			Assert::IsTrue(waitFor([&] { return installer->step() == Step::Checking; }));
			installer.reset();
			EngineInstaller::cleanUp();
			Assert::IsTrue(nothingLeft());
		}

		TEST_METHOD(ANetworkIsCheckedWithItsEngine)
		{
			// The engine downloaded too: both in <data>, whose letters no code page has together, so on a drive without
			// short names the engine opens the network only by the way from its own folder.
			EngineInstaller installer;
			QString engine;
			Assert::AreEqual(QString(), installed(installer, engineZip("lc0", "1", "FAKEUCI_NETWORKS=1"), &engine));
			const EngineDownload maia = served(Kind::Network, "maia-1100", "maia-1100.pb.gz", "1.0", {}, "a network");
			Assert::IsFalse(installer.install(maia)); // checked with nothing
			QString path;
			Assert::AreEqual(QString(), installed(installer, maia, &path, engine));
			Assert::AreEqual(QDir::toNativeSeparators(_data->path() + "/engines/networks/maia-1100.pb.gz"), path);
			Assert::AreEqual(QString(), installed(installer, maia, &path, engine)); // again: in its place
			{
				QFile held(path); // it can't be replaced while something reads it: it stays
				Assert::IsTrue(held.open(QIODevice::ReadOnly));
				Assert::IsTrue(installed(installer, maia, nullptr, engine).contains("can't be put into"));
			}
			Assert::IsTrue(QFile::exists(path));
			Assert::IsTrue(installed(installer, served(Kind::Network, "broken", "broken.pb.gz", "1.0", {}, "broken"), nullptr, engine)
				.contains("didn't pass its check"));
			Assert::AreEqual(1, (int)QDir(EngineInstaller::networksDir()).entryList(QDir::Files).size());
		}

		TEST_METHOD(WhatACrashLeftIsDeletedUnlessAnotherIsAtWork)
		{
			const QString partial = EngineInstaller::enginesDir() + "/.partial";
			EngineInstaller::cleanUp(); // nothing there: nothing made
			Assert::IsFalse(QFileInfo::exists(partial));
			QDir().mkpath(partial + "/12345678/unpacked");
			write(partial + "/12345678/download.zip", "half");
			{
				QLockFile other(partial + "/lock");
				Assert::IsTrue(other.tryLock(0));
				EngineInstaller::cleanUp();
				Assert::IsTrue(QFileInfo::exists(partial + "/12345678/download.zip"));
				EngineInstaller installer;
				QSignalSpy finished(&installer, &EngineInstaller::finished);
				Assert::IsTrue(installer.install(engineZip("fake", "19")));
				Assert::IsTrue(finished.wait(10000));
				Assert::AreEqual(QString("Another Chess++ is downloading an engine."), finished[0][2].toString());
			}
			EngineInstaller::cleanUp();
			Assert::IsTrue(nothingLeft());
		}

		// Step 2: a download's folder goes whole, or stays whole while its engine runs; nothing else is ever touched.
		TEST_METHOD(OnlyADownloadsFolderIsRemoved)
		{
			EngineInstaller installer;
			QString path;
			Assert::AreEqual(QString(), installed(installer, engineZip("fake", "18"), &path));
			const QString dir = EngineInstaller::enginesDir(), folder = dir + "/fake-18";
			Assert::AreEqual(folder, EngineInstaller::downloadFolder(path));
			for (const QString& other : { QString(), dir, dir + "/engine.exe", dir + "/networks/maia.pb.gz", dir + "/.partial/1/x.exe",
			                              dir + "/../other/x.exe", QString("Q:/engines/x/x.exe"), FakeUciRun::Source() })
				Assert::AreEqual(QString(), EngineInstaller::downloadFolder(other), other.toStdWString().c_str());
			QDir().mkpath(_data->path() + "/mine/deep");
			for (const QString& other : { QString(), dir, _data->path() + "/mine", dir + "/../mine", folder + "/engine" })
				Assert::IsFalse(EngineInstaller::removeDownload(other), other.toStdWString().c_str());
			Assert::IsTrue(QFileInfo::exists(_data->path() + "/mine/deep") && QFileInfo::exists(path));

			QProcess running;
			running.setWorkingDirectory(QFileInfo(path).absolutePath());
			running.start(path, QStringList());
			Assert::IsTrue(running.waitForStarted());
			Assert::IsFalse(EngineInstaller::removeDownload(folder));
			Assert::IsTrue(QFileInfo::exists(folder + "/engine/Copying.txt") && QFileInfo::exists(path));
			running.kill();
			running.waitForFinished();
			Assert::IsTrue(waitFor([&] { return EngineInstaller::removeDownload(folder); }));
			Assert::IsFalse(QFileInfo::exists(folder));
			Assert::IsTrue(nothingLeft());
		}

		// The app's own Stockfish: used at once and at the next start; an update replaces it, and the old one goes
		// at the next start when it still ran.
		TEST_METHOD(TheDownloadedStockfishIsTheAppsOwn)
		{
			const QByteArray forced = qgetenv("CHESS_ENGINE_PATH");
			qunsetenv("CHESS_ENGINE_PATH");
			EngineInstaller installer;
			EngineCheckResult check;
			QObject::connect(&installer, &EngineInstaller::installed,
				[&](const EngineDownload&, const QString&, const EngineCheckResult& c) { check = c; });
			QString old, next;
			Assert::AreEqual(QString(), installed(installer, engineZip("stockfish", "18"), &old));
			const auto first = [] { return QString::fromStdString(UciConnector::EngineCandidates().front()); };
			{
				EngineList list;
				QSignalSpy changed(&list, &EngineList::engineChanged);
				list.setOwnEngine(old, check);
				Assert::IsTrue(changed.count() > 0);
				Assert::AreEqual(QString("ok"), list.bundledState());
				Assert::AreEqual(QString("Downloaded 18"), list.name());
				Assert::AreEqual(old, list.path());
				Assert::IsTrue(list.bundled());
				Assert::AreEqual(old, first());
			}
			QProcess running;
			running.setWorkingDirectory(QFileInfo(old).absolutePath());
			running.start(old, QStringList());
			Assert::IsTrue(running.waitForStarted());
			QDir(_source->filePath("stockfish")).removeRecursively();
			{
				EngineList list;
				list.start();
				Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok"; }));
				Assert::AreEqual(QString("Downloaded 18"), list.name());
				Assert::AreEqual(QString(), installed(installer, engineZip("stockfish", "19"), &next));
				list.setOwnEngine(next, check);
				Assert::AreEqual(QString("Downloaded 19"), list.name());
				Assert::AreEqual(next, first());
				Assert::IsTrue(QFileInfo::exists(old)); // still runs
			}
			running.kill();
			running.waitForFinished();
			{
				EngineList list;
				list.start();
				Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok"; }));
				Assert::AreEqual(next, list.path());
				Assert::IsTrue(engineFolders() == QStringList{ "stockfish-19" });
				// CHESS_ENGINE_PATH wins over it.
				qputenv("CHESS_ENGINE_PATH", "C:\\none.exe");
				Assert::AreEqual(QString("C:\\none.exe"), first());
				qunsetenv("CHESS_ENGINE_PATH");
				// Gone from the disk: the others are tried, as before.
				Assert::IsTrue(waitFor([&] { return QDir(EngineInstaller::downloadFolder(next)).removeRecursively(); })); // its look may still end
				for (const std::string& path : UciConnector::EngineCandidates())
					Assert::AreNotEqual(next.toStdString(), path);
			}
			UciConnector::SetOwnEngine({});
			if (!forced.isEmpty())
				qputenv("CHESS_ENGINE_PATH", forced);
		}

		// Step 3: Lc0 joins the list, its networks with it; an update keeps its id, its networks and the choice of it. Remove
		// deletes what was downloaded, and only that.
		TEST_METHOD(ADownloadedLc0AndItsNetworks)
		{
			FakeUciRun bundled;
			bundled.UseAsTheEngine();
			EngineInstaller installer;
			EngineCheckResult check;
			QObject::connect(&installer, &EngineInstaller::installed,
				[&](const EngineDownload&, const QString&, const EngineCheckResult& c) { check = c; });
			const auto lc0 = [&](const QString& version) {
				QDir(_source->filePath("lc0")).removeRecursively();
				return engineZip("lc0", version, "FAKEUCI_NETWORKS=1\nFAKEUCI_NAME=Lc0 v" + version.toUtf8());
			};
			const auto network = [&](const QString& name) { return served(Kind::Network, name, name + ".pb.gz", "1.0", {}, "a network"); };
			const QString networks = EngineInstaller::networksDir();
			QString old, next, maia, mine = _data->path() + "/mine.pb.gz";
			write(mine, "a network");
			{
				EngineList list;
				list.start();
				Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok"; }));
				Assert::IsFalse(list.hasEngine("Lc0"));
				Assert::AreEqual(QString(), installed(installer, lc0("0.31"), &old));
				list.addDownloaded("Lc0", old, check);
				Assert::AreEqual(2, list.count());
				Assert::IsTrue(list.hasEngine("Lc0"));
				Assert::AreEqual(QString("Lc0 v0.31"), list.downloadedIdName("Lc0"));
				Assert::IsTrue(list.bundled()); // not made the default
				const QString id = list.data(list.index(1), EngineList::IdRole).toString();
				Assert::AreEqual(EngineDownload::megabytes(EngineInstaller::folderSize(EngineInstaller::downloadFolder(old))),
					list.data(list.index(1), EngineList::DownloadRole).toString());
				Assert::AreEqual(QString(), list.data(list.index(0), EngineList::DownloadRole).toString());
				Assert::IsTrue(list.choose(id));

				Assert::IsTrue(list.lacksNetwork(id, "maia-1100.pb.gz"));
				Assert::AreEqual(QString(), installed(installer, network("maia-1100"), &maia, old));
				Assert::IsTrue(list.addDownloadedNetwork(id, maia, check));
				Assert::IsFalse(list.lacksNetwork(id, "maia-1100.pb.gz"));
				Assert::AreEqual(maia, list.networkPath(id, "maia-1100.pb.gz"));
				Assert::IsFalse(list.addDownloadedNetwork("gone", maia, check));
				Assert::IsTrue(list.addNetwork(id, mine));
				Assert::IsTrue(waitFor([&] { return !list.adding(); }));

				Assert::AreEqual(QString(), installed(installer, lc0("0.32"), &next));
				list.addDownloaded("Lc0", next, check);
				Assert::AreEqual(2, list.count());
				Assert::AreEqual(id, list.defaultId());
				Assert::AreEqual(id, list.idOf("Lc0 v0.31", list.author(), false)); // a game kept before the update goes on with it
				Assert::AreEqual(QString(), list.idOf("Leela v0.31", list.author(), false));
				Assert::AreEqual(QString("Lc0 v0.32"), list.name());
				Assert::AreEqual(next, list.path());
				Assert::IsTrue(waitFor([&] { return engineFolders() == QStringList{ "lc0-0.32", "networks" }; }));
				Assert::AreEqual(maia, list.networkPath(id, "maia-1100.pb.gz"));
			}
			// The next start: kept, the origins too. Removed while it runs: its files go at the start after.
			QProcess running;
			running.setWorkingDirectory(QFileInfo(next).absolutePath());
			{
				EngineList list;
				list.start();
				Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok" && list.name() == "Lc0 v0.32"; }));
				Assert::AreEqual(QString("Lc0 v0.32"), list.name());
				const QVariantList has = list.data(list.index(1), EngineList::NetworksRole).toList();
				Assert::AreEqual(2, (int)has.size());
				Assert::AreEqual(QString("1 MB"), has[0].toMap().value("download").toString());
				Assert::AreEqual(QString(), has[1].toMap().value("download").toString());
				running.start(next, QStringList());
				Assert::IsTrue(running.waitForStarted());
				list.remove(list.defaultId());
				Assert::AreEqual(1, list.count());
				Assert::IsTrue(QFileInfo::exists(next));
				Assert::IsFalse(QFileInfo::exists(maia));
				Assert::IsTrue(QFileInfo::exists(mine)); // the player's
			}
			running.kill();
			running.waitForFinished();
			{
				EngineList list;
				list.start();
				Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok"; }));
				Assert::IsTrue(engineFolders() == QStringList{ "networks" });
				Assert::IsTrue(QDir(networks).isEmpty());
			}
		}

		// Two engines with the same downloaded network: written again it stays good for both, and its file goes with the
		// last of them. An engine added by hand keeps its file, wherever that is.
		TEST_METHOD(ANetworkSharedByTwoEngines)
		{
			FakeUciRun bundled, own;
			bundled.UseAsTheEngine();
			own.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			own.SetForThisCopy("FAKEUCI_NAME", "Lc0 v0.30");
			const QString ownExe = QString::fromStdString(own.Exe());
			EngineInstaller installer;
			EngineCheckResult check;
			QObject::connect(&installer, &EngineInstaller::installed,
				[&](const EngineDownload&, const QString&, const EngineCheckResult& c) { check = c; });
			QString exe, maia;
			EngineList list;
			Assert::IsTrue(list.add(ownExe));
			Assert::IsTrue(waitFor([&] { return !list.adding(); }));
			Assert::AreEqual(2, list.count());
			const QString first = list.data(list.index(1), EngineList::IdRole).toString();
			Assert::IsTrue(list.hasEngine("Lc0"));
			Assert::AreEqual(QString(), list.downloadedIdName("Lc0")); // the player's: never updated by the app

			Assert::AreEqual(QString(), installed(installer, engineZip("lc0", "0.32", "FAKEUCI_NETWORKS=1\nFAKEUCI_NAME=Lc0 v0.32"), &exe));
			list.addDownloaded("Lc0", exe, check);
			Assert::AreEqual(3, list.count());
			const QString second = list.data(list.index(2), EngineList::IdRole).toString();
			const EngineDownload file = served(Kind::Network, "maia-1100", "maia-1100.pb.gz", "1.0", {}, "a network");
			for (const QString& id : { first, second }) {
				Assert::AreEqual(QString(), installed(installer, file, &maia, exe));
				Assert::IsTrue(list.addDownloadedNetwork(id, maia, check));
				waitFor([] { return false; }, 50); // another time on the file
			}
			{
				EngineList next; // as a start reads it
				next.start();
				Assert::AreEqual(maia, next.networkPath(first, "maia-1100.pb.gz"));
				Assert::AreEqual(maia, next.networkPath(second, "maia-1100.pb.gz"));
			}
			// A check of the file that was there before doesn't touch the new one.
			list.checkNetwork(first, "maia-1100.pb.gz");
			Assert::IsTrue(list.addDownloadedNetwork(first, maia, check));
			Assert::AreEqual(maia, list.networkPath(first, "maia-1100.pb.gz"));
			Assert::AreEqual(second, list.idOf("Lc0 v0.29", {}, false)); // only the app's own is taken for another version
			list.removeNetwork(second, "maia-1100.pb.gz");
			Assert::IsTrue(QFileInfo::exists(maia));
			list.remove(first);
			Assert::IsFalse(QFileInfo::exists(maia));
			// One given to a game stays for this run, and goes at the next start.
			list.keepForThisRun(exe);
			list.remove(second);
			waitFor([] { return false; }, 300);
			Assert::IsTrue(QFileInfo::exists(exe));
			{
				EngineList next;
				next.start();
				Assert::IsTrue(waitFor([&] { return !QFileInfo::exists(exe); }));
			}
			Assert::IsTrue(QFileInfo::exists(ownExe));
		}

		TEST_METHOD(OnlyADownloadedNetworkIsRemoved)
		{
			const QString networks = EngineInstaller::networksDir();
			QDir().mkpath(networks + "/folder");
			write(networks + "/maia.pb.gz", "a network");
			write(_data->path() + "/mine.pb.gz", "a network");
			for (const QString& other : { QString(), networks, networks + "/folder", networks + "/folder/x", networks + "/../../mine.pb.gz",
			                              _data->path() + "/mine.pb.gz", QString("Q:/maia.pb.gz") })
				Assert::IsFalse(EngineInstaller::removeNetwork(other), other.toStdWString().c_str());
			Assert::IsTrue(QFileInfo::exists(_data->path() + "/mine.pb.gz") && QFileInfo::exists(networks + "/folder"));
			Assert::IsTrue(EngineInstaller::removeNetwork(QDir::toNativeSeparators(networks + "/maia.pb.gz")));
			Assert::IsFalse(QFileInfo::exists(networks + "/maia.pb.gz"));
		}

		// engines.json edited by hand: "replaced" names a folder that isn't a download, or the one in use.
		TEST_METHOD(OnlyReplacedDownloadsAreDeletedAtTheStart)
		{
			const QString dir = EngineInstaller::enginesDir();
			for (const char* folder : { "/stockfish-19", "/stockfish-18", "/mine" })
				QDir().mkpath(dir + folder);
			QDir().mkpath(_data->path() + "/games");
			const QJsonArray replaced{ dir + "/stockfish-18", dir + "/stockfish-19", _data->path() + "/games", dir, "" };
			write(EngineList::filePath(), QJsonDocument(QJsonObject{ { "version", 1 }, { "engines", QJsonArray() },
				{ "own", QJsonObject{ { "path", dir + "/stockfish-19/stockfish.exe" }, { "replaced", replaced } } } }).toJson());
			FakeUciRun engine;
			engine.UseAsTheEngine();
			EngineList list;
			list.start();
			Assert::IsTrue(waitFor([&] { return list.bundledState() == "ok"; }));
			Assert::IsTrue(engineFolders() == QStringList{ "mine", "stockfish-19" });
			Assert::IsTrue(QFileInfo::exists(_data->path() + "/games"));
			UciConnector::SetOwnEngine({});
		}

		TEST_METHOD(TheVersionInAnEnginesName)
		{
			Assert::AreEqual(QString("19"), EngineDownloads::versionOf("Stockfish 19", "Stockfish"));
			Assert::AreEqual(QString("17.1"), EngineDownloads::versionOf("Stockfish 17.1", "Stockfish"));
			Assert::AreEqual(QString("0.32.1"), EngineDownloads::versionOf("Lc0 v0.32.1", "Lc0"));
			Assert::AreEqual(QString(), EngineDownloads::versionOf("Stockfish dev-20261224-abcdef", "Stockfish"));
			Assert::AreEqual(QString(), EngineDownloads::versionOf("FakeUci (Chess++ tests)", "Stockfish"));
			Assert::AreEqual(QString(), EngineDownloads::versionOf("", "Stockfish"));
		}

		// The real ones from GitHub, only when asked for: CHESS_TEST_DOWNLOADS=1 (107 MB).
		TEST_METHOD(RealDownloads)
		{
			if (qEnvironmentVariable("CHESS_TEST_DOWNLOADS") != "1") {
				Logger::WriteMessage("Skipped: set CHESS_TEST_DOWNLOADS=1 to download the real engines");
				return;
			}
			FileDownload::allowLocalHttpForTest(false);
			EngineCatalog catalog;
			QSignalSpy refreshed(&catalog, &EngineCatalog::refreshed);
			catalog.refresh();
			Assert::IsTrue(refreshed.wait(40000));
			QString lc0;
			for (const EngineDownload& d : catalog.engines() + catalog.networks()) {
				EngineInstaller installer;
				QSignalSpy finished(&installer, &EngineInstaller::finished);
				QString path;
				QObject::connect(&installer, &EngineInstaller::installed,
					[&](const EngineDownload&, const QString& p, const EngineCheckResult& check) {
						path = p;
						Logger::WriteMessage((check.name() + " " + check.abilities() + "\n").toStdWString().c_str());
					});
				Assert::IsTrue(installer.install(d, lc0), d.id().toStdWString().c_str());
				Assert::IsTrue(finished.wait(600000));
				Assert::IsTrue(finished[0][1].toBool(), finished[0][2].toString().toStdWString().c_str());
				if (d.id() == "lc0")
					lc0 = path;
			}
			Assert::IsTrue(nothingLeft());
		}
	};
}
