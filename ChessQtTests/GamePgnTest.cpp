#include <CppUnitTest.h>
#include "gamelibrary.h"
#include "gamepgn.h"
#include "EngineLevel.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// A game as PGN (BL-19 step 3): the tags of a kept game (what kind of game, the robot's Elo, the
// clock) and its moves in SAN, as a Games card's Export PGN writes them.
namespace GamePgnTests
{
	static GameRecord record(const QString& kind, bool playerWhite, const QStringList& moves)
	{
		GameRecord r;
		r.kind = kind;
		r.playerPlaysWhite = playerWhite;
		r.opponentName = kind == QLatin1String("computer") ? QStringLiteral("Robot") : QStringLiteral("Bob");
		r.level = kind == QLatin1String("computer") ? 4 : 0;
		r.startedAt = QDateTime(QDate(2026, 11, 14), QTime(18, 0));
		r.moves = moves;
		return r;
	}

	static bool has(const QString& text, const QString& part) { return text.contains(part); }

	TEST_CLASS(GamePgnTest)
	{
	public:
		TEST_METHOD(TwoPlayerGame_TagsMovesAndResult)
		{
			GameRecord r = record("local", false, { "f2f3", "e7e5", "g2g4", "d8h4" });
			r.finished = true;
			r.result = QStringLiteral("0-1");
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(pgn.has_value());
			const QString text = pgn->text();
			Assert::IsTrue(has(text, "[Event \"Casual two-player game\"]"), text.toStdWString().c_str());
			Assert::IsTrue(has(text, "[Date \"2026.11.14\"]"));
			Assert::IsTrue(has(text, "[White \"Bob\"]"), L"the player plays Black");
			Assert::IsTrue(has(text, "[Black \"Alice\"]"));
			Assert::IsTrue(has(text, "[Result \"0-1\"]"));
			Assert::IsTrue(has(text, "[TimeControl \"-\"]"), L"no clock");
			Assert::IsFalse(has(text, "Elo"));
			Assert::IsTrue(has(text, "1. f3 e5 2. g4 Qh4# 0-1"), text.toStdWString().c_str());
			Assert::AreEqual(QStringLiteral("Bob vs Alice 2026-11-14.pgn"), pgn->fileName());
		}

		// LI-01A: as lichess.org writes a Chess960 game: Variant, SetUp and the start FEN; castling O-O.
		TEST_METHOD(Chess960_VariantSetUpAndFen)
		{
			GameRecord r = record("local", true, {});
			r.setStartPosition(Chess::StartPosition::Chess960(3));
			r.moves = { "f1g1", "f8g8" };
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(pgn.has_value());
			const QString text = pgn->text();
			Assert::IsTrue(has(text, "[Variant \"Chess960\"]"), text.toStdWString().c_str());
			Assert::IsTrue(has(text, "[SetUp \"1\"]"));
			Assert::IsTrue(has(text, "[FEN \"bqnnrkrb/pppppppp/8/8/8/8/PPPPPPPP/BQNNRKRB w KQkq - 0 1\"]"));
			Assert::IsTrue(has(text, "1. O-O O-O *"), text.toStdWString().c_str());

			const auto standard = GamePgn::ofRecord(record("local", true, { "e2e4" }), QStringLiteral("Alice"));
			Assert::IsFalse(has(standard->text(), "Variant"));
			Assert::IsFalse(has(standard->text(), "FEN"));
		}

		TEST_METHOD(RobotGame_EventLevelEloAndClock)
		{
			GameRecord r = record("computer", true, { "e2e4", "e7e5" });
			r.clockLimitSec = 300;
			r.clockIncSec = 3;
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(pgn.has_value());
			const Chess::EngineLevel level(4);
			Assert::AreEqual(QStringLiteral("Casual game vs the robot, level 4 (%1)").arg(QString::fromUtf8(level.Name())), pgn->event());
			Assert::AreEqual(0, pgn->whiteElo(), L"the player's Elo: only in a rated game");
			Assert::AreEqual(level.DisplayElo(), pgn->blackElo(), L"the robot plays Black");
			Assert::AreEqual(QStringLiteral("300+3"), pgn->timeControl());
			const QString text = pgn->text();
			Assert::IsTrue(has(text, QStringLiteral("[BlackElo \"%1\"]").arg(level.DisplayElo())));
			Assert::IsTrue(has(text, "[TimeControl \"300+3\"]"));
			Assert::IsTrue(has(text, "[Result \"*\"]"), L"unfinished");
			Assert::IsTrue(has(text, "1. e4 e5 *"), text.toStdWString().c_str());
			Assert::IsTrue(has(text, "[Black \"Stockfish\"]"), L"BL-06: a game from before it was the bundled Stockfish's");
		}

		// BL-06 D: the robot's tag is its engine; another engine than the bundled one has no Elo (the levels' is
		// Stockfish's).
		TEST_METHOD(RobotGame_TheEngineIsTheRobotsName)
		{
			GameRecord r = record("computer", true, { "e2e4", "e7e5" });
			r.engines = RobotEngines(RobotEngine(QStringLiteral("Stockfish 17.1"), QStringLiteral("the Stockfish developers"), true));
			auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(has(pgn->text(), "[Black \"Stockfish 17.1\"]"), pgn->text().toStdWString().c_str());
			Assert::AreEqual(Chess::EngineLevel(4).DisplayElo(), pgn->blackElo());

			r.engines = RobotEngines(RobotEngine(QStringLiteral("Lc0 v0.32.1"), QStringLiteral("The LCZero Authors."), false));
			pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			const QString text = pgn->text();
			Assert::IsTrue(has(text, "[Black \"Lc0 v0.32.1\"]"), text.toStdWString().c_str());
			Assert::AreEqual(0, pgn->blackElo());
			Assert::IsFalse(has(text, "BlackElo"));
			Assert::IsTrue(has(text, "level 4"), L"the Event still names the level");
		}

		// BL-54: a character by its name and its engine, without an Elo.
		TEST_METHOD(CharacterGame_ItsNameAndEngine)
		{
			GameRecord r = record("computer", true, { "e2e4", "e7e5" });
			r.level = 0;
			r.character = GameCharacter(QStringLiteral("ember"), QStringLiteral("Ember"));
			r.engines = RobotEngines(RobotEngine(QStringLiteral("Stockfish 17.1"), QStringLiteral("the Stockfish developers"), true));
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			const QString text = pgn->text();
			Assert::AreEqual(QStringLiteral("Casual game vs Ember"), pgn->event());
			Assert::IsTrue(has(text, "[Black \"Ember (Stockfish 17.1)\"]"), text.toStdWString().c_str());
			Assert::IsFalse(has(text, "BlackElo"));
		}

		// A rated game (step 5): the player's rating before it.
		TEST_METHOD(RatedRobotGame_PlayerElo)
		{
			GameRecord r = record("computer", true, { "e2e4", "e7e5" });
			r.rated = true;
			r.ratingBefore = 1234;
			r.ratingChange = 12;
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::AreEqual(1234, pgn->whiteElo(), L"the player plays White");
			Assert::AreEqual(Chess::EngineLevel(4).DisplayElo(), pgn->blackElo());
			Assert::IsTrue(has(pgn->text(), "[WhiteElo \"1234\"]"));
		}

		TEST_METHOD(DamagedRecord_NoPgn)
		{
			Assert::IsFalse(GamePgn::ofRecord(record("local", true, { "e2e4", "e7e5", "e4e6" }), "Alice").has_value(),
				L"a move that can't be played");
		}

		TEST_METHOD(LichessGame_SiteAndNoTimeControl)
		{
			GamePgn pgn("Alice", "Bob", { "e4" });
			pgn.setTimeControl(180, 2);
			pgn.setOnlineGame("https://lichess.org/abcd1234");
			const QString text = pgn.text();
			Assert::IsTrue(has(text, "[Site \"https://lichess.org/abcd1234\"]"));
			Assert::IsFalse(has(text, "TimeControl"), L"Lichess's own PGN has it");
			Assert::IsTrue(has(text, "[Date \"????.??.??\"]"), L"no date given");
		}

		// LI-14: a kept Lichess game as lichess.org's PGN has it: the Lichess names (the player's too, not
		// the profile's), the Event, both ratings from before the game, the record's clock.
		TEST_METHOD(LichessRecord_SiteEventNamesEloAndClock)
		{
			GameRecord r = record("online", false, { "e2e4", "e7e5" });
			r.opponentName = QStringLiteral("Magnus");
			r.finished = true;
			r.result = QStringLiteral("1-0");
			r.clockLimitSec = 600;
			r.clockIncSec = 5;
			r.online = OnlineGameInfo("lichess", "Lichess", "https://lichess.org/abcd1234", "abcd1234", true, "rapid", 0,
				OnlinePlayer::fromJson(QJsonObject{ { "name", "Magnus" }, { "title", "GM" }, { "rating", 2850 } }),
				OnlinePlayer::fromJson(QJsonObject{ { "name", "alice_lichess" }, { "rating", 1500 } }));
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(pgn.has_value());
			const QString text = pgn->text();
			Assert::AreEqual(QStringLiteral("Rated Rapid game"), pgn->event());
			Assert::IsTrue(has(text, "[Site \"https://lichess.org/abcd1234\"]"), text.toStdWString().c_str());
			Assert::IsTrue(has(text, "[White \"Magnus\"]"));
			Assert::IsTrue(has(text, "[Black \"alice_lichess\"]"), L"the player's Lichess name");
			Assert::IsTrue(has(text, "[WhiteElo \"2850\"]"));
			Assert::IsTrue(has(text, "[BlackElo \"1500\"]"));
			Assert::IsTrue(has(text, "[TimeControl \"600+5\"]"));
			Assert::IsTrue(has(text, "1. e4 e5 1-0"), text.toStdWString().c_str());
			Assert::IsFalse(has(text, "RatingDiff"), L"no change known yet");

			// LI-20: the rating changes, once the export told them, as lichess.org writes them.
			r.online.setRatingDiffs(0, -6);
			const QString withDiffs = GamePgn::ofRecord(r, QStringLiteral("Alice"))->text();
			Assert::IsTrue(has(withDiffs, "[WhiteRatingDiff \"+0\"]"), withDiffs.toStdWString().c_str());
			Assert::IsTrue(has(withDiffs, "[BlackRatingDiff \"-6\"]"));
			Assert::IsTrue(withDiffs.indexOf("[BlackElo") < withDiffs.indexOf("[WhiteRatingDiff"), L"after the Elo, as Lichess");

			// A casual correspondence game against an anonymous player, without ratings.
			r.clockLimitSec = r.clockIncSec = 0;
			r.opponentName = QStringLiteral("Anonymous");
			r.online = OnlineGameInfo("lichess", "Lichess", "https://lichess.org/efgh5678", "efgh5678", false, "correspondence", 3, OnlinePlayer(),
				OnlinePlayer::fromJson(QJsonObject{ { "name", "alice_lichess" } }));
			const QString casual = GamePgn::ofRecord(r, QStringLiteral("Alice"))->text();
			Assert::IsTrue(has(casual, "[Event \"Casual Correspondence game\"]"), casual.toStdWString().c_str());
			Assert::IsTrue(has(casual, "[White \"Anonymous\"]"));
			Assert::IsFalse(has(casual, "Elo"));
			Assert::IsTrue(has(casual, "[TimeControl \"-\"]"));

			// A Chess960 game: lichess.org names it by the variant, not the speed (review of #250-#252).
			GameRecord c960 = record("online", true, { "f1g1", "f8g8" });
			c960.setStartPosition(Chess::StartPosition::Chess960(3));
			c960.online = OnlineGameInfo("lichess", "Lichess", "https://lichess.org/c9600001", "c9600001", true, "blitz", 0, OnlinePlayer(), OnlinePlayer());
			const auto pgn960 = GamePgn::ofRecord(c960, QStringLiteral("Alice"));
			Assert::IsTrue(pgn960.has_value());
			Assert::AreEqual(QStringLiteral("Rated Chess960 game"), pgn960->event());
			Assert::IsTrue(has(pgn960->text(), "[Variant \"Chess960\"]"));
		}

		TEST_METHOD(SetMoves_PositionAfterThem)
		{
			GameRecord r;
			Assert::IsTrue(r.setMoves({ "e2e4" }));
			Assert::AreEqual(1, r.plyCount());
			Assert::IsTrue(r.fen.startsWith("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b"), r.fen.toStdWString().c_str());
			Assert::IsFalse(r.setMoves({ "e2e5" }), L"not a legal move");
			Assert::AreEqual(1, r.plyCount(), L"unchanged");
		}

		// BL-52: a level names its engine and has its Elo on the bundled one; a character has none.
		TEST_METHOD(RobotVsRobot_BothNamedWithTheirEngines)
		{
			GameRecord r = record("robots", true, { "f2f3", "e7e5", "g2g4", "d8h4" });
			r.white = RobotSide(3, GameCharacter(), RobotEngines(RobotEngine("Stockfish 17.1", "", true)));
			r.black = RobotSide(0, GameCharacter("maia-1100", "Maia 1100"), RobotEngines(RobotEngine("Lc0 v0.32.1", "", false)));
			r.finished = true;
			r.result = QStringLiteral("0-1");
			const auto pgn = GamePgn::ofRecord(r, QStringLiteral("Alice"));
			Assert::IsTrue(pgn.has_value());
			const QString text = pgn->text();
			Assert::IsTrue(has(text, "[Event \"Casual robot vs robot game\"]"), text.toStdWString().c_str());
			Assert::IsTrue(has(text, "[White \"Stockfish 17.1 level 3\"]"));
			Assert::IsTrue(has(text, "[Black \"Maia 1100 (Lc0 v0.32.1)\"]"));
			Assert::AreEqual(Chess::EngineLevel(3).DisplayElo(), pgn->whiteElo());
			Assert::AreEqual(0, pgn->blackElo());
			Assert::IsFalse(has(text, "Alice"));
		}
	};
}
