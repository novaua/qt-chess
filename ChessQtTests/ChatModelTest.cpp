#include <CppUnitTest.h>
#include "chatmodel.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// LI-08: ChatModel: the rows of an online game's chat, who said them, the unread count, the echo of our own
// lines, and the server's copy replacing them.
namespace ChatModelTests
{
	static OnlineChatLine line(const char* user, const char* text) { return OnlineChatLine(QString::fromLatin1(user), QString::fromLatin1(text)); }
	static QString kind(const ChatModel& m, int row) { return m.data(m.index(row), ChatModel::KindRole).toString(); }
	static QString text(const ChatModel& m, int row) { return m.data(m.index(row), ChatModel::TextRole).toString(); }
	static QString who(const ChatModel& m, int row) { return m.data(m.index(row), ChatModel::WhoRole).toString(); }
	static QString title(const ChatModel& m, int row) { return m.data(m.index(row), ChatModel::TitleRole).toString(); }

	static void people(ChatModel& m) { m.setPeople(QStringLiteral("Me"), QStringLiteral("Magnus"), QStringLiteral("GM"), QStringLiteral("lichess")); }
	// LI-30: a line with its side, as Viger Chess sends it.
	static OnlineChatLine line(const char* user, const char* text, const char* color)
	{
		return OnlineChatLine(QString::fromLatin1(user), QString::fromLatin1(text), QString::fromLatin1(color));
	}
	// Two guests on Viger Chess: both are "Player"; we play White. The opponent's title, to see it given by side.
	static void guests(ChatModel& m) { m.setPeople(QStringLiteral("Player"), QStringLiteral("Player"), QStringLiteral("X"), QString(), QStringLiteral("white")); }

