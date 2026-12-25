#include "stdafx.h"

#include "fakeengine.h"

#define NOMINMAX
#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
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
//   FAKEUCI_BREAK=nouciok | illegal               no "uciok"; every move e2e5 (the engine check's tests)
//   FAKEUCI_NAME="Lc0 v0.32.1 (fake)"             its "id name"
//   FAKEUCI_AUTHOR="The LCZero Authors."          its "id author" (else Chess++)
//   FAKEUCI_INFO=lc0                              its "info" lines in Lc0's order ("score … multipv N pv …")
//   FAKEUCI_NETWORKS=1                            plays with network files (WeightsFile) and says its policy, as Lc0
// A file fakeuci.env beside the exe (NAME=value lines) sets these for that copy alone, over the
// environment: a UI test adds a copy that is another engine than the app's FakeUci.
static std::map<std::string, std::string> FileSettings()
{
	std::map<std::string, std::string> settings;
	wchar_t exe[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::ifstream file(std::filesystem::path(exe).parent_path() / "fakeuci.env");
	for (std::string line; std::getline(file, line);) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		const size_t eq = line.find('=');
		if (eq != std::string::npos)
			settings[line.substr(0, eq)] = line.substr(eq + 1);
	}
	return settings;
}

static std::string Env(const char* name)
{
	static const std::map<std::string, std::string> file = FileSettings();
	if (auto it = file.find(name); it != file.end())
		return it->second;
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
	engine.SetBreak(Env("FAKEUCI_BREAK"));
	engine.SetName(Env("FAKEUCI_NAME"));
	engine.SetAuthor(Env("FAKEUCI_AUTHOR"));
	engine.SetLc0Info(Env("FAKEUCI_INFO") == "lc0");

	engine.SetTakesNetworks(Env("FAKEUCI_NETWORKS") == "1");

	std::ofstream log;
	const std::string logPath = Env("FAKEUCI_LOG");
	if (!logPath.empty()) {
		log.open(logPath, std::ios::app);
		log << "cwd " << reinterpret_cast<const char*>(std::filesystem::current_path().u8string().c_str()) << std::endl;
	}
	engine.Run(std::cin, std::cout, log.is_open() ? &log : nullptr);
	return 0;
}
