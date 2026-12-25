#include <QObject>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>
#include <memory>
#include <CppUnitTest.h>
#include "LichessClient.h"
#include "LichessServer.h"
#include "TestSupport.h"
#include "FakeLichess.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// ---------------------------------------------------------------------------
// Unit tests — pure static methods, no network, no event loop needed
// ---------------------------------------------------------------------------
namespace LichessTests
{
	TEST_CLASS(LichessStaticTests)
	{
		LichessClient _client;

	public:

		// gameIdFromUrl —————————————————————————————————————————————————————

		TEST_METHOD(GameIdFromUrl_FullUrl_ReturnsId)
		{
			auto id = _client.gameIdFromUrl("https://lichess.org/AbCdEfGh");
			Assert::AreEqual(QString("AbCdEfGh"), id);
		}

		TEST_METHOD(GameIdFromUrl_FullUrlWithColorSuffix_ReturnsId)
		{
			auto id = _client.gameIdFromUrl("https://lichess.org/AbCdEfGh/white");
			Assert::AreEqual(QString("AbCdEfGh"), id);
		}

		// The links Lichess gives out for an open challenge (bug: "…/game/<id>" was rejected).
		TEST_METHOD(GameIdFromUrl_ChallengeLink_ReturnsId)
		{
			Assert::AreEqual(QString("aEPqtBMc"), _client.gameIdFromUrl("https://lichess.org/game/aEPqtBMc"));
			Assert::AreEqual(QString("OHp33WmD"), _client.gameIdFromUrl("https://lichess.org/game/OHp33WmD?color=white"));
		}

		TEST_METHOD(ColorFromUrl_PlayerLinks_Test)
		{
			Assert::AreEqual(QString("black"), LichessServer().colorFromUrl("https://lichess.org/game/OHp33WmD?color=black"));
			Assert::AreEqual(QString("white"), LichessServer().colorFromUrl("https://lichess.org/game/OHp33WmD?color=white"));
			Assert::AreEqual(QString("black"), LichessServer().colorFromUrl("https://lichess.org/AbCdEfGh/black"));
			Assert::IsTrue(LichessServer().colorFromUrl("https://lichess.org/game/OHp33WmD").isEmpty(), L"random: no side");
			Assert::IsTrue(LichessServer().colorFromUrl("AbCdEfGh").isEmpty());
			Assert::IsTrue(LichessServer().colorFromUrl("https://lichess.org/whitexyz").isEmpty(), L"an id, not a side");
		}

		TEST_METHOD(GameIdFromUrl_BareId_ReturnsSame)
		{
			auto id = _client.gameIdFromUrl("AbCdEfGh");
			Assert::AreEqual(QString("AbCdEfGh"), id);
		}

		TEST_METHOD(GameIdFromUrl_BareIdWithSpaces_ReturnsTrimmed)
		{
			auto id = _client.gameIdFromUrl("  AbCdEfGh  ");
			Assert::AreEqual(QString("AbCdEfGh"), id);
		}

		TEST_METHOD(GameIdFromUrl_TooShort_ReturnsEmpty)
		{
			auto id = _client.gameIdFromUrl("AbCdEfG");  // 7 chars
			Assert::IsTrue(id.isEmpty(), L"7-char string should not match");
		}

		TEST_METHOD(GameIdFromUrl_TooLong_ReturnsEmpty)
		{
			auto id = _client.gameIdFromUrl("AbCdEfGhI");  // 9 chars
			Assert::IsTrue(id.isEmpty(), L"9-char bare string should not match");
		}

		TEST_METHOD(GameIdFromUrl_NonAlphanumeric_ReturnsEmpty)
		{
			auto id = _client.gameIdFromUrl("Ab!dEfGh");
			Assert::IsTrue(id.isEmpty(), L"Special chars should not match");
		}

		TEST_METHOD(GameIdFromUrl_Empty_ReturnsEmpty)
		{
			auto id = _client.gameIdFromUrl("");
			Assert::IsTrue(id.isEmpty());
		}

		// encryptToken / decryptToken ————————————————————————————————————————

		TEST_METHOD(EncryptDecryptToken_TypicalToken_RoundTrips)
		{
			const QString token = "lip_AbCdEf1234567890";
			const QString cipher = _client.encryptToken(token);
			Assert::IsFalse(cipher.isEmpty(), L"Encrypted token must not be empty");

			const QString recovered = _client.decryptToken(cipher);
			Assert::AreEqual(token, recovered);
		}

		TEST_METHOD(DecryptToken_EmptyInput_ReturnsEmpty)
		{
			const QString result = _client.decryptToken("");
			Assert::IsTrue(result.isEmpty());
		}

		TEST_METHOD(EncryptDecryptToken_SpecialChars_RoundTrips)
		{
			const QString token = QString::fromUtf8("tok\xC3\xA9n with spaces & symbols!");
			const QString cipher = _client.encryptToken(token);
			const QString recovered = _client.decryptToken(cipher);
			Assert::AreEqual(token, recovered);
		}
		// resolveIsWhite ————————————————————————————————————————————————————

		// myColor present — takes priority over everything else
		TEST_METHOD(ResolveIsWhite_MyColorWhite_ReturnsTrue)
		{
			Assert::IsTrue(LichessClient::resolveIsWhite("white", "opponent", "me"));
		}

		TEST_METHOD(ResolveIsWhite_MyColorBlack_ReturnsFalse)
		{
			Assert::IsFalse(LichessClient::resolveIsWhite("black", "opponent", "me"));
		}

		// myColor absent — fall back to username vs whiteId
		TEST_METHOD(ResolveIsWhite_NoMyColor_UsernameMatchesWhite_ReturnsTrue)
		{
			Assert::IsTrue(LichessClient::resolveIsWhite("", "vgerman256", "vgerman256"));
		}

		TEST_METHOD(ResolveIsWhite_NoMyColor_UsernameIsBlack_ReturnsFalse)
		{
			Assert::IsFalse(LichessClient::resolveIsWhite("", "opponent", "vgerman256"));
		}

		// myColor absent AND no username — default white
		TEST_METHOD(ResolveIsWhite_NoMyColor_NoUsername_DefaultsToWhite)
		{
			Assert::IsTrue(LichessClient::resolveIsWhite("", "anyone", ""));
		}

		// myColor takes priority even when username would disagree
		TEST_METHOD(ResolveIsWhite_MyColorBlack_IgnoresUsername)
		{
			// Username matches white.id but myColor says black — myColor wins
			Assert::IsFalse(LichessClient::resolveIsWhite("black", "me", "me"));
		}

		// parseRematchInfo ——————————————————————————————————————————————————

		static QJsonObject Json(const char* text)
		{
			return QJsonDocument::fromJson(QByteArray(text)).object();
		}

		TEST_METHOD(ParseRematchInfo_RegisteredOpponent_IdNameClockVariant)
		{
			auto info = LichessClient::parseRematchInfo(Json(R"({
				"type": "gameFull", "id": "AbCdEfGh",
				"variant": { "key": "chess960", "name": "Chess960" },
				"initialFen": "bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1",
				"clock": { "initial": 300000, "increment": 3000 },
				"white": { "id": "me", "name": "Me" },
				"black": { "id": "friend", "name": "Friend" }
			})"), "me");

			Assert::IsTrue(info.valid);
			Assert::AreEqual(QString("AbCdEfGh"), info.gameId);
			Assert::IsTrue(info.playedAsWhite);
			Assert::AreEqual(QString("friend"), info.opponentId);
			Assert::AreEqual(QString("Friend"), info.opponentName);
			Assert::AreEqual(300, info.clockLimitSec);
			Assert::AreEqual(3, info.clockIncrementSec);
			Assert::AreEqual(0, info.days);
			Assert::AreEqual(QString("chess960"), info.variant);
			Assert::AreEqual(QString("bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1"), info.startFen,
				L"LI-01A: a Chess960 rematch keeps the position");
		}

		TEST_METHOD(ParseRematchInfo_AnonymousOpponent_EmptyId_Test)
		{
			auto info = LichessClient::parseRematchInfo(Json(R"({
				"variant": { "key": "standard" },
				"initialFen": "startpos",
				"clock": { "initial": 600000, "increment": 0 },
				"white": {},
				"black": { "id": "me", "name": "Me" }
			})"), "me");

			Assert::IsTrue(info.valid);
			Assert::IsFalse(info.playedAsWhite);
			Assert::IsTrue(info.opponentId.isEmpty(), L"Anonymous player has no id");
			Assert::AreEqual(QString("Anonymous"), info.opponentName);
			Assert::AreEqual(QString("standard"), info.variant);
			Assert::IsTrue(info.startFen.isEmpty(), L"the standard start: no fen with the rematch");
		}

		TEST_METHOD(ParseRematchInfo_Correspondence_DaysNoClock_Test)
		{
			auto info = LichessClient::parseRematchInfo(Json(R"({
				"daysPerTurn": 3,
				"white": { "id": "friend", "name": "Friend" },
				"black": { "id": "me", "name": "Me" }
			})"), "me");

			Assert::IsTrue(info.valid);
			Assert::AreEqual(0, info.clockLimitSec);
			Assert::AreEqual(3, info.days);
			Assert::AreEqual(QString("standard"), info.variant, L"Missing variant defaults to standard");
		}

		TEST_METHOD(ParseRematchInfo_LichessAi_NotRematchable_Test)
		{
			auto info = LichessClient::parseRematchInfo(Json(R"({
				"white": { "id": "me", "name": "Me" },
				"black": { "aiLevel": 3 }
			})"), "me");

			Assert::IsFalse(info.valid);
		}

		// isRematchOffer ————————————————————————————————————————————————————

		TEST_METHOD(IsRematchOffer_OpponentsOfferAfterOurGame_True)
		{
			Assert::IsTrue(LichessClient::isRematchOffer(Json(R"({
				"id": "NeXtGaMe", "rematchOf": "AbCdEfGh",
				"challenger": { "id": "friend" }, "destUser": { "id": "me" }
			})"), "AbCdEfGh", "me"));
		}

		TEST_METHOD(IsRematchOffer_OfAnotherGame_False)
		{
			Assert::IsFalse(LichessClient::isRematchOffer(Json(R"({
				"id": "NeXtGaMe", "rematchOf": "OtHeRgAm", "challenger": { "id": "friend" }
			})"), "AbCdEfGh", "me"));
		}

		TEST_METHOD(IsRematchOffer_PlainChallenge_False)
		{
			Assert::IsFalse(LichessClient::isRematchOffer(Json(R"({
				"id": "NeXtGaMe", "challenger": { "id": "friend" }
			})"), "AbCdEfGh", "me"));
		}

		TEST_METHOD(IsRematchOffer_OurOwnOffer_False)
		{
			Assert::IsFalse(LichessClient::isRematchOffer(Json(R"({
				"id": "NeXtGaMe", "rematchOf": "AbCdEfGh", "challenger": { "id": "me" }
			})"), "AbCdEfGh", "me"));
		}

		TEST_METHOD(IsRematchOffer_NoLastGame_False)
		{
			Assert::IsFalse(LichessClient::isRematchOffer(Json(R"({
				"id": "NeXtGaMe", "rematchOf": "", "challenger": { "id": "friend" }
			})"), "", "me"));
		}

		// parseRatings ———————————————————————————————————————————————————————

		TEST_METHOD(ParseRatings_PoolsWithARating_ProvisionalKept)
		{
			auto ratings = LichessClient::parseRatings(Json(R"({
				"username": "Me",
				"perfs": {
					"blitz":  { "games": 214, "rating": 1612, "rd": 60, "prog": 12 },
					"rapid":  { "games": 3, "rating": 1500, "rd": 300, "prov": true },
					"chess960": { "games": 12, "rating": 1480, "rd": 110 },
					"puzzle": { "games": 10, "rating": 1900 },
					"storm":  { "runs": 4, "score": 20 }
				}
			})"));

			Assert::AreEqual(3, (int)ratings.size(), L"blitz, rapid and chess960; puzzle and storm aren't games");
			Assert::AreEqual(1480, ratings.value("chess960").toMap().value("rating").toInt(), L"LI-01A");
			const auto blitz = ratings.value("blitz").toMap();
			Assert::AreEqual(1612, blitz.value("rating").toInt());
			Assert::AreEqual(214, blitz.value("games").toInt());
			Assert::IsFalse(blitz.value("prov").toBool());
			Assert::IsTrue(ratings.value("rapid").toMap().value("prov").toBool());
		}

		TEST_METHOD(ParseRatings_NoPerfs_Empty)
		{
			Assert::IsTrue(LichessClient::parseRatings(Json(R"({ "username": "Me" })")).isEmpty());
		}

		// parseOngoingGames (LI-04) ———————————————————————————————————————————

		TEST_METHOD(ParseOngoingGames_PlayerAnonymousAiAndVariants_Test)
		{
			auto games = LichessClient().parseOngoingGames(Json(R"({
				"nbMyTurn": 1,
				"nowPlaying": [
					{ "gameId": "rapid001", "fullId": "rapid001abcd", "color": "white", "fen": "x", "lastMove": "e7e5",
					  "isMyTurn": true, "secondsLeft": 540, "hasMoved": true, "rated": true,
					  "opponent": { "id": "friend", "username": "Friend", "rating": 1650 },
					  "speed": "rapid", "source": "friend", "variant": { "key": "standard", "name": "Standard" } },
					{ "gameId": "corr0001", "color": "black", "isMyTurn": false, "secondsLeft": 190000,
					  "opponent": { "id": null, "username": "Anonymous" },
					  "speed": "correspondence", "source": "friend", "variant": { "key": "standard" } },
					{ "gameId": "aigame01", "color": "white", "isMyTurn": true,
					  "opponent": { "id": null, "username": "AI", "ai": 3 },
					  "speed": "correspondence", "source": "ai", "variant": { "key": "standard" } },
					{ "gameId": "c960game", "color": "white", "isMyTurn": true, "secondsLeft": 600,
					  "opponent": { "id": "x", "username": "X" },
					  "speed": "rapid", "source": "friend", "variant": { "key": "chess960" } }
				]
			})"));

			Assert::AreEqual(4, (int)games.size());
			const auto rapid = games[0].toMap();
			Assert::AreEqual(QString("rapid001"), rapid.value("gameId").toString(), L"Lichess's order kept");
			Assert::AreEqual(QString("white"), rapid.value("color").toString());
			Assert::AreEqual(QString("Friend"), rapid.value("opponentName").toString());
			Assert::AreEqual(1650, rapid.value("opponentRating").toInt());
			Assert::IsTrue(rapid.value("isMyTurn").toBool());
			Assert::AreEqual(QString("9 min"), rapid.value("timeLeftText").toString());
			Assert::IsTrue(rapid.value("canPlayHere").toBool());
			Assert::AreEqual(QString("e7e5"), rapid.value("lastMove").toString());

			const auto corr = games[1].toMap();
			Assert::AreEqual(QString("Anonymous"), corr.value("opponentName").toString());
			Assert::AreEqual(QString("2 days"), corr.value("timeLeftText").toString());
			Assert::IsTrue(corr.value("canPlayHere").toBool());

			const auto ai = games[2].toMap();
			Assert::AreEqual(QString("Lichess AI level 3"), ai.value("opponentName").toString());
			Assert::IsTrue(ai.value("opponentIsAi").toBool());
			Assert::AreEqual(-1, ai.value("secondsLeft").toInt(), L"no clock");
			Assert::IsTrue(ai.value("timeLeftText").toString().isEmpty());

			Assert::IsTrue(games[3].toMap().value("canPlayHere").toBool(), L"Chess960 (LI-01A stage 2)");
			Assert::AreEqual(QString("chess960"), games[3].toMap().value("variant").toString());
		}

		// LI-01A: standard and Chess960 only; the Board API would play the rest, Chess++ doesn't.
		TEST_METHOD(ParseOngoingGames_VariantsPlayedHere_Test)
		{
			auto games = LichessClient().parseOngoingGames(Json(R"({ "nowPlaying": [
				{ "gameId": "std00001", "speed": "rapid", "source": "friend", "variant": { "key": "standard" } },
				{ "gameId": "c9600001", "speed": "correspondence", "source": "friend", "variant": "chess960" },
				{ "gameId": "zh000001", "speed": "rapid", "source": "friend", "variant": { "key": "crazyhouse" } },
				{ "gameId": "fpos0001", "speed": "rapid", "source": "friend", "variant": { "key": "fromPosition" } },
				{ "gameId": "none0001", "speed": "rapid", "source": "friend" }
			] })"));

			Assert::AreEqual(5, (int)games.size());
			Assert::IsTrue(games[0].toMap().value("canPlayHere").toBool());
			Assert::IsTrue(games[1].toMap().value("canPlayHere").toBool(), L"a plain string too");
			Assert::AreEqual(QString("Chess960"), games[1].toMap().value("variantName").toString(), L"Lichess's name, for the cards");
			Assert::IsFalse(games[2].toMap().value("canPlayHere").toBool());
			Assert::IsFalse(games[3].toMap().value("canPlayHere").toBool(), L"no general FEN start");
			Assert::IsTrue(games[4].toMap().value("canPlayHere").toBool(), L"no variant: standard");
			Assert::AreEqual(QString("standard"), games[4].toMap().value("variant").toString());
		}

		TEST_METHOD(VariantName_LichessNames_Test)
		{
			Assert::AreEqual(QString("Chess960"), LichessClient::variantName("chess960"));
			Assert::AreEqual(QString("Standard"), LichessClient::variantName("standard"));
			Assert::AreEqual(QString("King of the Hill"), LichessClient::variantName("kingOfTheHill"));
			Assert::AreEqual(QString("Three-check"), LichessClient::variantName("threeCheck"));
			Assert::AreEqual(QString("Racing Kings"), LichessClient::variantName("racingKings"));
			Assert::AreEqual(QString("Crazyhouse"), LichessClient::variantName("crazyhouse"));
			Assert::AreEqual(QString("Newvariant"), LichessClient::variantName("newvariant"), L"an unknown key, capitalised");
			Assert::IsTrue(LichessServer().playsVariant("standard") && LichessServer().playsVariant("chess960"));
			Assert::IsFalse(LichessServer().playsVariant("crazyhouse") || LichessServer().playsVariant("fromPosition"));
		}

		// LI-18 step 5: what Lichess allows, as QML reads it (its traits).
		TEST_METHOD(LichessServer_Traits_Test)
		{
			const OnlineTraits traits = LichessServer().traits();
			Assert::IsTrue(traits.browserSignIn() && traits.tokenSignIn(), L"browser and token");
			Assert::IsFalse(traits.guestSignIn() || traits.serverAddress(), L"no guests, a fixed address");
			Assert::AreEqual(QString("https://lichess.org/account/oauth/token"), traits.tokenPageUrl());
			Assert::IsFalse(traits.fastSpeeds(), L"the Board API: no Bullet, Blitz only in direct challenges");
			Assert::IsTrue(traits.clocks().isEmpty(), L"any clock");
			Assert::IsTrue(traits.chess960() && traits.correspondence());
			Assert::AreEqual(QString("standard,chess960"), traits.variants().join(','));
			Assert::IsTrue(traits.gamePage() && traits.analysisPage() && traits.rematchOffers());

			const OnlineTraits none; // a server that sets nothing: standard chess only, no pages
			Assert::AreEqual(QString("standard"), none.variants().join(','));
			Assert::IsFalse(none.chess960() || none.gamePage() || none.analysisPage() || none.tokenSignIn());
			Assert::IsFalse(OnlineTraits().setGamePage(false, true).analysisPage(), L"no analysis without a game page");
		}

		// The Board API: Rapid, Classical, Correspondence; Blitz only in direct challenges and vs AI.
		TEST_METHOD(ParseOngoingGames_SpeedsTheBoardApiPlays_Test)
		{
			auto games = LichessClient().parseOngoingGames(Json(R"({ "nowPlaying": [
				{ "gameId": "blitzFrn", "speed": "blitz",  "source": "friend", "variant": { "key": "standard" } },
				{ "gameId": "blitzLob", "speed": "blitz",  "source": "lobby",  "variant": { "key": "standard" } },
				{ "gameId": "bulletLo", "speed": "bullet", "source": "lobby",  "variant": { "key": "standard" } },
				{ "gameId": "classicL", "speed": "classical", "source": "lobby", "variant": { "key": "standard" } },
				{ "gameId": "blitzApi", "speed": "blitz",  "source": "api",    "variant": { "key": "standard" } }
			] })"));

			Assert::AreEqual(5, (int)games.size());
			Assert::IsTrue(games[0].toMap().value("canPlayHere").toBool());
			Assert::IsFalse(games[1].toMap().value("canPlayHere").toBool());
			Assert::IsFalse(games[2].toMap().value("canPlayHere").toBool());
			Assert::IsTrue(games[3].toMap().value("canPlayHere").toBool());
			Assert::IsTrue(games[4].toMap().value("canPlayHere").toBool(), L"an API challenge or bulk pairing");
		}

		TEST_METHOD(ParseOngoingGames_NoGames_Empty)
		{
			Assert::IsTrue(LichessClient().parseOngoingGames(Json(R"({ "nbMyTurn": 0, "nowPlaying": [] })")).isEmpty());
			Assert::IsTrue(LichessClient().parseOngoingGames(Json(R"({})")).isEmpty());
		}

		// Another profile's account (or none): the games shown belong to the old one.
		TEST_METHOD(OngoingGames_TokenChange_ClearsTheList_Test)
		{
			LichessClient client;
			client.setOngoingGames(client.parseOngoingGames(Json(R"({ "nowPlaying": [
				{ "gameId": "rapid001", "speed": "rapid", "variant": { "key": "standard" } } ] })")));
			Assert::AreEqual(1, (int)client.ongoingGames().size());

			client.setToken("another-account-token");

			Assert::IsTrue(client.ongoingGames().isEmpty());
			Assert::IsFalse(client.ongoingGamesLoading());
			client.setToken({}); // no network call was made: nothing to clean up
		}

		// It goes into the URL of the challenge.
		TEST_METHOD(IsUsername_Test)
		{
			const LichessClient client;
			Assert::IsTrue(client.isUsername("DrNykterstein"));
			Assert::IsTrue(client.isUsername("a_b-3"));
			Assert::IsTrue(client.isUsername("ab"));
			Assert::IsTrue(client.isUsername(QString(30, 'x')));
			Assert::IsFalse(client.isUsername(""));
			Assert::IsFalse(client.isUsername("a"));
			Assert::IsFalse(client.isUsername(QString(31, 'x')));
			Assert::IsFalse(client.isUsername("two words"));
			Assert::IsFalse(client.isUsername("../account"));
			Assert::IsFalse(client.isUsername("name?x=1"));
			Assert::IsFalse(client.isUsername("name\n"));
			Assert::IsFalse(client.isUsername(QStringLiteral(u"\u041E\u043B\u044C\u0433\u0430")), L"Latin letters only on Lichess");
			Assert::IsFalse(client.isUsername("open"), L"/api/challenge/open is another call");
			Assert::IsFalse(client.isUsername("ai"), L"/api/challenge/ai is another call");
		}

		TEST_METHOD(NeedsKeepAlive_OnlyWithAClock_Test)
		{
			RematchInfo game;
			Assert::IsFalse(LichessClient::needsKeepAlive(game), L"unlimited");
			game.days = 3;
			Assert::IsFalse(LichessClient::needsKeepAlive(game), L"correspondence");
			game = {};
			game.clockLimitSec = 300;
			Assert::IsTrue(LichessClient::needsKeepAlive(game));
			game = {};
			game.clockIncrementSec = 1; // 0+1
			Assert::IsTrue(LichessClient::needsKeepAlive(game));
		}

		// A bad name never reaches Lichess: the error comes at once.
		TEST_METHOD(ChallengePlayer_BadName_ErrorWithoutARequest_Test)
		{
			LichessClient client;
			QStringList errors;
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { errors << message; });
			client.challengePlayer("../account", 300, 3, 0, "random");
			Assert::AreEqual(1, (int)errors.size());
		}

		TEST_METHOD(TimeLeftText_Units_Test)
		{
			Assert::AreEqual(QString("45 s"),   LichessClient::timeLeftText(45));
			Assert::AreEqual(QString("119 s"),  LichessClient::timeLeftText(119), L"not \"1 min\"");
			Assert::AreEqual(QString("3 min"),  LichessClient::timeLeftText(200));
			Assert::AreEqual(QString("119 min"), LichessClient::timeLeftText(2 * 3600 - 1));
			Assert::AreEqual(QString("5 h"),    LichessClient::timeLeftText(5 * 3600 + 100));
			Assert::AreEqual(QString("47 h"),   LichessClient::timeLeftText(47 * 3600 + 59), L"not \"1 day\"");
			Assert::AreEqual(QString("2 days"), LichessClient::timeLeftText(2 * 86400));
			Assert::AreEqual(QString("14 days"), LichessClient::timeLeftText(14 * 86400));
			Assert::IsTrue(LichessClient::timeLeftText(-1).isEmpty(), L"no clock");
		}

		// handleGameStreamLine ————————————————————————————————————————————————

		TEST_METHOD(GameStream_GameStateWithMate_MoveBeforeEnd_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << "move " + moves; });
			QObject::connect(&client, &LichessClient::gameEnded, [&](QString status, QString winner) { events << "end " + status + " " + winner; });

			Assert::IsTrue(client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"f2f3 e7e5 g2g4","status":"started"}})"));
			events.clear(); // the resync of the moves before we joined
			// The opponent's mate comes in the same state as the end of the game.
			Assert::IsFalse(client.handleGameStreamLine(R"({"type":"gameState","moves":"f2f3 e7e5 g2g4 d8h4",
				"status":"mate","winner":"black"})"), L"the stream is over after the end");