	TEST_CLASS(ChatModelTest)
	{
	public:
		TEST_METHOD(Received_Opponent_Line_Is_A_Row_And_Unread_Test)
		{
			ChatModel m; people(m);
			Assert::IsTrue(m.addReceived(line("magnus", "Hello")));
			Assert::AreEqual(1, m.rowCount());
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 0));
			Assert::AreEqual(QStringLiteral("Hello"), text(m, 0));
			Assert::AreEqual(QStringLiteral("magnus"), who(m, 0));
			Assert::AreEqual(QStringLiteral("GM"), title(m, 0), L"the opponent's title, names compared without case");
			Assert::AreEqual(1, m.unread());
		}

		TEST_METHOD(Open_Window_Counts_No_Unread_And_Opening_Clears_Test)
		{
			ChatModel m; people(m);
			m.addReceived(line("Magnus", "one"));
			int changes = 0;
			QObject::connect(&m, &ChatModel::unreadChanged, [&] { ++changes; });
			m.setOpen(true);
			Assert::AreEqual(0, m.unread());
			Assert::AreEqual(1, changes);
			m.addReceived(line("Magnus", "two"));
			Assert::AreEqual(0, m.unread(), L"a line that comes while the window is open is read");
			m.setOpen(false);
			m.addReceived(line("Magnus", "three"));
			Assert::AreEqual(1, m.unread());
		}

		TEST_METHOD(Server_Line_Has_Its_Own_Kind_Test)
		{
			ChatModel m; people(m);
			m.addReceived(line("lichess", "Magnus offers a draw"));
			Assert::AreEqual(QStringLiteral("server"), kind(m, 0));
			Assert::AreEqual(QStringLiteral(""), title(m, 0));
		}

		TEST_METHOD(Echo_Of_Our_Own_Line_Is_Dropped_Once_Test)
		{
			ChatModel m; people(m);
			m.addMine(QStringLiteral("Hi"));
			Assert::AreEqual(1, m.rowCount());
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 0));
			Assert::IsFalse(m.addReceived(line("me", "Hi")), L"its echo is not a new row");
			Assert::AreEqual(1, m.rowCount());
			Assert::AreEqual(0, m.unread());
			Assert::IsTrue(m.addReceived(line("Me", "Hi")), L"the same words again are a new line (said elsewhere)");
			Assert::AreEqual(2, m.rowCount());
			Assert::AreEqual(0, m.unread(), L"our own line is never unread");
		}

		TEST_METHOD(Echo_Before_The_Posts_Answer_Makes_One_Row_Test)
		{
			ChatModel m; people(m);
			m.notePending(QStringLiteral("Hi"));
			Assert::IsTrue(m.addReceived(line("Me", "Hi")), L"the echo first: its row is ours");
			Assert::AreEqual(1, m.rowCount());
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 0));
			m.addMine(QStringLiteral("Hi")); // the POST's answer: no second row
			Assert::AreEqual(1, m.rowCount());
			Assert::IsTrue(m.addReceived(line("Me", "Hi")), L"the same words again: said elsewhere, a new row");
			Assert::AreEqual(2, m.rowCount());
		}

		TEST_METHOD(A_Refused_Line_Is_Not_Waited_For_Test)
		{
			ChatModel m; people(m);
			m.notePending(QStringLiteral("Hi"));
			m.dropPending(QStringLiteral("Hi"));
			m.addReceived(line("Me", "Hi")); // said on the website: a row
			m.addMine(QStringLiteral("Hi"));  // a later send of the same words: its own row (the echo was not an early one)
			Assert::AreEqual(2, m.rowCount());
		}

		TEST_METHOD(Keeps_Only_The_Last_MaxRows_Test)
		{
			ChatModel m; people(m);
			for (int i = 0; i < ChatModel::MaxRows + 5; ++i)
				m.addReceived(OnlineChatLine(QStringLiteral("Magnus"), QString::number(i)));
			Assert::AreEqual(int(ChatModel::MaxRows), m.rowCount());
			Assert::AreEqual(QStringLiteral("5"), text(m, 0));
			Assert::AreEqual(QString::number(ChatModel::MaxRows + 4), text(m, m.rowCount() - 1));
		}

		TEST_METHOD(Replace_Gives_The_Servers_Copy_And_Only_The_New_Foreign_Lines_Test)
		{
			ChatModel m; people(m);
			m.addReceived(line("Magnus", "a"));
			m.setOpen(true); m.setOpen(false); // read
			Assert::AreEqual(0, m.unread());

			const auto added = m.replace({ line("Magnus", "a"), line("Me", "b"), line("Magnus", "c"), line("lichess", "d") });
			Assert::AreEqual(4, m.rowCount());
			Assert::AreEqual(2, int(added.size()), L"c and d are new; b is ours");
			Assert::AreEqual(QStringLiteral("c"), added.at(0).text());
			Assert::AreEqual(2, m.unread());
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 1));

			const auto again = m.replace({ line("Magnus", "a"), line("Me", "b"), line("Magnus", "c"), line("lichess", "d") });
			Assert::IsTrue(again.isEmpty(), L"the same list again adds nothing");
			Assert::AreEqual(2, m.unread());
		}

		TEST_METHOD(Replace_Keeps_A_Line_Of_Ours_That_Went_After_The_Answer_Was_Made_Test)
		{
			ChatModel m; people(m);
			m.addMine(QStringLiteral("gg"));
			m.replace({ line("Magnus", "hi") }); // its answer was made before our POST
			Assert::AreEqual(2, m.rowCount());
			Assert::AreEqual(QStringLiteral("gg"), text(m, 1));
			Assert::IsFalse(m.addReceived(line("Me", "gg")), L"and its echo is still dropped");
			Assert::AreEqual(2, m.rowCount());

			m.addMine(QStringLiteral("bye"));
			m.replace({ line("Magnus", "hi"), line("Me", "gg"), line("Me", "bye") }); // now it has them
			Assert::AreEqual(3, m.rowCount());
			Assert::IsTrue(m.addReceived(line("Me", "bye")), L"nothing waits for an echo any more");
		}

		TEST_METHOD(Clear_Forgets_Rows_People_And_Unread_Test)
		{
			ChatModel m; people(m);
			m.addReceived(line("Magnus", "hi"));
			m.clear();
			Assert::AreEqual(0, m.rowCount());
			Assert::AreEqual(0, m.unread());
			m.addReceived(line("Me", "x"));
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 0), L"the people are forgotten until setPeople");
			m.addReceived(line("Me", "y", "white"));
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 1), L"our side too");
		}

		// LI-30: two guests, both "Player": a line is told by its side, not by the name.
		TEST_METHOD(Same_Names_Told_Apart_By_Side_Test)
		{
			ChatModel m; guests(m);
			Assert::IsTrue(m.addReceived(line("Player", "Good luck", "black")));
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 0), L"Black's line: the opponent's, although the name is ours");
			Assert::AreEqual(QStringLiteral("X"), title(m, 0));
			Assert::AreEqual(1, m.unread(), L"unread, so the badge and the sound come");

			m.addMine(QStringLiteral("Hello"));
			Assert::IsFalse(m.addReceived(line("Player", "Hello", "white")), L"White's: the echo of ours");
			Assert::IsTrue(m.addReceived(line("Player", "Hello", "black")), L"the same words from Black: a new line");
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 1));
			Assert::AreEqual(QStringLiteral(""), title(m, 1));
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 2));
			Assert::AreEqual(2, m.unread());
		}

		// LI-30: the server's copy (GET) the same way: only Black's lines are new foreign ones.
		TEST_METHOD(Replace_Tells_Same_Names_Apart_By_Side_Test)
		{
			ChatModel m; guests(m);
			const QList<OnlineChatLine> added = m.replace({ line("Player", "Hello", "white"), line("Player", "Hi", "black") });
			Assert::AreEqual(2, m.rowCount());
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 0));
			Assert::AreEqual(QStringLiteral("opponent"), kind(m, 1));
			Assert::AreEqual(1, int(added.size()));
			Assert::AreEqual(QStringLiteral("Hi"), added.first().text());
			Assert::AreEqual(1, m.unread());
		}

		// LI-30: without a side on either part (Lichess's lines; a side not known), the name decides, as before.
		TEST_METHOD(Without_A_Side_The_Name_Decides_Test)
		{
			ChatModel m; people(m); // no side of ours
			m.addReceived(line("Me", "a", "black"));
			Assert::AreEqual(QStringLiteral("mine"), kind(m, 0), L"we have no side: by the name");
			ChatModel n; guests(n);
			n.addReceived(line("Player", "b"));
			Assert::AreEqual(QStringLiteral("mine"), kind(n, 0), L"the line has no side: by the name");
			n.addReceived(line("Someone", "c"));
			Assert::AreEqual(QStringLiteral("opponent"), kind(n, 1));
		}
	};
}
