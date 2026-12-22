#include "stdafx.h"

#include "fakeengine.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// FakeUci.exe: the UI tests' engine (BL-05 step 3). The app runs it instead of Stockfish when
// CHESS_ENGINE_PATH names it (UciConnector::EngineCandidates). See fakeengine.h for its moves.
//   FAKEUCI_MOVES="e2e4 e7e5 g1f3"   the game it follows (its own half of it)
//   FAKEUCI_DELAY_MS=2000            how long it thinks before each answer
// Another engine than Stockfish (BL-06):
//   FAKEUCI_WITHOUT="UCI_Elo UCI_LimitStrength"   options it doesn't have (also MultiPV, UCI_Chess960)
//   FAKEUCI_ELO_RANGE="1500 2800"                 its UCI_Elo range (else Stockfish's 1320-3190)
//   FAKEUCI_BANNER=1                              a logo before "id name", as Lc0's
//   FAKEUCI_LOG=C:\...\fakeuci.log                appends "cwd <its working folder>", then every line it is sent
static std::string Env(const char* name)
{
	char* value = nullptr;
	size_t size = 0;
	std::string text;
	if (_dupenv_s(&value, &size, name) == 0 && value) {
		text = value;
		free(value);
	}
	return text;
}

int main()
{
	std::vector<std::string> script;
	std::istringstream moves(Env("FAKEUCI_MOVES"));
	for (std::string move; moves >> move;)
		script.push_back(move);
	const int delayMs = std::atoi(Env("FAKEUCI_DELAY_MS").c_str());

	FakeEngine engine(script, delayMs);

	std::set<std::string> without;
	std::istringstream leftOut(Env("FAKEUCI_WITHOUT"));
	for (std::string option; leftOut >> option;)
		without.insert(option);
	engine.LeaveOut(without);
	std::istringstream range(Env("FAKEUCI_ELO_RANGE"));
	int eloMin = 0, eloMax = 0;
	if (range >> eloMin >> eloMax)
		engine.SetEloRange(eloMin, eloMax);
	engine.SetBanner(Env("FAKEUCI_BANNER") == "1");

	std::ofstream log;
	const std::string logPath = Env("FAKEUCI_LOG");
	if (!logPath.empty()) {
		log.open(logPath, std::ios::app);
		log << "cwd " << std::filesystem::current_path().string() << std::endl;
	}
	engine.Run(std::cin, std::cout, log.is_open() ? &log : nullptr);
	return 0;
}
