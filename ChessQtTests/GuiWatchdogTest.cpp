#include <CppUnitTest.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <windows.h>
#include "applog.h"
#include "guiwatchdog.h"
#include "TestSupport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

// GuiWatchdog (BL-28): a GUI thread that hangs is told in the log, with where it hangs.
namespace GuiWatchdogTests
{
	TEST_CLASS(GuiWatchdogTest)
	{
		QTemporaryDir _dir;
		QString _path = _dir.filePath("app.log");
		QtMessageHandler _before = nullptr;

		TEST_METHOD_INITIALIZE(Init)
		{
			Assert::IsTrue(AppLog::open(_path, true));
			_before = qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& message) {
				AppLog::write("TEST", message);
			});
		}
		TEST_METHOD_CLEANUP(Cleanup)
		{
			qInstallMessageHandler(_before);
			AppLog::close();
		}

		static void runEvents(int ms)
		{
			QElapsedTimer timer;
			timer.start();
			while (timer.elapsed() < ms) {
				QCoreApplication::processEvents();
				Sleep(5);
			}
		}
		QString log() const
		{
			QFile file(_path);
			return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
		}

	public:
		TEST_METHOD(AStallIsLoggedWithItsStack)
		{
			{
				GuiWatchdog watchdog(std::chrono::milliseconds(300));
				runEvents(100);
				Sleep(1200);
				runEvents(100);
			}
			const QString text = log();
			Assert::IsTrue(text.contains("[Watchdog] the GUI thread hasn't answered for"), text.toStdWString().c_str());
			Assert::IsTrue(text.contains("Sleep"), text.toStdWString().c_str()); // where it hung
			Assert::IsTrue(text.contains("ChessQtTests.dll"), text.toStdWString().c_str()); // and who called it
			Assert::IsTrue(text.contains("[Watchdog] the GUI thread answers again after"), text.toStdWString().c_str());
		}

		TEST_METHOD(AThreadThatAnswersIsNotLogged)
		{
			{
				GuiWatchdog watchdog(std::chrono::milliseconds(1000));
				runEvents(1500);
			}
			Assert::IsFalse(log().contains("[Watchdog]"), log().toStdWString().c_str());
		}
	};
}
