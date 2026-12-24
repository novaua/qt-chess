#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <functional>
#include <CppUnitTest.h>
#include "AppConfig.h"
#include "AvatarProvider.h"
#include "characterlist.h"
#include "ChessEnginePlayer.h"
#include "enginelist.h"
#include "EngineLevel.h"
#include "FakeUciSupport.h"
#include "Game.h"
#include "gamelibrary.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-54: the robot's characters. The app's own file (characters.json) is whole: every entry is read, its avatar
// and its level exist. Only a character whose engine is there is offered.
namespace CharacterListTests
{
	static QStringList idsOf(const QVariantList& characters)
	{
		QStringList ids;
		for (const QVariant& c : characters)
			ids.append(c.toMap().value("characterId").toString());
		return ids;
	}

	TEST_CLASS(CharacterListTest)
	{
		std::unique_ptr<QTemporaryDir> _dir;
		std::unique_ptr<FakeUciRun> _bundled;

		QString writeCharacters(const QByteArray& entries)
		{
			const QString path = _dir->filePath("characters.json");
			QFile f(path);
			Assert::IsTrue(f.open(QIODevice::WriteOnly));
			f.write("{ \"version\": 1, \"characters\": [" + entries + "] }");
			return path;
		}

		// An entry that can be used, but for what `rest` changes (the last of two equal keys counts).
		static QByteArray entry(const QByteArray& id, const QByteArray& engine, const QByteArray& rest = {})
		{
			return R"({ "id": ")" + id + R"(", "name": "N", "avatar": "fox", "strength": "Casual", "bio": "B", "engine": ")" + engine
				+ R"(", "level": 2, "style": { "elo": { "value": 1500, "moveTimeMs": 100 } })" + rest + " }";
		}

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			_dir = std::make_unique<QTemporaryDir>();
			AppConfig::setAppDataDir(_dir->path());
			_bundled = std::make_unique<FakeUciRun>();
			_bundled->UseAsTheEngine();
		}

		TEST_METHOD_CLEANUP(TearDown)
		{
			_bundled.reset();
			AppConfig::setAppDataDir({});
			_dir.reset();
		}

		TEST_METHOD(TheBuiltInFile_EveryCharacterIsWhole)
		{
			EngineList engines;
			const CharacterList list(&engines);
			const QStringList expected{ "pip", "ember", "bruno", "foxy", "merlin" };
			Assert::AreEqual(expected.join(' '), idsOf(list.available()).join(' '), L"on the bundled engine, also before it answered");
			Assert::AreEqual(8, (int)list.all().size(), L"and the three Maia ones, without Lc0 not offered");
			for (const RobotCharacter& c : list.all()) {
				Assert::IsTrue(AvatarProvider::avatarNames().contains(c.avatar()));
				Assert::IsTrue(c.level() >= 1 && c.level() <= Chess::EngineLevel::Count);
				Assert::AreEqual(c.name().toStdString(), c.style().Name(), L"the log's name");
				Assert::AreEqual(1, c.style().UsesPicker() + c.style().UsesEngineElo() + c.style().UsesPolicy(), L"one strength");
				Assert::AreEqual(c.engineFamily() == QLatin1String("Lc0"), c.style().UsesPolicy() && !c.network().isEmpty());
			}
		}

		TEST_METHOD(TheBuiltInFile_TheirStyles)
		{
			EngineList engines;
			const CharacterList list(&engines);
			const auto ember = list.find("ember");
			Assert::IsTrue(ember.has_value());
			Assert::IsFalse(ember->style().Taste().IsNone(), L"likes attacks");
			Assert::IsFalse(list.find("bruno")->style().Taste().IsNone(), L"likes quiet moves");
			Assert::IsTrue(list.find("foxy")->style().Opening().Covers(0), L"varied openings");
			const auto merlin = list.find("merlin");
			Assert::AreEqual(2000, merlin->style().Elo());
			Assert::IsTrue(merlin->style().Opening().Covers(0));
			Assert::IsTrue(merlin->style().Taste().IsNone());
			Assert::IsFalse(list.find("nobody").has_value());
			Assert::AreEqual(QString::fromLatin1(EngineList::BundledId), list.engineFor(*ember));
		}

		// With the real Stockfish: each one's style is one it can play, from the opening on and after it.
		TEST_METHOD(TheBuiltInCharacters_PlayStockfish)
		{
			_bundled.reset(); // FakeUci gone: the bundled engine
			EngineList engines;
			const CharacterList list(&engines);
			for (const RobotCharacter& c : list.all()) {
				if (!c.network().isEmpty())
					continue;
				Chess::ChessEnginePlayer player(c.style(), Chess::PositionMode::StartPos);
				for (const QStringList& moves : { QStringList{ "e2e4" },
				                                  QStringList{ "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6",
				                                               "d2d3", "d7d6", "e1g1", "a7a6", "a2a4" } }) {
					const auto game = GameRecord::play(moves);
					Assert::IsTrue(game != nullptr);
					const QString move = QString::fromStdString(player.FindMove(game->GetGameRecord()));
					Assert::IsTrue(GameRecord::play(moves + QStringList{ move }) != nullptr, (c.name() + ": " + move).toStdWString().c_str());
				}
				player.KillEngine();
			}
		}

		TEST_METHOD(AnEntryThatCantBeUsedIsLeftOut)
		{
			EngineList engines;
			const QString file = writeCharacters(entry("good", "Stockfish")
				+ "," + entry("good", "Stockfish") // twice
				+ "," + entry("avatar", "Stockfish", R"(, "avatar": "nobody")")
				+ "," + entry("level", "Stockfish", R"(, "level": 6)")
				+ "," + entry("style", "Stockfish", R"(, "style": {})")
				+ "," + entry("both", "Stockfish", R"(, "style": { "elo": { "value": 1500, "moveTimeMs": 100 }, "picker": { "candidates": 5, "depth": 5, "temperatureCp": 50, "searchCapMs": 100 } })")
				+ "," + entry("half", "Stockfish", R"(, "style": { "picker": { "candidates": 5 } })"));
			const CharacterList list(&engines, nullptr, file);
			Assert::AreEqual(1, (int)list.all().size());
			Assert::AreEqual(QStringLiteral("good"), list.all().first().id());
			Assert::AreEqual(0, (int)CharacterList(&engines, nullptr, _dir->filePath("none.json")).all().size());
		}

		// A character of another engine's family: offered once such an engine is in the list, gone with it.
		TEST_METHOD(ACharacterIsOfferedOnlyWithItsEngine)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_NAME", "Lc0 v0.32.1");
			lc0.SetForThisCopy("FAKEUCI_WITHOUT", "UCI_Elo UCI_LimitStrength UCI_Chess960");
			EngineList engines;
			engines.start();
			const CharacterList list(&engines, nullptr, writeCharacters(entry("fish", "Stockfish") + "," + entry("leela", "Lc0")));
			Assert::AreEqual(QStringLiteral("fish"), idsOf(list.available()).join(' '));
			Assert::IsTrue(list.find("leela").has_value(), L"known, but it can't play");
			Assert::AreEqual(QString(), list.engineWithoutNetwork(), L"none of them needs a network");
			Assert::IsFalse(list.canPlay("leela"));

			QSignalSpy changed(&list, &CharacterList::availableChanged);
			QSignalSpy finished(&engines, &EngineList::addFinished);
			Assert::IsTrue(engines.add(QString::fromStdString(lc0.Exe())));
			Assert::IsTrue(finished.wait(15000));
			Assert::IsTrue(changed.count() > 0);
			Assert::AreEqual(QStringLiteral("fish leela"), idsOf(list.available()).join(' '));
			const QVariantMap leela = list.available().last().toMap();
			Assert::AreEqual(QStringLiteral("Lc0 v0.32.1"), leela.value("engineName").toString());
			Assert::IsFalse(leela.value("playsChess960").toBool());

			engines.remove(list.engineFor(*list.find("leela")));
			Assert::IsFalse(list.canPlay("leela"));
		}

		static void add(EngineList& engines, const std::function<bool()>& start)
		{
			QSignalSpy finished(&engines, &EngineList::addFinished);
			Assert::IsTrue(start());
			Assert::IsTrue(finished.count() > 0 || finished.wait(60000));
			Assert::IsTrue(finished.at(0).at(0).toBool(), finished.at(0).at(1).toString().toStdWString().c_str());
		}

		// Maia (step 3): offered once Lc0 has its network, each its own; never for Chess960.
		TEST_METHOD(MaiaNeedsLc0AndItsNetwork)
		{
			FakeUciRun lc0(QStringLiteral("lc0.exe"));
			lc0.SetForThisCopy("FAKEUCI_NAME", "Lc0 v0.32.1");
			lc0.SetForThisCopy("FAKEUCI_NETWORKS", "1");
			EngineList engines;
			engines.start();
			const CharacterList list(&engines);
			Assert::AreEqual(QString(), list.engineWithoutNetwork(), L"no Lc0: nothing to say");
			add(engines, [&] { return engines.add(QString::fromStdString(lc0.Exe())); });
			Assert::AreEqual(QStringLiteral("Lc0 v0.32.1"), list.engineWithoutNetwork());
			Assert::AreEqual(5, (int)list.available().size());

			const QString id = engines.gameEngines().last().toMap().value("engineId").toString();
			const QString net = QString::fromStdString(lc0.WriteNetwork("maia-1500.pb.gz"));
			QSignalSpy changed(&list, &CharacterList::availableChanged);
			add(engines, [&] { return engines.addNetwork(id, net); });
			Assert::IsTrue(changed.count() > 0);
			Assert::AreEqual(QStringLiteral("pip ember bruno foxy merlin maia-1500"), idsOf(list.available()).join(' '));
			Assert::AreEqual(QString(), list.engineWithoutNetwork());
			Assert::AreEqual(id, list.engineFor(*list.find("maia-1500")));
			Assert::AreEqual(net, list.networkFor(*list.find("maia-1500")));
			Assert::AreEqual(QString(), list.networkFor(*list.find("ember")));
			Assert::IsFalse(list.available().last().toMap().value("playsChess960").toBool(), L"though Lc0 does");
			engines.removeNetwork(id, "maia-1500.pb.gz");
			Assert::IsFalse(list.canPlay("maia-1500"));
		}

		// With the real Lc0 (CHESS_TEST_LC0: its exe) and the networks in the folder CHESS_TEST_NETWORKS, set only in
		// the command that runs it: each one that is there plays both sides of a game, every move legal, and its
		// games open differently.
		TEST_METHOD(Maia_RealLc0)
		{
			const QString exe = qEnvironmentVariable("CHESS_TEST_LC0"), folder = qEnvironmentVariable("CHESS_TEST_NETWORKS");
			if (exe.isEmpty() || folder.isEmpty()) {
				Logger::WriteMessage("CHESS_TEST_LC0 and CHESS_TEST_NETWORKS not set: Maia isn't played");
				return;
			}
			EngineList engines;
			engines.start();
			add(engines, [&] { return engines.add(exe); });
			const QString id = engines.gameEngines().last().toMap().value("engineId").toString();
			const CharacterList list(&engines);
			int played = 0;
			for (const RobotCharacter& c : list.all()) {
				const QString net = QDir(folder).filePath(c.network());
				if (c.network().isEmpty() || !QFile::exists(net))
					continue;
				add(engines, [&] { return engines.addNetwork(id, net); });
				Chess::PlayStyle style = c.style();
				style.WithNetwork(list.networkFor(c).toStdString());
				Chess::ChessEnginePlayer player(style, Chess::PositionMode::FenWindow, true, {}, exe.toStdString());
				QSet<QString> openings;
				int castled = 0;
				for (int round = 0; round < 6; ++round) {
					auto game = GameRecord::play({});
					QStringList moves;
					while (moves.size() < 80 && !game->IsCheckMate() && !game->IsStalemate()) {
						const QString move = QString::fromStdString(player.FindMove(game->GetGameRecord()));
						moves << move;
						game = GameRecord::play(moves);
						Assert::IsTrue(game != nullptr, (c.name() + ": " + moves.join(' ')).toStdWString().c_str());
						castled += game->GetGameRecord().back().IsCastlingMove();
					}
					openings.insert(moves.mid(0, 10).join(' '));
					Logger::WriteMessage((c.name() + ": " + moves.join(' ')).toStdWString().c_str());
				}
				player.KillEngine();
				Assert::IsTrue(openings.size() >= 3, L"its games are the same");
				Assert::IsTrue(castled > 0, L"it never castled");
				++played;
			}
			Assert::IsTrue(played > 0, L"no Maia network in the folder");
		}
	};
}
