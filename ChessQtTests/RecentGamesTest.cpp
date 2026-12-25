#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <CppUnitTest.h>
#include "LichessClient.h"
#include "recentgames.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// LI-15: a finished game as Lichess exports it, read into a card's words and a record to replay.
namespace RecentGamesTests
{
	static QJsonObject exported(const QJsonObject& changes = {})
	{
		QJsonObject game{
			{ "id", "iet0Heir" }, { "rated", true }, { "variant", "standard" }, { "speed", "blitz" },
			{ "createdAt", 1796156195394LL }, { "lastMoveAt", 1796156580174LL }, { "status", "mate" }, { "winner", "black" },
			{ "players", QJsonObject{
				{ "white", QJsonObject{ { "user", QJsonObject{ { "name", "Lance" }, { "title", "LM" }, { "id", "lance" } } },
				                        { "rating", 2550 }, { "ratingDiff", -8 } } },
				{ "black", QJsonObject{ { "user", QJsonObject{ { "name", "Tester" }, { "id", "tester" } } },
				                        { "rating", 1600 }, { "provisional", true }, { "ratingDiff", 8 } } } } },
			{ "clock", QJsonObject{ { "initial", 300 }, { "increment", 3 }, { "totalTime", 420 } } },
			{ "moves", "f3 e5 g4 Qh4#" }, { "lastFen", "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3" },
		};
		for (auto it = changes.begin(); it != changes.end(); ++it)
			game.insert(it.key(), it.value());
		return game;
	}

	TEST_CLASS(RecentOnlineGameTest)
	{
		LichessClient _client;

		std::optional<RecentOnlineGame> read(const QJsonObject& changes = {})
		{
			_client.setUsername("tester"); // the case doesn't matter
			return RecentOnlineGame::fromJson(exported(changes), _client);
		}

	public:
		TEST_METHOD(ACardAndItsRecord)
		{
			const auto game = read();
			Assert::IsTrue(game.has_value());
			const QVariantMap card = game->toVariant();
			Assert::AreEqual(QString("lichess-iet0Heir"), card["id"].toString());
			Assert::AreEqual(QString("Lance"), card["opponentName"].toString());
			Assert::AreEqual(QString("LM"), card["opponentTitle"].toString());
			Assert::AreEqual(QString("2550"), card["opponentRating"].toString());
			Assert::AreEqual(QString("https://lichess.org/iet0Heir"), card["gameUrl"].toString());
			Assert::AreEqual(QString("0-1"), card["result"].toString());
			Assert::AreEqual(QString("checkmate"), card["ending"].toString());
			Assert::AreEqual(300, card["clockLimitSec"].toInt(), L"seconds, unlike gameFull");
			Assert::AreEqual(4, card["plyCount"].toInt());
			Assert::IsFalse(card["playerPlaysWhite"].toBool());
			Assert::IsTrue(card["canOpen"].toBool() && card["onlineRated"].toBool() && card["finished"].toBool());
			Assert::AreEqual(exported()["lastFen"].toString(), card["fen"].toString());

			const auto record = game->record();
			Assert::IsTrue(record.has_value());
			Assert::AreEqual(QString("f2f3 e7e5 g2g4 d8h4"), record->moves.join(' '));
			Assert::AreEqual(QString("Tester wins by checkmate"), record->resultText);
			Assert::IsTrue(record->isOnline() && !record->rateable() && !record->resultRecorded);
			Assert::AreEqual(8, record->online.player(false).ratingDiff());
			Assert::IsTrue(GameRecord::fromJson(record->toJson()).replay() != nullptr, L"as a kept one");
		}

		TEST_METHOD(NotListed)
		{
			Assert::IsFalse(read({ { "status", "aborted" } }).has_value());
			Assert::IsFalse(read({ { "status", "started" } }).has_value());
			Assert::IsFalse(read({ { "moves", "" } }).has_value());
			Assert::IsFalse(read({ { "players", QJsonObject{} } }).has_value(), L"not the player's");
		}

		TEST_METHOD(ChessTheAppDoesntPlay_IsListedOnly)
		{
			const auto game = read({ { "variant", "crazyhouse" }, { "moves", "e4 d5 exd5 Qxd5 P@e4" } });
			Assert::IsTrue(game.has_value());
			Assert::IsFalse(game->canOpen());
			Assert::AreEqual(QString("Crazyhouse"), game->toVariant()["variantName"].toString());
			Assert::IsFalse(game->record().has_value());
		}

		TEST_METHOD(Chess960_FromItsStart)
		{
			const auto start = Chess::StartPosition::Chess960(564);
			const QJsonObject changes{ { "variant", "chess960" }, { "initialFen", QString::fromStdString(start.Fen()) }, { "moves", "e4 e5" } };
			const auto game = read(changes);
			Assert::IsTrue(game && game->canOpen());
			Assert::AreEqual(564, game->toVariant()["startPosition"].toInt());
			const auto record = game->record();
			Assert::IsTrue(record && record->chess960());
			Assert::AreEqual(QString("e2e4 e7e5"), record->moves.join(' '));
			QJsonObject broken = changes;
			broken["initialFen"] = "8/8/8/8/8/8/8/8 w - - 0 1";
			Assert::IsFalse(read(broken)->canOpen(), L"a start that can't be read");
		}

		// #518, the standard set-up: Lichess leaves initialFen out, or says "startpos".
		TEST_METHOD(Chess960_FromTheStandardSetUp)
		{
			for (const char* fen : { "", "startpos" }) {
				const auto game = read({ { "variant", "chess960" }, { "initialFen", fen }, { "moves", "e4 e5" } });
				Assert::IsTrue(game && game->canOpen());
				Assert::AreEqual(518, game->toVariant()["startPosition"].toInt());
				const auto record = game->record();
				Assert::IsTrue(record && record->chess960());
			}
		}

		TEST_METHOD(AMoveThatCantBePlayed_NoRecord)
		{
			const auto game = read({ { "moves", "e4 e5 Qh8" } });
			Assert::IsTrue(game && game->canOpen());
			Assert::IsFalse(game->record().has_value());
		}

		TEST_METHOD(ResultTexts)
		{
			auto text = [](const char* status, const char* winner) { return OnlineGameResult(status, winner).text("Ann", "Bob"); };
			Assert::AreEqual(QString("Bob resigned"), text("resign", "white"));
			Assert::AreEqual(QString("Ann ran out of time"), text("outoftime", "black"));
			Assert::AreEqual(QString("Draw"), text("outoftime", ""));
			Assert::AreEqual(QString("Draw by stalemate"), text("stalemate", ""));
			Assert::AreEqual(QString("Ann wins"), text("cheat", "white"));
			Assert::AreEqual(QString("*"), OnlineGameResult("aborted", "").result());
			Assert::IsFalse(OnlineGameResult("mate", "white").loserKnown(), L"no flag on a mated king");
		}
	};
}
