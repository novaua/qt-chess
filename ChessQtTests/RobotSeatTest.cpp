#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QThread>
#include <CppUnitTest.h>
#include "FakeUciSupport.h"
#include "Game.h"
#include "robotseat.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// BL-52: a robot at the board, on FakeUci: its answers, those that no longer count, its stop, two at once.
namespace RobotSeatTests
{
	TEST_CLASS(RobotSeatTest)
	{
		std::unique_ptr<FakeUciRun> _engine;

		static Chess::MovesHistory play(const QStringList& moves)
		{
			Chess::Game game;
			for (const QString& move : moves)
				game.DoMove(Chess::Move::Parse(move.toStdString()));
			return game.GetGameRecord();
		}

		static void startAt(RobotSeat& seat, int level)
		{
			seat.sit(std::nullopt, {});
			seat.beginGame(level);
			seat.start(Chess::StartPosition(), 0, false);
		}

	public:
		TEST_METHOD_INITIALIZE(SetUp)
		{
			_engine = std::make_unique<FakeUciRun>();
			Assert::IsTrue(_engine->IsReady(), L"FakeUci.exe is built next to the tests");
			_engine->UseAsTheEngine();
			_engine->Set("FAKEUCI_MOVES", "e2e4 e7e5 g1f3 b8c6");
		}

		TEST_METHOD_CLEANUP(TearDown) { _engine.reset(); }

		TEST_METHOD(ThinksUntilItsMoveIsPlayed)
		{
			RobotSeat seat;
			QSignalSpy found(&seat, &RobotSeat::moveFound);
			startAt(seat, 5);
			Assert::IsTrue(seat.isRunning());
			Assert::IsFalse(seat.isThinking());
			Assert::AreEqual(1, seat.engines().count(), L"its engine from the first ply");
			seat.ask(play({ "e2e4" }), 0);
			Assert::IsTrue(seat.isThinking());
			Assert::IsTrue(found.wait(10000), L"an answer came");
			Assert::AreEqual(QString("e7e5"), found.first().first().toString());
			Assert::IsTrue(seat.isThinking(), L"until its move is on the board");
			seat.answerDone();
			Assert::IsFalse(seat.isThinking());
		}

		TEST_METHOD(ADroppedAnswerNeverComes_TheNextOneDoes)
		{
			RobotSeat seat;
			QSignalSpy found(&seat, &RobotSeat::moveFound);
			startAt(seat, 5);
			seat.ask(play({ "e2e4" }), 0);
			seat.dropAnswer(); // a takeback
			Assert::IsFalse(seat.isThinking());
			seat.ask(play({ "e2e4", "e7e5", "g1f3" }), 0);
			Assert::IsTrue(found.wait(10000));
			Assert::AreEqual(1, (int)found.count());
			Assert::AreEqual(QString("b8c6"), found.first().first().toString(), L"only the last question's");
		}

		TEST_METHOD(StoppedWhileThinking_AtOnceAndSilent)
		{
			_engine->Set("FAKEUCI_DELAY_MS", "5000");
			RobotSeat seat;
			QSignalSpy found(&seat, &RobotSeat::moveFound);
			QSignalSpy failed(&seat, &RobotSeat::moveFailed);
			startAt(seat, 5);
			seat.ask(play({ "e2e4" }), 0);
			QThread::msleep(300);
			QElapsedTimer timer;
			timer.start();
			seat.stop();
			Assert::IsTrue(timer.elapsed() < 100, L"the window doesn't wait for the engine (BL-16)");
			Assert::IsFalse(seat.isRunning());
			Assert::IsFalse(seat.isThinking());
			seat.waitForStopped();
			Assert::IsTrue(timer.elapsed() < 2500, L"the engine was ended, not waited out");
			QCoreApplication::processEvents();
			Assert::AreEqual(0, (int)(found.count() + failed.count()));
		}

		TEST_METHOD(TwoSeats_EachAnswersItsOwnQuestion)
		{
			RobotSeat white, black;
			QSignalSpy whiteFound(&white, &RobotSeat::moveFound);
			QSignalSpy blackFound(&black, &RobotSeat::moveFound);
			startAt(white, 5);
			startAt(black, 5);
			white.ask(play({}), 0);
			Assert::IsTrue(whiteFound.wait(10000));
			Assert::AreEqual(QString("e2e4"), whiteFound.first().first().toString());
			Assert::AreEqual(0, (int)blackFound.count());
			black.ask(play({ "e2e4" }), 0);
			Assert::IsTrue(blackFound.wait(10000));
			Assert::AreEqual(QString("e7e5"), blackFound.first().first().toString());
			Assert::AreEqual(1, (int)whiteFound.count());
		}

		TEST_METHOD(AResumedGame_KeepsItsEngines_AnotherOneBeginsAStretch)
		{
			RobotSeat seat;
			const RobotEngines kept(RobotEngine("Lc0 v0.32.1", "The LCZero Authors", false));
			seat.resumeGame(std::nullopt, GameCharacter(), 4, kept, {});
			Assert::AreEqual(4, seat.level());
			seat.start(Chess::StartPosition(), 12, false); // the bundled one goes on
			Assert::AreEqual(2, seat.engines().count());
			Assert::AreEqual(12, seat.engines().fromPly(1));
			Assert::IsTrue(seat.engines().current().bundled());
		}
	};
}