			Assert::AreEqual(2, (int)events.size());
			Assert::AreEqual(QString("move d8h4"), events[0], L"the mating move first");
			Assert::AreEqual(QString("end mate black"), events[1]);
		}

		// The clock (LI-02): what the stream sends, in the order the connector needs it.
		struct ClockEvents {
			QStringList events;
			explicit ClockEvents(LichessClient& client) {
				QObject::connect(&client, &LichessClient::gameStarted, [this](QString, bool, QString, QString, QStringList moves) {
					events << ("started " + moves.join(' ')).trimmed();
				});
				QObject::connect(&client, &LichessClient::clockStarted, [this](qint64 limit, qint64 inc, bool days) {
					events << QString("clock %1 %2 %3").arg(limit).arg(inc).arg(days ? "days" : "real");
				});
				QObject::connect(&client, &LichessClient::opponentMoveReceived, [this](QString moves) { events << "move " + moves; });
				QObject::connect(&client, &LichessClient::clockUpdated, [this](qint64 white, qint64 black, bool whiteToMove, bool running) {
					events << QString("times %1 %2 %3 %4").arg(white).arg(black).arg(whiteToMove ? "w" : "b").arg(running ? "running" : "stopped");
				});
				QObject::connect(&client, &LichessClient::gameEnded, [this](QString status, QString) { events << "end " + status; });
			}
		};

		static void areEqual(const QStringList& expected, const QStringList& actual)
		{
			Assert::AreEqual(expected.join(" | ").toStdWString(), actual.join(" | ").toStdWString());
		}

		TEST_METHOD(GameStream_Clock_StartedBeforeTheMoves_TimesAfter_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":5000},
				"state":{"moves":"e2e4 e7e5 g1f3","wtime":590000,"btime":575000,"status":"started"}})");
			areEqual({ "started e2e4 e7e5 g1f3", "clock 600000 5000 real", "times 590000 575000 b running" }, clock.events);
		}

		// Lichess starts the clocks once both sides have moved.
		TEST_METHOD(GameStream_Clock_RunsFromThe2ndPly_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":0},
				"state":{"moves":"","wtime":600000,"btime":600000,"status":"started"}})");
			client.trackSentMove("e2e4");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","wtime":600000,"btime":600000,"status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":600000,"btime":600000,"status":"started"})");
			areEqual({ "started", "clock 600000 0 real", "times 600000 600000 w stopped", "times 600000 600000 b stopped",
			           "move e7e5", "times 600000 600000 w running" }, clock.events);
		}

		// LI-18 step 5 (the connection doc's C4): "clockPaused" (rookrelay after a restart) stops the clock
		// until a state comes without it; in the gameFull too.
		TEST_METHOD(GameStream_Clock_PausedStandsStill_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":180000,"increment":0},
				"state":{"moves":"e2e4 e7e5","wtime":170000,"btime":175000,"status":"started","clockPaused":true}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":170000,"btime":175000,"status":"started","clockPaused":true})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":170000,"btime":175000,"status":"started"})");
			areEqual({ "started e2e4 e7e5", "clock 180000 0 real", "times 170000 175000 w stopped",
			           "times 170000 175000 w stopped", "times 170000 175000 w running" }, clock.events);
		}

		// C4: "opponentLeft" (rookrelay: the opponent's account is gone): the time the game ends for us,
		// and a null that takes it back. Lichess never sends it.
		TEST_METHOD(GameStream_OpponentLeft_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QList<qint64> left;
			QObject::connect(&client, &LichessClient::opponentLeft, [&](qint64 at) { left << at; });
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4","status":"started"}})");
			Assert::IsTrue(client.handleGameStreamLine(R"({"type":"opponentLeft","forfeitAt":1795718256489})"));
			Assert::IsTrue(client.handleGameStreamLine(R"({"type":"opponentLeft","forfeitAt":null})"));
			Assert::AreEqual(2, (int)left.size());
			Assert::AreEqual(qint64(1795718256489), left[0]);
			Assert::AreEqual(qint64(0), left[1], L"null: taken back");
		}

		// Our move is on our board and switched our clock: a state from before it must not switch back.
		TEST_METHOD(GameStream_Clock_StateWithoutOurSentMove_Ignored_Test)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":0},
				"state":{"moves":"e2e4 e7e5","wtime":600000,"btime":600000,"status":"started"}})");
			ClockEvents clock(client);
			client.trackSentMove("g1f3");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":599000,"btime":600000,"status":"started","bdraw":true})");
			Assert::IsTrue(clock.events.isEmpty());
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","wtime":598000,"btime":600000,"status":"started"})");
			areEqual({ "times 598000 600000 b running" }, clock.events);
		}

		// An accepted takeback: the list first, then the times of the position it leaves.
		TEST_METHOD(GameStream_Clock_AfterATakeback_Test)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":0},
				"state":{"moves":"e2e4 e7e5 g1f3","wtime":600000,"btime":600000,"status":"started"}})");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":590000,"btime":580000,"status":"started"})");
			areEqual({ "times 590000 580000 w running" }, clock.events);
		}

		// The state that ends the game: its last move, its final times, stopped, then the end.
		TEST_METHOD(GameStream_Clock_StopsAtTheEnd_Test)
		{
			LichessClient client;
			client.setUsername("me");
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":0},
				"state":{"moves":"e2e4 e7e5","wtime":120,"btime":600000,"status":"started"}})");
			ClockEvents clock(client);
			client.trackSentMove("g1f3"); // on its way when the time ran out
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","wtime":0,"btime":600000,"status":"outoftime","winner":"black"})");
			areEqual({ "times 0 600000 w stopped", "end outoftime" }, clock.events);
		}

		TEST_METHOD(GameStream_Clock_FinishedGame_Stopped_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"clock":{"initial":600000,"increment":0},
				"state":{"moves":"e2e4 e7e5","wtime":400000,"btime":300000,"status":"resign","winner":"black"}})");
			areEqual({ "started e2e4 e7e5", "clock 600000 0 real", "times 400000 300000 w stopped", "end resign" }, clock.events);
		}

		// BotJsonView.scala: wtime and btime are the time left for the move, and it runs from the start.
		TEST_METHOD(GameStream_Clock_Correspondence_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},"daysPerTurn":14,
				"state":{"moves":"","wtime":1209000000,"btime":1209600000,"status":"started"}})");
			areEqual({ "started", "clock 1209600000 0 days", "times 1209000000 1209600000 w running" }, clock.events);
		}

		// No clock at all: Lichess sends the largest int, which isn't a time.
		TEST_METHOD(GameStream_NoClock_NoTimes_Test)
		{
			LichessClient client;
			client.setUsername("me");
			ClockEvents clock(client);
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","wtime":2147483647,"btime":2147483647,"status":"started"}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","wtime":2147483647,"btime":2147483647,"status":"started"})");
			areEqual({ "started e2e4 e7e5", "move g1f3" }, clock.events);
		}

		// BL-18: a joined game's moves come with its start, so the board shows its position at once
		// (not the start position, then every move again as the opponent's).
		TEST_METHOD(GameStream_GameFull_MovesComeWithTheStart_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString, bool, QString, QString, QStringList moves) { events << ("start " + moves.join(' ')).trimmed(); });
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << "move " + moves; });

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5 g1f3","status":"started"}})");

			LichessStaticTests::areEqual({ "start e2e4 e7e5 g1f3" }, events);
		}

		// A game the receiver refuses (LI-01A: a variant Chess++ doesn't play; it stops the stream in
		// gameStarted): nothing more of it comes, neither its clock nor its end, and it can't be rematched.
		TEST_METHOD(GameStream_GameRefusedInGameStarted_NothingMoreOfIt_Test)
		{
			for (const char* status : { "started", "resign" }) {
				LichessClient client;
				client.setUsername("me");
				client.setToken("token");
				client.setCurrentGameId("zh000001");
				QStringList events;
				QObject::connect(&client, &LichessClient::gameStarted, [&](QString, bool, QString, QString, QStringList, QString variant) {
					events << "start " + variant;
					client.stopStream();
				});
				QObject::connect(&client, &LichessClient::clockStarted, [&](qint64, qint64, bool) { events << "clock"; });
				QObject::connect(&client, &LichessClient::clockUpdated, [&](qint64, qint64, bool, bool) { events << "times"; });
				QObject::connect(&client, &LichessClient::gameEnded, [&](QString s, QString) { events << "end " + s; });

				const bool more = client.handleGameStreamLine(QByteArray(R"({"type":"gameFull","id":"zh000001","variant":{"key":"crazyhouse"},
					"clock":{"initial":300000,"increment":0},"white":{"id":"me","name":"Me"},"black":{"id":"friend","name":"Friend"},
					"state":{"moves":"","wtime":300000,"btime":300000,"status":")") + status + R"("}})");

				Assert::IsFalse(more, L"the rest of the stream isn't read");
				LichessStaticTests::areEqual({ "start crazyhouse" }, events);
				Assert::IsFalse(client.canRematch());
			}
		}

		// LI-01A stage 2: the game's variant and start position come with its start; the standard
		// start ("startpos") is "".
		TEST_METHOD(GameStream_GameFull_VariantAndStartFen_Test)
		{
			auto start = [](const char* gameFull) {
				LichessClient client;
				client.setUsername("me");
				QString started;
				QObject::connect(&client, &LichessClient::gameStarted,
					[&](QString, bool, QString, QString, QStringList moves, QString variant, QString startFen) {
						started = variant + " | " + startFen + " | " + moves.join(' ');
					});
				client.handleGameStreamLine(gameFull);
				return started;
			};
			Assert::AreEqual(QString("chess960 | bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1 | g2g3 g7g6 g1f2"),
				start(R"({"type":"gameFull","variant":{"key":"chess960"},
					"initialFen":"bbqnnrkr/pppppppp/8/8/8/8/PPPPPPPP/BBQNNRKR w KQkq - 0 1",
					"white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"g2g3 g7g6 g1f2","status":"started"}})"));
			Assert::AreEqual(QString("standard |  | e2e4"),
				start(R"({"type":"gameFull","variant":{"key":"standard"},"initialFen":"startpos",
					"white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"e2e4","status":"started"}})"));
			Assert::AreEqual(QString("standard |  | "),
				start(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"","status":"started"}})"),
				L"neither field: the standard game");
			Assert::AreEqual(QString("crazyhouse |  | "),
				start(R"({"type":"gameFull","variant":{"key":"crazyhouse"},"initialFen":"startpos",
					"white":{"id":"me"},"black":{"id":"friend"},"state":{"moves":"","status":"started"}})"),
				L"passed on: the connector refuses it");
		}

		// LI-07: gameFull's players (title, rating, provisional), for both cards; gameStarted names the
		// opponent from them, the AI by its level. Ready when gameStarted comes.
		TEST_METHOD(GameStream_GameFull_Players_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QString opponent, meAtStart;
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString, bool, QString name) {
				opponent = name;
				meAtStart = client.gamePlayer(false).name();
			});
			client.handleGameStreamLine(R"({"type":"gameFull","myColor":"black",
				"white":{"id":"magnus","name":"Magnus","title":"GM","rating":2850,"provisional":false},
				"black":{"id":"me","name":"Me","title":null,"rating":1523,"provisional":true},
				"state":{"moves":"","status":"started"}})");
			Assert::AreEqual(QString("Magnus"), opponent);
			Assert::AreEqual(QString("Me"), meAtStart, L"the players are there when gameStarted comes");
			const OnlinePlayer& white = client.gamePlayer(true);
			const OnlinePlayer& black = client.gamePlayer(false);
			Assert::AreEqual(QString("GM"), white.title());
			Assert::AreEqual(QString("2850"), white.ratingText());
			Assert::AreEqual(QString(), black.title(), L"null: no title");
			Assert::AreEqual(QString("1523?"), black.ratingText(), L"provisional, as lichess.org writes it");

			const OnlinePlayer ai = OnlinePlayer::fromJson(QJsonDocument::fromJson(R"({"aiLevel":3})").object());
			Assert::AreEqual(QString("Stockfish level 3"), ai.name());
			Assert::IsTrue(ai.isAi());
			Assert::AreEqual(QString(), ai.ratingText());
			const OnlinePlayer anonymous = OnlinePlayer::fromJson(QJsonDocument::fromJson(R"({"id":null})").object());
			Assert::AreEqual(QString(), anonymous.name(), L"anonymous: no name (the connector says Anonymous)");
		}

		TEST_METHOD(GameStream_GameState_OnlyNewMoves_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << moves; });

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4","status":"started"}})");
			events.clear();
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started","wdraw":true})");

			Assert::AreEqual(1, (int)events.size(), L"a state without a new move emits none");
			Assert::AreEqual(QString("e7e5"), events[0]);
		}

		// LI-03: the stream's move list against ours (Lichess's, plus our moves sent but not echoed yet).
		static void recordMoveEvents(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << "move " + moves; });
			QObject::connect(&client, &LichessClient::moveListReplaced, [&](QString moves, bool) { events << "replaced " + moves; });
		}

		TEST_METHOD(GameStream_AcceptedTakeback_ReplacesTheList_ThenGrowsAgain_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordMoveEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5 g1f3 b8c6","status":"started"}})");
			events.clear();
			// Our takeback request, accepted: Lichess's list loses Nc6 and Nf3.
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3 b8c6","status":"started","wtakeback":true})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started"})");
			Assert::AreEqual(1, (int)events.size(), L"only the shorter list changes anything");
			Assert::AreEqual(QString("replaced e2e4 e7e5"), events[0]);

			// The game goes on from there: our new move's echo, then the opponent's answer.
			events.clear();
			client.trackSentMove("d2d4");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 d2d4","status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 d2d4 e5d4","status":"started"})");
			Assert::AreEqual(1, (int)events.size());
			Assert::AreEqual(QString("move e5d4"), events[0]);
		}

		TEST_METHOD(GameStream_OpponentsMoveTakenBack_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordMoveEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4","status":"started"}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 f7f6","status":"started"})");
			events.clear();
			// The opponent asked to take back f6 and we accepted.
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"started"})");
			Assert::AreEqual(1, (int)events.size());
			Assert::AreEqual(QString("replaced e2e4"), events[0]);
		}

		TEST_METHOD(GameStream_SentMoveNotInTheStateYet_Waits_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordMoveEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","status":"started"}})");
			events.clear();
			client.trackSentMove("g1f3");
			// A draw offer's state before Lichess has played our move: it isn't a takeback.
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started","bdraw":true})");
			Assert::AreEqual(0, (int)events.size(), L"our sent move is still on its way");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3 b8c6","status":"started"})");
			Assert::AreEqual(1, (int)events.size(), L"the echo of our move isn't the opponent's");
			Assert::AreEqual(QString("move b8c6"), events[0]);
		}

		TEST_METHOD(GameStream_ListsDisagree_ReplacesTheList_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordMoveEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","status":"started"}})");
			events.clear();
			client.trackSentMove("g1f3");
			// Lichess has another move than the one we sent.
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 f1c4","status":"started"})");
			Assert::AreEqual(1, (int)events.size());
			Assert::AreEqual(QString("replaced e2e4 e7e5 f1c4"), events[0]);

			// An earlier move differs: the whole list is Lichess's.
			events.clear();
			client.handleGameStreamLine(R"({"type":"gameState","moves":"d2d4 d7d5 c2c4","status":"started"})");
			Assert::AreEqual(1, (int)events.size());
			Assert::AreEqual(QString("replaced d2d4 d7d5 c2c4"), events[0]);
		}

		TEST_METHOD(GameStream_GameFull_DropsSentMoves_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordMoveEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"friend"},"black":{"id":"me"},
				"state":{"moves":"e2e4","status":"started"}})");
			client.trackSentMove("e7e5");   // e.g. sent just before the stream reconnected
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"friend"},"black":{"id":"me"},
				"state":{"moves":"e2e4","status":"started"}})");
			events.clear();
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started"})");
			Assert::AreEqual(1, (int)events.size(), L"after gameFull only Lichess's moves count");
			Assert::AreEqual(QString("move e7e5"), events[0]);
		}

		// LI-06: a gameFull after a reconnect is the same game: no new start, only what changed.
		static void recordResyncEvents(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString, bool, QString, QString, QStringList moves) { events << ("start " + moves.join(' ')).trimmed(); });
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << "move " + moves; });
			QObject::connect(&client, &LichessClient::moveListReplaced, [&](QString moves, bool refused) {
				events << (refused ? "lost " : "replaced ") + moves;
			});
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { events << "error " + message; });
		}

		TEST_METHOD(GameStream_GameFullAgain_IsAResync_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordResyncEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","status":"started"}})");
			client.trackSentMove("g1f3");
			events.clear();
			// Back after a lost connection: our Nf3 arrived, and the opponent has answered Nc6.
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5 g1f3 b8c6","status":"started"}})");
			areEqual({ "move b8c6" }, events);

			events.clear();
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5 g1f3 b8c6","status":"started"}})");
			Assert::IsTrue(events.isEmpty(), L"nothing changed meanwhile");
		}

		TEST_METHOD(GameStream_ResyncWithoutOurMove_TakesItBack_Test)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			recordResyncEvents(client, events);

			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","status":"started"}})");
			client.trackSentMove("g1f3");
			events.clear();
			client.handleGameStreamLine(R"({"type":"gameFull","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4 e7e5","status":"started"}})");
			areEqual({ "lost e2e4 e7e5", "error Your move didn't reach Lichess. Play it again." }, events);

			// Played again, it arrives.
			events.clear();
			client.trackSentMove("g1f3");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"started"})");
			Assert::IsTrue(events.isEmpty(), L"the echo of our move");
		}
	};

	// -----------------------------------------------------------------------
	// LI-06: reconnecting, against FakeLichess (FakeLichess.h): real sockets, no Lichess.
	// -----------------------------------------------------------------------

	TEST_CLASS(LichessReconnectTests)
	{
		static const inline QString Stream = QStringLiteral("GET /api/board/game/stream/g1");
		static void areEqual(const QStringList& expected, const QStringList& actual) { LichessStaticTests::areEqual(expected, actual); }

		static void record(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString, bool, QString, QString, QStringList moves) { events << ("start " + moves.join(' ')).trimmed(); });
			QObject::connect(&client, &LichessClient::opponentMoveReceived, [&](QString moves) { events << "move " + moves; });
			QObject::connect(&client, &LichessClient::moveListReplaced, [&](QString moves, bool refused) {
				events << (refused ? "lost " : "replaced ") + moves;
			});
			QObject::connect(&client, &LichessClient::gameConnectionChanged, [&](bool connected) {
				events << (connected ? "back" : "lost connection");
			});
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { events << "error " + message; });
		}

		static void setUp(LichessClient& client, const FakeLichess& lichess, int silenceMs = 5000, int moveTimeoutMs = 5000)
		{
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setStreamTiming(silenceMs, 100, moveTimeoutMs);
		}

	public:
		// LI-11: the players' flairs aren't in gameFull: one POST /api/users with both ids once the game has
		// started, never again on a resync; the images at the asset base, a name that isn't a flair's none.
		TEST_METHOD(GameStart_AsksForThePlayersFlairs_Once)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == QLatin1String("/api/users"))
					return FakeLichess::json(socket, R"([{"id":"me","flair":"activity.lichess"},{"id":"friend","flair":"../x"}])");
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
				if (lichess.count(Stream) == 1) // then a resync: the same game again
					QTimer::singleShot(300, socket, [socket]() { socket->disconnectFromHost(); });
			};
			LichessClient client;
			setUp(client, lichess);
			client.setAssetBaseUrl(QStringLiteral("https://assets.test"));
			int changed = 0;
			QObject::connect(&client, &LichessClient::gamePlayersChanged, [&]() { ++changed; });

			client.streamGame("g1");
			waitUntil([&] { return lichess.count(Stream) == 2 && changed == 1; });
			waitUntil([] { return false; }, 300); // nothing more comes

			Assert::AreEqual(1, lichess.count("POST /api/users"), L"once a game, not on the resync");
			Assert::AreEqual(QString("me,friend"), lichess.bodies[lichess.requests.indexOf("POST /api/users")]);
			Assert::AreEqual(QString("https://assets.test/assets/flair/img/activity.lichess.webp"),
				client.gamePlayer(true).flairUrl());
			Assert::AreEqual(QString(), client.gamePlayer(false).flairUrl(), L"\"../x\" is no flair's name");
			Assert::AreEqual(1, changed);
		}

		// The AI has no id: only the person is asked for. An answer that comes after the game was left is dropped.
		TEST_METHOD(PlayersFlairs_AiNotAsked_LeftGameDropped)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (path == QLatin1String("/api/users")) {
					QTimer::singleShot(300, socket, [socket]() {
						FakeLichess::json(socket, R"([{"id":"me","flair":"activity.lichess"}])");
					});
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, R"({"type":"gameFull","id":"g1","white":{"id":"me","name":"Me"},)"
					R"("black":{"aiLevel":3},"state":{"moves":"","status":"started"}})");
			};
			LichessClient client;
			setUp(client, lichess);
			int changed = 0;
			QObject::connect(&client, &LichessClient::gamePlayersChanged, [&]() { ++changed; });

			client.streamGame("g1");
			waitUntil([&] { return lichess.count("POST /api/users") == 1; });
			Assert::AreEqual(QString("me"), lichess.bodies[lichess.requests.indexOf("POST /api/users")], L"not the AI");
			client.stopStream();
			waitUntil([] { return false; }, 600);
			Assert::AreEqual(0, changed, L"the game was left: its answer dropped");
			Assert::AreEqual(QString(), client.gamePlayer(true).flairUrl());
		}

		// The connection drops during the game; meanwhile the opponent moves. The stream comes back on
		// its own, and the move with it, without a new game.
		TEST_METHOD(StreamCloses_Reconnects_AndCatchesUp)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				if (lichess.count(Stream) == 1) {
					FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
					QTimer::singleShot(100, socket, [socket]() { socket->disconnectFromHost(); });
				} else {
					FakeLichess::line(socket, FakeLichess::gameFull("e2e4 e7e5"));
				}
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("move e7e5"); });

			areEqual({ "start e2e4", "lost connection", "move e7e5", "back" }, events); // the moves, then "back"
			Assert::AreEqual(2, lichess.count(Stream));
		}

		// Nothing at all, not even Lichess's keep-alive line: the connection is dead although open.
		TEST_METHOD(StreamGoesSilent_Reconnects)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
			};
			LichessClient client;
			setUp(client, lichess, 300);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("back"); });

			areEqual({ "start e2e4", "lost connection", "back" }, events);
			Assert::AreEqual(2, lichess.count(Stream));
		}

		TEST_METHOD(KeepAliveLines_KeepTheStream)
		{
			FakeLichess lichess;
			std::vector<std::unique_ptr<QTimer>> keepAlive;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
				auto timer = std::make_unique<QTimer>();
				QObject::connect(timer.get(), &QTimer::timeout, socket, [socket]() { FakeLichess::line(socket, ""); });
				timer->start(100);
				keepAlive.push_back(std::move(timer));
			};
			LichessClient client;
			setUp(client, lichess, 1000); // ten keep-alive lines to each allowed silence: no timing luck needed
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([] { return false; }, 3000);

			areEqual({ "start e2e4" }, events);
			Assert::AreEqual(1, lichess.count(Stream));
		}

		// BL-17 review: a rejoin is under way until its game starts.
		TEST_METHOD(Rejoin_GameStarts_RejoiningEnds)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			QObject::connect(&client, &LichessClient::rejoinFailed, [&](QString id, QString) { events << "rejoin failed " + id; });

			client.rejoinGame("g1");
			Assert::AreEqual(QStringLiteral("g1"), client.rejoiningGameId());
			waitUntil([&] { return events.contains("start e2e4"); });

			Assert::IsTrue(client.rejoiningGameId().isEmpty());
			areEqual({ "start e2e4" }, events);
		}

		// A game Lichess won't stream (e.g. it ended meanwhile): rejoinFailed, not networkError, so no
		// other request's error is taken for it, nor it for theirs.
		TEST_METHOD(Rejoin_Refused_RejoinFailedNotNetworkError)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::answer(socket, 404, "Not Found");
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			QObject::connect(&client, &LichessClient::rejoinFailed, [&](QString id, QString) { events << "rejoin failed " + id; });

			client.rejoinGame("g1");
			waitUntil([&] { return !events.isEmpty(); });

			areEqual({ "rejoin failed g1" }, events);
			Assert::IsTrue(client.rejoiningGameId().isEmpty());
		}

		// Dropped (another profile, Back): quietly, no failure.
		TEST_METHOD(Rejoin_StopStream_DroppedQuietly)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);   // and nothing more: the game hasn't come yet
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			int changes = 0;
			QObject::connect(&client, &LichessClient::rejoinFailed, [&](QString id, QString) { events << "rejoin failed " + id; });
			QObject::connect(&client, &LichessClient::rejoiningChanged, [&] { ++changes; });

			client.rejoinGame("g1");
			waitUntil([&] { return lichess.count(Stream) == 1; });
			client.stopStream();
			waitUntil([] { return false; }, 300);

			Assert::IsTrue(client.rejoiningGameId().isEmpty());
			Assert::AreEqual(2, changes);
			areEqual({}, events);
		}

		// Our move's POST gets no answer (the connection closes): did Lichess play it? The stream is
		// opened again, and Lichess hasn't got it: our board takes it back.
		TEST_METHOD(MoveWithoutAnswer_NotOnLichess_IsTakenBack)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST") {
					socket->abort();
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4 e7e5"));
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("start e2e4 e7e5"); });
			client.postMove("g1", "g1f3");
			waitUntil([&] { return events.size() >= 3; }); // the start (with its moves), the lost move, the error

			areEqual({ "start e2e4 e7e5", "lost e2e4 e7e5", "error Your move didn't reach Lichess. Play it again." }, events);
			Assert::AreEqual(2, lichess.count(Stream), L"one resync, not a lost connection");
		}

		// The POST times out, but Lichess did play the move, and the opponent has answered.
		TEST_METHOD(MoveTimesOut_ButWasPlayed_GoesOn)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST")
					return; // never answers
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(lichess.count(Stream) == 1 ? "e2e4 e7e5" : "e2e4 e7e5 g1f3 b8c6"));
			};
			LichessClient client;
			setUp(client, lichess, 5000, 300);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("start e2e4 e7e5"); });
			client.postMove("g1", "g1f3");
			waitUntil([&] { return events.contains("move b8c6"); });

			areEqual({ "start e2e4 e7e5", "move b8c6" }, events);
		}

		// The game ended: the server closes the stream, and that isn't a lost connection.
		TEST_METHOD(GameEnded_NoReconnect)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("f2f3 e7e5 g2g4"));
				FakeLichess::line(socket, R"({"type":"gameState","moves":"f2f3 e7e5 g2g4 d8h4","status":"mate","winner":"black"})");
				socket->disconnectFromHost();
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			QObject::connect(&client, &LichessClient::gameEnded, [&](QString status, QString) { events << "end " + status; });

			client.streamGame("g1");
			waitUntil([] { return false; }, 800);

			areEqual({ "start f2f3 e7e5 g2g4", "move d8h4", "end mate" }, events);
			Assert::AreEqual(1, lichess.count(Stream));
		}

		// The stream comes back while our move's POST is still on its way: Lichess hasn't played it
		// yet, but may. It isn't taken back; the POST's answer and the echo follow.
		TEST_METHOD(ReconnectBeforeOurPostIsAnswered_WaitsForIt)
		{
			FakeLichess lichess;
			QTcpSocket* firstStream = nullptr;
			QTcpSocket* post = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST") {
					post = socket;                  // no answer yet ...
					firstStream->disconnectFromHost(); // ... and the connection drops
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4 e7e5"));
				if (lichess.count(Stream) == 1) {
					firstStream = socket;
					return;
				}
				QTimer::singleShot(200, socket, [&lichess, socket, &post]() { // then Lichess plays it
					post->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\n\r\n{\"ok\":true}");
					post->flush();
					FakeLichess::line(socket, R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"started"})");
				});
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("start e2e4 e7e5"); });
			client.postMove("g1", "g1f3");
			waitUntil([] { return false; }, 1000);

			areEqual({ "start e2e4 e7e5", "lost connection", "back" }, events);
		}

		// Lichess itself says no (404: a game it doesn't stream any more): asking again won't help.
		TEST_METHOD(ReconnectRefusedByLichess_StopsTrying)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				if (lichess.count(Stream) == 1) {
					FakeLichess::startStream(socket);
					FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
					socket->disconnectFromHost();
					return;
				}
				socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
				socket->disconnectFromHost();
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			QObject::connect(&client, &LichessClient::gameStreamStopped, [&]() { events << "stopped"; });

			client.streamGame("g1");
			waitUntil([&] { return events.contains("stopped"); });
			waitUntil([] { return false; }, 600); // no more attempts

			areEqual({ "start e2e4", "lost connection", "stopped", "error Lichess stopped sending this game (HTTP 404)" }, events);
			Assert::AreEqual(2, lichess.count(Stream));
		}

		// A server error (Lichess restarting) is worth another try.
		TEST_METHOD(ReconnectServerError_TriesAgain)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				const int n = lichess.count(Stream);
				if (n == 2) {
					socket->write("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
					socket->disconnectFromHost();
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
				if (n == 1)
					socket->disconnectFromHost();
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("back"); });

			areEqual({ "start e2e4", "lost connection", "back" }, events);
			Assert::AreEqual(3, lichess.count(Stream));
		}

		// Leaving the game stops the reconnects.
		TEST_METHOD(StopStream_WhileReconnecting_StopsTrying)
		{
			FakeLichess lichess;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString&) {
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull("e2e4"));
				socket->disconnectFromHost();
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.streamGame("g1");
			waitUntil([&] { return events.contains("lost connection"); });
			client.stopStream();
			waitUntil([] { return false; }, 600);

			Assert::AreEqual(1, lichess.count(Stream));
		}
	};

	// LI-13: a game action (resign, abort, draw, takeback; also an answer to an offer) Lichess refuses, or
	// doesn't answer, is said: gameActionFailed with Lichess's reason. One it takes says nothing.
	TEST_CLASS(LichessGameActionTests)
	{
		static void areEqual(const QStringList& expected, const QStringList& actual) { LichessStaticTests::areEqual(expected, actual); }

		static void record(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::gameActionFailed, [&](QString gameId, QString action, QString message) {
				events << gameId + " " + action + ": " + message;
			});
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { events << "error " + message; });
		}

	public:
		TEST_METHOD(Refused_SaidWithLichessReason)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString& path) {
				if (path.endsWith("/resign"))
					FakeLichess::json(socket, R"({"error":"This game can't be resigned"})", 400);
				else if (path.contains("/draw/"))
					FakeLichess::json(socket, R"({"error":"Server error"})", 500);
				else if (path.contains("/takeback/no"))
					FakeLichess::json(socket, R"({"error":"No takeback to decline"})", 400);
				else
					FakeLichess::json(socket, R"({"ok":true})");
			};
			LichessClient client;
			client.setBaseUrl(lichess.url());
			client.setToken("token");
			QStringList events;
			record(client, events);

			client.resign("g1");
			waitUntil([&] { return events.size() == 1; });
			client.offerDraw("g1", true);
			waitUntil([&] { return events.size() == 2; });
			client.requestTakeback("g1", false);
			waitUntil([&] { return events.size() == 3; });
			client.abortGame("g1");                 // taken
			client.requestTakeback("g1", true);     // taken
			waitUntil([&] { return lichess.count("POST /api/board/game/g1/takeback/yes") == 1; });
			waitUntil([] { return false; }, 200);

			areEqual({ "g1 resign: Resign failed: This game can't be resigned",
			           "g1 draw: Draw failed: Server error",
			           "g1 takeback: Declining the takeback failed: No takeback to decline" }, events);
		}

		// No answer at all (LI-12's timeout): said as such, not as "Operation canceled".
		TEST_METHOD(NoAnswer_Said)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket*, const QString&, const QString&) {}; // silent
			LichessClient client;
			client.setBaseUrl(lichess.url());
			client.setToken("token");
			client.setRequestTimeout(300);
			QStringList events;
			record(client, events);

			client.resign("g1");
			waitUntil([&] { return !events.isEmpty(); });

			areEqual({ "g1 resign: Resign failed: Lichess didn't answer" }, events);
		}
	};

	// LI-20: a rated game's rating changes, from the game's export once it has ended.
	TEST_CLASS(LichessRatingChangeTests)
	{
		static constexpr const char* RatedGameFull = R"({"type":"gameFull","id":"g1","rated":true,"speed":"rapid",
			"white":{"id":"me","name":"Me","rating":1500},"black":{"id":"friend","name":"Friend","rating":1600},
			"state":{"moves":"e2e4 e7e5","status":"started"}})";

		static void record(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::gameRatingChanged, [&](QString gameId, int white, int black) {
				events << QString("%1 %2 %3").arg(gameId).arg(white).arg(black);
			});
		}

	public:
		TEST_METHOD(Export_BothDiffs_Told)
		{
			LichessClient client;
			QStringList events;
			record(client, events);

			Assert::IsTrue(client.handleGameExport("g1", R"({"id":"g1","rated":true,"players":{
				"white":{"user":{"name":"Me"},"rating":1500,"ratingDiff":8},
				"black":{"user":{"name":"Friend"},"rating":1600,"ratingDiff":-8}}})"));
			Assert::IsTrue(client.handleGameExport("g2", R"({"players":{"white":{"ratingDiff":0},"black":{"ratingDiff":0}}})"),
				L"no change is a change too");
			Assert::IsFalse(client.handleGameExport("g3", R"({"id":"g3","rated":true,"players":{
				"white":{"rating":1500},"black":{"rating":1600}}})"), L"not computed yet");
			Assert::IsFalse(client.handleGameExport("g4", R"({"players":{"white":{"ratingDiff":5},"black":{}}})"), L"one of two");
			Assert::IsFalse(client.handleGameExport("g5", "not json"));
			LichessStaticTests::areEqual({ "g1 8 -8", "g2 0 0" }, events);
		}

		// A kept game's player keeps the change (OnlinePlayer::toJson / fromJson, as the export names it).
		TEST_METHOD(Player_RatingDiff_RoundTrip)
		{
			OnlinePlayer player = OnlinePlayer::fromJson(QJsonObject{ { "name", "Me" }, { "rating", 1500 } });
			Assert::IsFalse(player.hasRatingDiff());
			Assert::IsFalse(player.toJson().contains("ratingDiff"));
			player.setRatingDiff(-12);
			const OnlinePlayer back = OnlinePlayer::fromJson(player.toJson());
			Assert::IsTrue(back.hasRatingDiff());
			Assert::AreEqual(-12, back.ratingDiff());
			Assert::AreEqual(1500, back.rating(), L"the rating from before the game stays");
			player.setRatingDiff(0);
			Assert::IsTrue(OnlinePlayer::fromJson(player.toJson()).hasRatingDiff(), L"a change of 0 is kept");
		}

		// The end of a rated game: its export asked for, and again while Lichess hasn't computed the changes.
		TEST_METHOD(RatedGameEnds_ExportAskedAgainUntilTheDiffs)
		{
			FakeLichess lichess;
			int exports = 0;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (!path.startsWith("/game/export/g1?"))
					return FakeLichess::answer(socket, 404, "Not Found");
				++exports;
				if (exports == 1)
					FakeLichess::json(socket, R"({"id":"g1","players":{"white":{"rating":1500},"black":{"rating":1600}}})");
				else
					FakeLichess::json(socket, R"({"id":"g1","players":{"white":{"rating":1500,"ratingDiff":-7},
						"black":{"rating":1600,"ratingDiff":7}}})");
			};
			LichessClient client;
			client.setBaseUrl(lichess.url());
			client.setToken("token");
			client.setUsername("me");
			QStringList events;
			record(client, events);

			client.setCurrentGameId("g1");
			client.handleGameStreamLine(RatedGameFull);
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"resign","winner":"black"})");
			waitUntil([&] { return !events.isEmpty(); }, 8000);

			Assert::AreEqual(2, exports, L"asked again once the first had no changes");
			LichessStaticTests::areEqual({ "g1 -7 7" }, events);
			const QStringList asked = lichess.requests.filter("/game/export/");
			Assert::AreEqual(2, int(asked.size()), ToString(lichess.requests.join(", ")).c_str());
			Assert::IsTrue(asked.first().startsWith("GET /game/export/g1?"), ToString(asked.first()).c_str());
		}

		// A casual game, or an aborted rated one: no export asked for.
		TEST_METHOD(CasualOrAborted_NoExport)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) { FakeLichess::answer(socket, 404, "Not Found"); };
			LichessClient client;
			client.setBaseUrl(lichess.url());
			client.setToken("token");
			client.setUsername("me");

			client.setCurrentGameId("g1");
			client.handleGameStreamLine(R"({"type":"gameFull","id":"g1","rated":false,"white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"e2e4","status":"started"}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"resign","winner":"white"})");
			client.setCurrentGameId("g2");
			client.handleGameStreamLine(QByteArray(RatedGameFull).replace("\"g1\"", "\"g2\""));
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"aborted"})");
			waitUntil([] { return false; }, 1500);

			Assert::IsTrue(lichess.requests.filter("/game/export/").isEmpty(), ToString(lichess.requests.join(", ")).c_str());
		}

		// LI-26: the state's "expiration" while a first move is awaited (millisToMove less idleMillis, with the
		// plies then); a state without it: none awaited. The end keeps the last one (the abort's reason needs it).
		TEST_METHOD(FirstMoveExpiration_FromTheStates)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			QObject::connect(&client, &OnlineClient::firstMoveExpiration, [&](qint64 msLeft, int plies) {
				events << QString("%1 @%2").arg(msLeft).arg(plies);
			});
			client.setCurrentGameId("g1");
			client.handleGameStreamLine(R"({"type":"gameFull","id":"g1","white":{"id":"me"},"black":{"id":"friend"},
				"state":{"moves":"","status":"started","expiration":{"idleMillis":65,"millisToMove":30000}}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"started",
				"expiration":{"idleMillis":0,"millisToMove":45000}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4","status":"started","bdraw":true,
				"expiration":{"idleMillis":46000,"millisToMove":45000}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5","status":"aborted"})");
			LichessStaticTests::areEqual({ "29935 @0", "45000 @1", "0 @1", "-1 @2" }, events);
		}

		// LI-33: Viger Chess's draw and takeback limits, our side's only, from gameFull (a rejoin) and each state;
		// a state without them (Lichess's always): none. Not with the state that ends the game.
		TEST_METHOD(OfferLimits_OurSidesFromTheStates)
		{
			LichessClient client;
			client.setUsername("me");
			QStringList events;
			QObject::connect(&client, &OnlineClient::gameStarted, [&] { events << "started"; });
			QObject::connect(&client, &OnlineClient::offerLimits, [&](int drawFromPly, bool takebackUsed) {
				events << QString("%1 %2").arg(drawFromPly).arg(takebackUsed ? "used" : "free");
			});
			client.setCurrentGameId("g1");
			client.handleGameStreamLine(R"({"type":"gameFull","id":"g1","white":{"id":"friend"},"black":{"id":"me"},
				"state":{"moves":"e2e4 e7e5","status":"started","bdrawFrom":22,"btakebackUsed":true}})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"started",
				"wdrawFrom":23,"wtakebackUsed":true,"bdrawFrom":22})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"started"})");
			client.handleGameStreamLine(R"({"type":"gameState","moves":"e2e4 e7e5 g1f3","status":"resign","winner":"black","bdrawFrom":22})");
			LichessStaticTests::areEqual({ "started", "22 used", "22 free", "-1 free" }, events);
		}
	};

	// LI-12: a request Lichess never answers (a silently dead connection, a stalled server) ends after
	// the request timeout, said as "Lichess didn't answer", and the busy state it holds clears.
	TEST_CLASS(LichessTimeoutTests)
	{
		static void areEqual(const QStringList& expected, const QStringList& actual) { LichessStaticTests::areEqual(expected, actual); }

		static void setUp(LichessClient& client, const FakeLichess& lichess)
		{
			client.setUsername("me");
			client.setBaseUrl(lichess.url());
			client.setStreamTiming(5000, 100, 5000);
			client.setRequestTimeout(300);
		}

		static void record(LichessClient& client, QStringList& events)
		{
			QObject::connect(&client, &LichessClient::networkError, [&](QString message) { events << "error " + message; });
			QObject::connect(&client, &LichessClient::rejoinFailed, [&](QString id, QString message) { events << "rejoin failed " + id + ": " + message; });
			QObject::connect(&client, &LichessClient::gameStarted, [&](QString id, bool, QString, QString) { events << "start " + id; });
		}

	public:
		// Accept's POST gets no answer at all: Accepting… ends with the error.
		TEST_METHOD(Accept_NoAnswer_FailsAndClears)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket*, const QString&, const QString&) {}; // silent
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.acceptChallenge("c1");
			Assert::AreEqual(QStringLiteral("c1"), client.acceptingChallengeId());
			waitUntil([&] { return !events.isEmpty(); });

			areEqual({ "error Lichess didn't answer" }, events);
			Assert::IsTrue(client.acceptingChallengeId().isEmpty());
		}

		// Accepted, but the game's stream never sends its gameFull: not taken for a stream we stopped.
		TEST_METHOD(Accept_StreamSilentBeforeGameFull_FailsAndClears)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST")
					FakeLichess::json(socket, R"({"ok":true})");
				else
					FakeLichess::startStream(socket); // and nothing more
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.acceptChallenge("c1");
			waitUntil([&] { return !events.isEmpty(); });

			areEqual({ "error Lichess didn't answer" }, events);
			Assert::AreEqual(1, lichess.count("GET /api/board/game/stream/c1"));
			Assert::IsTrue(client.acceptingChallengeId().isEmpty());
		}

		// A rejoin whose stream never sends its gameFull: rejoinFailed, the rejoin ends.
		TEST_METHOD(Rejoin_StreamSilent_RejoinFailed)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket* socket, const QString&, const QString&) { FakeLichess::startStream(socket); };
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);

			client.rejoinGame("g1");
			Assert::AreEqual(QStringLiteral("g1"), client.rejoiningGameId());
			waitUntil([&] { return !events.isEmpty(); });

			areEqual({ "rejoin failed g1: Lichess didn't answer" }, events);
			Assert::IsTrue(client.rejoiningGameId().isEmpty());
		}

		// Your games: the spinner stops, the list stays, the error says why.
		TEST_METHOD(OngoingGames_NoAnswer_LoadingEnds)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket*, const QString&, const QString&) {};
			LichessClient client;
			setUp(client, lichess);
			client.setToken("token");

			client.refreshOngoingGames();
			Assert::IsTrue(client.ongoingGamesLoading());
			waitUntil([&] { return !client.ongoingGamesLoading(); });

			Assert::IsFalse(client.ongoingGamesLoading());
			Assert::AreEqual(QStringLiteral("Lichess didn't answer"), client.ongoingGamesError());
		}

		// LI-15: the finished games in pages: More asks for those before the last one, a full page means there may be
		// more; an error keeps the list; the first page again replaces it; another account's games aren't ours.
		TEST_METHOD(RecentGames_Pages)
		{
			FakeLichess lichess;
			int status = 200;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (status != 200)
					return FakeLichess::json(socket, R"({"error":"Too many requests"})", status);
				const bool older = path.contains("until=");
				QByteArray lines;
				for (int n = 0; n < (older ? 3 : 10); ++n)
					lines += QStringLiteral("{\"id\":\"%1%2\",\"createdAt\":%3}\n").arg(older ? "old" : "new").arg(n)
						.arg((older ? 1000 : 2000) - n).toUtf8();
				FakeLichess::bytes(socket, lines, "application/x-ndjson");
			};
			LichessClient client;
			setUp(client, lichess);
			client.setToken("token");
			client.setUsername("Tester Chess");
			auto loaded = [&] { return !client.recentGamesLoading(); };

			client.loadRecentGames();
			Assert::IsTrue(client.recentGamesLoading());
			waitUntil(loaded);
			const QString first = "GET /api/games/user/tester%20chess?max=10&finished=true&moves=true&tags=false&lastFen=true";
			Assert::AreEqual(first, lichess.requests.last());
			Assert::AreEqual(10, (int)client.recentGames().size());
			Assert::IsTrue(client.recentGamesLoaded() && client.moreRecentGames());

			status = 429;
			client.loadMoreRecentGames();
			waitUntil(loaded);
			Assert::IsFalse(client.recentGamesError().isEmpty());
			Assert::AreEqual(10, (int)client.recentGames().size(), L"the list stays");

			status = 200;
			client.loadMoreRecentGames();
			waitUntil(loaded);
			Assert::AreEqual(first + "&until=1990", lichess.requests.last(), L"before the last one, created at 1991");
			Assert::AreEqual(13, (int)client.recentGames().size());
			Assert::IsTrue(client.recentGamesError().isEmpty());
			Assert::IsFalse(client.moreRecentGames(), L"a short page: the last");

			client.loadRecentGames();
			waitUntil(loaded);
			Assert::AreEqual(10, (int)client.recentGames().size(), L"the first page again");

			client.setToken("another");
			Assert::IsTrue(client.recentGames().isEmpty() && !client.recentGamesLoaded());
		}

		// Whoever sees the list stale asks for it (the Online page): each signal must come with the final state.
		TEST_METHOD(RecentGames_AnotherAccount_StaleAtTheSignal)
		{
			LichessClient client;
			client.setRecentGames({ QJsonObject{ { "createdAt", 1 } } }, true);
			Assert::IsTrue(client.recentGamesLoaded());
			QList<bool> seen;
			QObject::connect(&client, &LichessClient::recentGamesChanged, [&] { seen << client.recentGamesLoaded(); });
			client.setToken("another");
			Assert::AreEqual(1, int(seen.size()));
			Assert::IsFalse(seen.first());
			Assert::IsTrue(client.recentGames().isEmpty());
			Assert::IsFalse(client.moreRecentGames());
		}

		// A game that ends while a page is under way: the answer may lack it, so the list stays stale.
		TEST_METHOD(RecentGames_GameEndsMeanwhile_StaysStale)
		{
			FakeLichess lichess;
			QTcpSocket* events = nullptr;
			QTcpSocket* games = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString&, const QString& path) {
				if (path.startsWith("/api/stream/event")) {
					FakeLichess::startStream(socket);
					events = socket;
				} else if (path.startsWith("/api/games/user/"))
					games = socket;
			};
			LichessClient client;
			setUp(client, lichess);
			client.setToken("token");
			client.setUsername("Tester");
			client.startEventStream();
			waitUntil([&] { return events != nullptr; });
			client.loadRecentGames();
			waitUntil([&] { return games != nullptr; });
			FakeLichess::line(events, R"({"type":"gameFinish","game":{"gameId":"g9","fullId":"g9xxxx"}})");
			waitUntil([] { return false; }, 200);
			FakeLichess::json(games, R"({"id":"g1","createdAt":5})");
			waitUntil([&] { return !client.recentGamesLoading(); });
			Assert::AreEqual(1, int(client.recentGames().size()));
			Assert::IsFalse(client.recentGamesLoaded());
			games = nullptr;
			client.loadRecentGames();
			waitUntil([&] { return games != nullptr; });
			FakeLichess::json(games, R"({"id":"g9","createdAt":6})");
			waitUntil([&] { return !client.recentGamesLoading(); });
			Assert::IsTrue(client.recentGamesLoaded());
		}

		TEST_METHOD(RecentGames_NoAnswer_LoadingEnds)
		{
			FakeLichess lichess;
			lichess.onRequest = [](QTcpSocket*, const QString&, const QString&) {};
			LichessClient client;
			setUp(client, lichess);
			client.setToken("token");
			client.setUsername("Tester");
			client.loadRecentGames();
			waitUntil([&] { return !client.recentGamesLoading(); });
			Assert::IsFalse(client.recentGamesLoading());
			Assert::AreEqual(QStringLiteral("Lichess didn't answer"), client.recentGamesError());
		}

		// A game stream that only sends keep-alive lines, each sooner than the timeout, is alive.
		TEST_METHOD(KeepAliveStream_NotTimedOut)
		{
			FakeLichess lichess;
			QTcpSocket* stream = nullptr;
			lichess.onRequest = [&](QTcpSocket* socket, const QString& method, const QString&) {
				if (method == "POST") { // the players' flairs
					FakeLichess::answer(socket, 404, "Not Found");
					return;
				}
				FakeLichess::startStream(socket);
				FakeLichess::line(socket, FakeLichess::gameFull(""));
				stream = socket;
			};
			LichessClient client;
			setUp(client, lichess);
			QStringList events;
			record(client, events);
			QObject::connect(&client, &LichessClient::gameConnectionChanged, [&](bool connected) {
				events << (connected ? "back" : "lost connection");
			});
			QTimer keepAlive;
			keepAlive.setInterval(100);
			QObject::connect(&keepAlive, &QTimer::timeout, [&] { if (stream) FakeLichess::line(stream, ""); });
			keepAlive.start();

			client.rejoinGame("g1");
			waitUntil([] { return false; }, 1200); // four timeouts

			areEqual({ "start g1" }, events);
			Assert::AreEqual(1, lichess.count("GET /api/board/game/stream/g1"));
		}
	};

	// -----------------------------------------------------------------------
	// Integration tests — real HTTP via QNetworkAccessManager
	// Requires QCoreApplication (created by TEST_MODULE_INITIALIZE in
	// UciConnectorTest.cpp which shares this DLL module).
	// -----------------------------------------------------------------------
	TEST_CLASS(LichessNetworkTests)
	{
		// Spins the Qt event loop until the given flag is set or 5 s elapse.
		static void waitForSignal(bool& received, int timeoutMs = 5000)
		{
			QEventLoop loop;
			QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
			// Poll-exit: re-check every 50 ms so we don't wait the full 5 s.
			QTimer poll;
			poll.setInterval(50);
			QObject::connect(&poll, &QTimer::timeout, [&]() {
				if (received) loop.quit();
				});
			poll.start();
			loop.exec();
		}

	public:

		TEST_METHOD(ValidateToken_FakeToken_EmitsFalse)
		{
			LichessClient client;

			bool signalFired = false;
			bool okValue = true;
			QString username;

			QObject::connect(&client, &LichessClient::tokenValidated,
				[&](bool ok, QString name) {
					okValue = ok;
					username = name;
					signalFired = true;
				});

			client.validateToken("this_is_not_a_real_token_xyz");

			waitForSignal(signalFired);

			Assert::IsTrue(signalFired, L"tokenValidated signal must fire within 5 s");
			Assert::IsFalse(okValue, L"Fake token must not validate");
			Assert::IsTrue(username.isEmpty(), L"Username must be empty for rejected token");
		}

		TEST_METHOD(ValidateToken_RealToken_EmitsTrue)
		{
			const QString lichessToken = qEnvironmentVariable("LICHESS_TEST_TOKEN");
			if (lichessToken.isEmpty()) {
				Logger::WriteMessage("LICHESS_TEST_TOKEN not set — skipping real-token test");
				return;
			}

			LichessClient client;

			bool signalFired = false;
			bool okValue = false;
			QString username;

			QObject::connect(&client, &LichessClient::tokenValidated,
				[&](bool ok, QString name) {
					okValue = ok;
					username = name;
					signalFired = true;
				});

			client.validateToken(lichessToken);

			waitForSignal(signalFired);

			Assert::IsTrue(signalFired, L"tokenValidated signal must fire within 5 s");
			Assert::IsTrue(okValue, L"Real token must validate successfully");
			Assert::IsFalse(username.isEmpty(), L"Real token must return a username");
		}
	};
}