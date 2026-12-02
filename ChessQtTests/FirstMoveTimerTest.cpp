#include <CppUnitTest.h>
#include "firstmovetimer.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// FirstMoveTimer (LI-26): the server's time left for a game's first move, in whole seconds, and whether it ran out
// (an abort then has its reason; review of #279: not one the opponent made seconds before).
namespace FirstMoveTimerTests
{
	TEST_CLASS(FirstMoveTimerTest)
	{
		TEST_METHOD(NoneAwaited)
		{
			FirstMoveTimer timer;
			Assert::AreEqual(-1, timer.secondsLeft());
			Assert::AreEqual(-1, timer.ply());
			Assert::IsFalse(timer.expired());
		}

		TEST_METHOD(SecondsRoundedUp_WithItsPly)
		{
			FirstMoveTimer timer;
			timer.start(29935, 0);
			Assert::AreEqual(30, timer.secondsLeft());
			Assert::AreEqual(0, timer.ply());
			timer.start(45000, 1);
			Assert::AreEqual(45, timer.secondsLeft());
			Assert::AreEqual(1, timer.ply());
		}

		// Run out: the server's abort is for the first move. With more than half a second left it isn't (the
		// opponent aborted the game on purpose, or the server's abort came early).
		TEST_METHOD(ExpiredOnlyAtTheEnd)
		{
			FirstMoveTimer timer;
			timer.start(1500, 0);
			Assert::IsFalse(timer.expired(), L"1.5 s left");
			timer.start(300, 0);
			Assert::IsTrue(timer.expired(), L"0.3 s left: the network's delay");
			timer.start(0, 0);
			Assert::IsTrue(timer.expired());
			Assert::AreEqual(0, timer.secondsLeft(), L"stays at 0 until the server ends the game");
		}

		TEST_METHOD(StopEndsIt)
		{
			FirstMoveTimer timer;
			int changes = 0;
			QObject::connect(&timer, &FirstMoveTimer::secondsLeftChanged, [&] { ++changes; });
			timer.start(0, 1);
			timer.stop();
			Assert::AreEqual(-1, timer.secondsLeft());
			Assert::AreEqual(-1, timer.ply());
			Assert::IsFalse(timer.expired(), L"stopped: the end isn't the first move's");
			Assert::AreEqual(2, changes); // -1 → 0 → -1
			timer.start(-1, 2);           // a state without expiration
			Assert::AreEqual(-1, timer.secondsLeft());
		}
	};
}
