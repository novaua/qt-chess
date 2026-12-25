// UciConnector.cpp : Defines the functions for the static library.
//

#include "pch.h"
#include "UciConnector.h"
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <fstream>
#include <format>

#ifdef Q_OS_WIN
#define NOMINMAX // keep std::min/std::max usable below
#include <windows.h>
#endif

const QString UciEngineProgrammExe = "stockfish.exe";

const std::string UciInitCommand = "uci";
const std::string UciOkCommand = "uciok";
const std::string UciNewGameCommand = "ucinewgame";
const std::string ReadyCommand = "isready";
const std::string ReadyOkCommand = "readyok";
const std::string BestMoveCommand = "bestmove";
const std::string QuitCommand = "quit";
const std::string LimitStrengthOption = "UCI_LimitStrength";
const std::string EloOption = "UCI_Elo";
const std::string MultiPvOption = "MultiPV";
const std::string Chess960Option = "UCI_Chess960";
const std::string WeightsOption = "WeightsFile";
const std::string MoveStatsOption = "VerboseMoveStats";
const std::string PolicyTemperatureOption = "PolicyTemperature";

// Stockfish's UCI_Elo range: used when an engine gives none.
constexpr int DefaultMinElo = 1320, DefaultMaxElo = 3190;
// "isready" may wait for a network to load (BL-06): longer than a line of a search.
constexpr int ReadyTimeoutMs = 30000;

const std::regex IdNameRegex("id name (.*)");
const std::regex IdAuthorRegex("id author (.*)");
const std::regex OptionNameRegex("option name (.*) type (.*)");
const std::regex BestMoveRegex("bestmove (\\S+) ponder (\\S+)");
const std::regex BestMoveRegex1("bestmove (\\S+)");
const std::regex PolicyRegex("info string ([a-h][1-8][a-h][1-8][nbrq]?) .*\\(P: *([0-9.]+)%\\).*");

// Write one UCI command line to the engine's stdin.
static void sendLine(QProcess* proc, const std::string& text)
{
	std::string msg = text + "\n";
	proc->write(msg.c_str(), static_cast<qint64>(msg.size()));
	proc->waitForBytesWritten(3000);
}

// Block until one complete line is available, then return it trimmed.
// Returns empty string on timeout or process exit.
static std::string readLineBlocking(QProcess* proc, int timeoutMs = 5000)
{
	while (!proc->canReadLine()) {
		if (proc->state() != QProcess::Running)
			return "";
		if (!proc->waitForReadyRead(timeoutMs))
			return "";
	}
	return QString(proc->readLine()).trimmed().toStdString();
}

// "spin default 1320 min 1320 max 3190", "check default false", "string default <autodiscover>",
// "combo default blas var blas var eigen", "button". A value runs until the next keyword (a string's
// default can have spaces, or be empty).
UciOption::UciOption(const std::string& rest)
{
	std::istringstream in(rest);
	in >> _type;
	std::string word, key, value;
	bool hasMin = false, hasMax = false;
	auto store = [&]() {
		if (key == "default")
			_default = value;
		else if (key == "min" || key == "max") {
			try {
				(key == "min" ? _min : _max) = std::stoi(value);
				(key == "min" ? hasMin : hasMax) = true;
			}
			catch (const std::exception&) {} // not a number: no range
		}
	};
	while (in >> word) {
		if (word == "default" || word == "min" || word == "max" || word == "var") {
			store();
			key = word;
			value.clear();
		}
		else
			value += (value.empty() ? "" : " ") + word;
	}
	store();
	_hasRange = hasMin && hasMax;
}

UciInfoLine::UciInfoLine(const std::string& line)
{
	std::istringstream in(line);
	std::string word;
	if (!(in >> word) || word != "info")
		return;
	bool hasScore = false, bound = false;
	while (in >> word) {
		if (word == "string")
			return; // free text to the end of the line
		if (word == "multipv") {
			if (!(in >> _rank) || _rank < 1)
				return;
		}
		else if (word == "score") {
			std::string kind;
			int value = 0;
			if (!(in >> kind >> value) || (kind != "cp" && kind != "mate"))
				return;
			_scoreCp = kind == "cp" ? value : value > 0 ? MateScoreCp - value : -MateScoreCp - value;
			hasScore = true;
		}
		else if (word == "lowerbound" || word == "upperbound")
			bound = true;
		else if (word == "pv") {
			in >> _move; // the rest of the line is the line of moves
			break;
		}
	}
	_isResult = hasScore && !bound && !_move.empty();
}

std::optional<PolicyMove> PolicyMove::FromInfoLine(const std::string& line)
{
	std::smatch m;
	if (line.rfind("info string ", 0) != 0 || !std::regex_match(line, m, PolicyRegex))
		return std::nullopt;
	return PolicyMove(m[1], std::strtod(m[2].str().c_str(), nullptr));
}

UciConnector::UciConnector(std::string enginePath)
	: _initOk(false), _requestedPath(std::move(enginePath))
{
	_uciEngine = std::make_unique<QProcess>();
	_uciEngine->setReadChannel(QProcess::StandardOutput);
}

std::mutex UciConnector::_ownEngineMutex;
std::string UciConnector::_ownEngine;

void UciConnector::SetOwnEngine(const std::string& path)
{
	std::lock_guard<std::mutex> lock(_ownEngineMutex);
	_ownEngine = path;
}

// The one the app downloaded (SetOwnEngine) first, then the engine installed next to the app (./engines/), then one
// on the system PATH. CHESS_ENGINE_PATH
// names the only one instead: the UI tests' stand-in engine (FakeUci, BL-05), never Stockfish then.
std::vector<std::string> UciConnector::EngineCandidates()
{
	const QString forced = qEnvironmentVariable("CHESS_ENGINE_PATH");
	if (!forced.isEmpty())
		return { forced.toStdString() };
	const QString enginesDir = QCoreApplication::applicationDirPath() + "/engines";
	std::vector<std::string> paths;
	{
		std::lock_guard<std::mutex> lock(_ownEngineMutex);
		if (!_ownEngine.empty() && QFileInfo(QString::fromStdString(_ownEngine)).isFile())
			paths.push_back(_ownEngine);
	}
	for (const QString& path : { QStandardPaths::findExecutable(UciEngineProgrammExe, { enginesDir }),
	                             QStandardPaths::findExecutable(UciEngineProgrammExe) }) {
		if (!path.isEmpty() && std::find(paths.begin(), paths.end(), path.toStdString()) == paths.end())
			paths.push_back(path.toStdString());
	}
	return paths;
}

void UciConnector::Init()
{
	// Init() is also the restart path after the engine exited (Stockfish 18+ quits on
	// an illegal move in "position ... moves"), so drop any previous process state.
	CloseProcessHandle();
	if (_uciEngine->state() != QProcess::NotRunning) {
		_uciEngine->kill();
		_uciEngine->waitForFinished(1000);
	}
	_opt.clear();
	_options.clear();
	_author.clear();
	_initOk = false;
	// A new start: a Kill() from now on ends it, also one that comes before the process exists
	// (BL-16 review: a stop during the engine's start used to wait for the whole handshake).
	_killed.store(false);

	// A candidate that is found but fails to start (e.g. a corrupt download) falls through to the next one.
	const bool requested = !_requestedPath.empty();
	if (requested && !QFileInfo(QString::fromStdString(_requestedPath)).isFile())
		throw std::runtime_error("UciConnector: the chess engine isn't there: " + _requestedPath);
	const std::vector<std::string> candidates = requested ? std::vector<std::string>{ _requestedPath } : EngineCandidates();
	const bool found = !candidates.empty();
	bool started = false;
	for (const std::string& sfPath : candidates) {
		// In its own folder: Lc0 finds its network there, other engines their NNUE or config files.
		const QFileInfo exe(QString::fromStdString(sfPath));
		_uciEngine->setWorkingDirectory(exe.absolutePath());
		_uciEngine->start(exe.absoluteFilePath(), QStringList());
		if (_uciEngine->waitForStarted(5000)) {
			started = true;
			_enginePath = sfPath;
			OpenProcessHandle();
			Trace("-- engine started: " + _enginePath);
			if (_killed.load())
				Kill(); // killed before its handle was open: end it now (the handshake below then ends at once)
			break;
		}
		_uciEngine->kill();
		_uciEngine->waitForFinished(1000);
	}

	if (!found)
		throw std::runtime_error(
			"UciConnector: stockfish.exe not found in ./engines/ or on PATH");
	if (!started)
		throw std::runtime_error(requested ? "UciConnector: failed to start the chess engine " + _requestedPath
		                                   : std::string("UciConnector: failed to start stockfish"));

	sendLine(_uciEngine.get(), UciInitCommand);

	// A process that starts but never sends "uciok" (a wrong executable, a corrupt download) must
	// not keep the engine thread here forever: bound the whole handshake.
	const auto handshakeDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
	while (_uciEngine->state() == QProcess::Running) {
		if (std::chrono::steady_clock::now() > handshakeDeadline)
			throw std::runtime_error("UciConnector: the engine did not answer 'uci' within 10 s");
		std::string line = readLineBlocking(_uciEngine.get(), 5000);
		if (line.empty())
			continue; // a read timeout: the deadline above bounds it

		if (line.find(UciOkCommand) != std::string::npos)
			break;

		std::cmatch m;
		if (std::regex_match(line.c_str(), m, IdNameRegex))
			_opt["id"] = m[1];
		else if (std::regex_match(line.c_str(), m, IdAuthorRegex))
			_author = m[1];
		else if (std::regex_match(line.c_str(), m, OptionNameRegex)) {
			_opt[m[1]] = m[2];
			_options[m[1]] = UciOption(m[2]);
		}
	}

	if (_uciEngine->state() == QProcess::Running)
		NameOwnNetwork();
	_initOk = CheckReady();
}

static void Log(const std::string& line)
{
#ifdef _DEBUG
	auto logFileName = "uci_debug_log.txt";
	auto now = std::chrono::system_clock::now();

	// Format directly into a std::string (HH:MM:SS format)
	std::string time_str = std::format("{:%H:%M:%S}", now);

	std::ofstream log(logFileName, std::ios::app);
	log << "[" << time_str << "] " << line << std::endl << std::flush;
#endif // DEBUG
}

std::string UciConnector::ProcessCommand(const Command& comm, std::vector<std::string>* lines)
{
	Log(std::format(">>> Processing command: '{0}', expecting response: '{1}'",
		comm.Request, comm.Response));

	Trace(">> " + comm.Request);
	sendLine(_uciEngine.get(), comm.Request);
	if (comm.Response.empty())
		return "";

	// A search prints an "info depth" line per depth (times MultiPV). Keep them out of the
	// short trace buffer, which must still hold the position/go commands when a request
	// fails; trace only how many there were and the last one.
	std::string line, lastSearchInfo;
	int searchInfoCount = 0;
	auto traceSearchInfo = [&] {
		if (searchInfoCount > 0)
			Trace(std::format("<< ({} search info lines, last:) {}", searchInfoCount, lastSearchInfo));
		searchInfoCount = 0;
	};

	while (_uciEngine->state() == QProcess::Running) {
		line = readLineBlocking(_uciEngine.get(), comm.TimeoutMs);
		if (line.empty())
			break;
		if (line.rfind("info depth", 0) == 0 || PolicyMove::FromInfoLine(line)) {
			lastSearchInfo = line;
			++searchInfoCount;
		}
		else {
			traceSearchInfo();
			Trace("<< " + line);
		}
		if (comm.IsSearch && line.rfind("error ", 0) == 0) {
			// It may have said so more than once (Lc0: for "position" too): what is left up to "readyok" is
			// read now, or the next search would take it for its own.
			CheckReady();
			throw EngineError(line.substr(6));
		}
		if (line.find(comm.Response) != std::string::npos)
			break;
		if (lines)
			lines->push_back(line);
	}
	traceSearchInfo();

	if (line.empty())
		Trace(_uciEngine->state() == QProcess::Running
			? std::format("<< (no output within {} s, engine still running)", comm.TimeoutMs / 1000)
			: "<< (no output, engine process is not running)");

	Log(std::format("Engine response: '{}' <<<", line));
	return line;
}

void UciConnector::Trace(const std::string& line)
{
	constexpr size_t MaxLines = 30, MaxLineLength = 240;
	_traffic.push_back(line.size() > MaxLineLength ? line.substr(0, MaxLineLength) + "..." : line);
	if (_traffic.size() > MaxLines)
		_traffic.pop_front();
}

std::string UciConnector::DebugState()
{
	std::string out = "engine: " + (_enginePath.empty() ? std::string("(not started)") : _enginePath);
	out += " [" + _opt["id"] + "]\n";

	out += "process: ";
	switch (_uciEngine->state()) {
	case QProcess::Running:    out += "running"; break;
	case QProcess::Starting:   out += "starting"; break;
	default:
		out += std::format("not running, exit code {}, {}", _uciEngine->exitCode(),
			_uciEngine->exitStatus() == QProcess::CrashExit ? "crashed" : "exited normally");
	}
	out += ", last error: " + _uciEngine->errorString().toStdString() + "\n";

	auto err = QString::fromLocal8Bit(_uciEngine->readAllStandardError()).trimmed();
	if (!err.isEmpty())
		out += "stderr: " + err.toStdString() + "\n";

	out += "recent traffic (oldest first):\n";
	for (const auto& l : _traffic)
		out += "  " + l + "\n";
	return out;
}

bool UciConnector::IsInitialized()
{
	return _initOk;
}

bool UciConnector::IsRunning() const
{
	return !_killed.load() && _uciEngine && _uciEngine->state() == QProcess::Running;
}

bool UciConnector::CheckReady()
{
	Command isReady = { ReadyCommand, ReadyOkCommand, ReadyTimeoutMs };
	auto response = ProcessCommand(isReady);
	return response == ReadyOkCommand;
}

bool UciConnector::NewGame()
{
	ProcessCommand({ UciNewGameCommand, "" });
	return CheckReady();
}

void UciConnector::ProcessHandleDeleter::operator()(void* handle) const
{
#ifdef Q_OS_WIN
	if (handle)
		CloseHandle(static_cast<HANDLE>(handle));
#else
	(void)handle;
#endif
}

void UciConnector::Kill()
{
	// Called from the GUI thread while the engine thread may be inside a blocking UCI read.
	// Terminate the process through its own Win32 handle: QProcess is thread-affine and must not be
	// touched here (2026-10-31, BL-15). The lock keeps a concurrent restart from closing the handle
	// underneath TerminateProcess(); the engine thread closes it.
	_killed.store(true); // QProcess may not notice the death until it next polls; IsRunning() must
	std::lock_guard<std::mutex> lock(_processMutex);
#ifdef Q_OS_WIN
	if (!_processHandle)
		return; // the process already exited, or was never started
	if (!TerminateProcess(static_cast<HANDLE>(_processHandle.get()), 1))
		qWarning() << "UciConnector: TerminateProcess failed, error" << int(GetLastError());
#endif
}

void UciConnector::OpenProcessHandle()
{
	CloseProcessHandle();
#ifdef Q_OS_WIN
	if (!_uciEngine || _uciEngine->state() == QProcess::NotRunning)
		return;
	const qint64 pid = _uciEngine->processId();
	if (pid <= 0)
		return;
	HANDLE handle = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
	if (!handle) {
		qWarning() << "UciConnector: OpenProcess failed for pid" << pid << ", error" << int(GetLastError());
		return;
	}
	std::lock_guard<std::mutex> lock(_processMutex);
	_processHandle.reset(handle);
#endif
}

void UciConnector::CloseProcessHandle()
{
	std::lock_guard<std::mutex> lock(_processMutex);
	_processHandle.reset(); // ProcessHandleDeleter closes it (under the lock)
}

UciConnector::~UciConnector()
{
	if (_uciEngine && _uciEngine->state() == QProcess::Running) {
		sendLine(_uciEngine.get(), QuitCommand);
		if (!_uciEngine->waitForFinished(3000)) {
			_uciEngine->kill();
			_uciEngine->waitForFinished(1000);
		}
	}
	CloseProcessHandle();
}

std::string UciConnector::GetOption(const std::string& op)
{
	// find(), not operator[]: inserting the key would make SetOption() accept an option
	// the engine doesn't have.
	auto it = _opt.find(op);
	return it == _opt.end() ? std::string() : it->second;
}

void UciConnector::SetOption(const std::string& op, const std::string& value)
{
	if (_opt.find(op) == _opt.end())
		throw std::invalid_argument("Unknown option: '" + op + "'");

	std::string cmd = "setoption name " + op + " value " + value;
	ProcessCommand({ cmd, "" });
	if (!CheckReady())
		throw std::logic_error("Setting: '" + op + "' failed!");

	_opt[op] = value;
}

const UciOption* UciConnector::Option(const std::string& op) const
{
	auto it = _options.find(op);
	return it == _options.end() ? nullptr : &it->second;
}

bool UciConnector::HasStrengthLimit() const
{
	return HasOption(LimitStrengthOption) && HasOption(EloOption);
}

std::string UciConnector::Name() const
{
	auto it = _opt.find("id");
	return it == _opt.end() ? std::string() : it->second;
}

bool UciConnector::PlaysChess960() const
{
	return HasOption(Chess960Option);
}

void UciConnector::SetDifficulty(int elo)
{
	// Skill Level alone barely affects Stockfish's actual strength; UCI_LimitStrength
	// + UCI_Elo is the documented way to make the engine genuinely play weaker.
	const UciOption* range = Option(EloOption);
	const bool hasRange = range && range->HasRange() && range->Min() <= range->Max();
	elo = std::clamp(elo, hasRange ? range->Min() : DefaultMinElo, hasRange ? range->Max() : DefaultMaxElo);
	SetOption(LimitStrengthOption, "true");
	SetOption(EloOption, std::to_string(elo));
}

void UciConnector::SetChess960(bool on)
{
	const std::string current = GetOption(Chess960Option); // "check default false" until it is set
	if (current.empty()) {
		if (on)
			throw std::runtime_error("The chess engine doesn't play Chess960 (it has no UCI_Chess960 option)");
		return;
	}
	if (current == (on ? "true" : "false") || (!on && current != "true"))
		return; // already so; never set is off
	SetOption(Chess960Option, on ? "true" : "false");
}

std::vector<std::string> UciConnector::GetOptions()
{
	std::vector<std::string> res;
	for (const auto& x : _opt)
		res.push_back(x.first);
	return res;
}

static std::string PositionCommand(const StartPosMoveRequest& req)
{
	std::string posCmd = req.Fen.empty()
		? "position startpos"
		: "position fen " + req.Fen;
	if (!req.Moves.empty()) {
		std::string moves;
		for (const auto& move : req.Moves) moves += move + " ";
		posCmd += " moves " + moves;
	}
	return posCmd;
}

static EngineMoveResponse ParseBestMove(const std::string& resp)
{
	std::cmatch m;
	if (std::regex_match(resp.c_str(), m, BestMoveRegex))
		return { m[1], m[2] };

	if (std::regex_match(resp.c_str(), m, BestMoveRegex1))
		return { m[1], {} };

	//c7c8q for a Queen or c7c8n for a Knight)

	throw std::logic_error("Engine move failed, response: '" + resp + "'");
}

EngineMoveResponse UciConnector::GetEngineMove(const StartPosMoveRequest& req,
	std::chrono::milliseconds moveTime)
{
	// Left at more lines by GetCandidateMoves(), the time would be shared among them.
	const std::string lines = GetOption(MultiPvOption); // "spin default 1 …" until it is set
	if (!lines.empty() && std::isdigit(static_cast<unsigned char>(lines.front())) && lines != "1")
		SetOption(MultiPvOption, "1");

	ProcessCommand({ PositionCommand(req), "" });

	auto moveMs = static_cast<int>(moveTime.count());
	// The move comes after its time: a line may be that long coming (an engine that prints no info).
	return ParseBestMove(ProcessCommand({ "go movetime " + std::to_string(moveMs), BestMoveCommand,
	                                      DefaultReadTimeoutMs + moveMs, true }));
}

std::vector<EngineCandidate> UciConnector::GetCandidateMoves(const StartPosMoveRequest& req,
	int count, int depth, std::chrono::milliseconds maxTime)
{
	// SetOption() throws for an engine without MultiPV, rather than silently returning a
	// single (best) candidate.
	if (GetOption(MultiPvOption) != std::to_string(count))
		SetOption(MultiPvOption, std::to_string(count));

	ProcessCommand({ PositionCommand(req), "" });

	std::vector<std::string> info;
	const int capMs = static_cast<int>(std::max<long long>(0, maxTime.count()));
	std::string go = "go depth " + std::to_string(depth);
	if (capMs > 0)
		go += " movetime " + std::to_string(capMs);
	auto best = ParseBestMove(ProcessCommand({ go, BestMoveCommand, DefaultReadTimeoutMs + capMs, true }, &info));

	// Each depth reports every MultiPV line again; later lines overwrite earlier ones,
	// so what is left is the deepest result for each rank (Stockfish's order of fields or Lc0's).
	std::map<int, EngineCandidate> byRank;
	for (const auto& line : info) {
		const UciInfoLine parsed(line);
		if (parsed.IsResult() && parsed.Rank() <= count)
			byRank[parsed.Rank()] = { parsed.Move(), parsed.ScoreCp() };
	}

	std::vector<EngineCandidate> res;
	for (const auto& [rank, c] : byRank)
		res.push_back(c);
	if (res.empty())
		res.push_back({ best.BestMove, 0 });
	return res;
}

bool UciConnector::TakesNetworks() const
{
	return HasOption(WeightsOption) && HasOption(MoveStatsOption) && HasOption(PolicyTemperatureOption);
}

// The system's code page has every letter of `text` (it writes the others as "?" or as a letter like them).
bool UciConnector::InCodePage(const QString& text)
{
	return QString::fromLocal8Bit(text.toLocal8Bit()) == text;
}

// Lc0 looks for the network beside its exe by its own path, which it reads in the code page: in a folder with other
// letters ("Łukasz" on a western Windows) it finds none and can't play. There it is told the file's name, as it runs in
// that folder (BL-53).
void UciConnector::NameOwnNetwork()
{
	const QDir folder(_uciEngine->workingDirectory());
	if (!TakesNetworks() || InCodePage(folder.absolutePath()))
		return;
	for (const QString& name : folder.entryList({ QStringLiteral("*.pb.gz"), QStringLiteral("*.pb") }, QDir::Files, QDir::Time)) {
		if (InCodePage(name)) {
			// Not SetOption(), which throws without a readyok: Init()'s own isready comes next.
			const std::string value = name.toLocal8Bit().toStdString();
			ProcessCommand({ std::string("setoption name ") + WeightsOption + " value " + value, "" });
			_opt[WeightsOption] = value;
			return;
		}
	}
}

// A file's path as an engine can open it: Lc0 reads it in the system's code page, so a folder like "Łukasz"
// or "Загрузки" sent as UTF-8 isn't found. One the code page can't write goes as its short (8.3) name,
// or, on a drive without those, relative to the engine's folder, where it runs: a downloaded engine and its networks
// are both under <data>/engines (BL-53), and only the way there has such letters.
std::string UciConnector::PathForEngine(const std::string& path, const QString& engineFolder)
{
	const QString text = QString::fromStdString(path);
#ifdef Q_OS_WIN
	if (!InCodePage(text)) {
		wchar_t shortPath[MAX_PATH] = {};
		const DWORD length = GetShortPathNameW(reinterpret_cast<LPCWSTR>(text.utf16()), shortPath, MAX_PATH);
		if (length > 0 && length < MAX_PATH && InCodePage(QString::fromWCharArray(shortPath)))
			return QString::fromWCharArray(shortPath).toLocal8Bit().toStdString();
		const QString relative = QDir::toNativeSeparators(QDir(engineFolder).relativeFilePath(QDir::fromNativeSeparators(text)));
		if (InCodePage(relative))
			return relative.toLocal8Bit().toStdString();
	}
#endif
	return text.toLocal8Bit().toStdString();
}

void UciConnector::SetNetwork(const std::string& path)
{
	if (!TakesNetworks())
		throw std::runtime_error("The chess engine doesn't play with a network file");
	SetOption(WeightsOption, PathForEngine(path, _uciEngine->workingDirectory()));
	SetOption(PolicyTemperatureOption, "1.0");
}

std::vector<PolicyMove> UciConnector::GetPolicyMoves(const StartPosMoveRequest& req)
{
	if (HasOption(MoveStatsOption) && GetOption(MoveStatsOption) != "true")
		SetOption(MoveStatsOption, "true");

	ProcessCommand({ PositionCommand(req), "" });

	// The first one waits for the network to load, as "isready" does for an engine's own.
	std::vector<std::string> info;
	const auto best = ParseBestMove(ProcessCommand({ "go nodes 1", BestMoveCommand, ReadyTimeoutMs, true }, &info));

	std::vector<PolicyMove> moves;
	for (const auto& line : info)
		if (const auto move = PolicyMove::FromInfoLine(line))
			moves.push_back(*move);
	std::stable_sort(moves.begin(), moves.end(),
		[](const PolicyMove& a, const PolicyMove& b) { return a.Percent() > b.Percent(); });
	if (moves.empty())
		moves.emplace_back(best.BestMove, 0);
	return moves;
}

std::string PickByPolicy(const std::vector<PolicyMove>& moves, double minPercent, std::mt19937& rng)
{
	if (moves.empty())
		throw std::invalid_argument("PickByPolicy: no moves");
	std::vector<double> weights;
	for (const auto& move : moves)
		weights.push_back(move.Percent() >= minPercent ? move.Percent() : 0);
	if (std::all_of(weights.begin(), weights.end(), [](double w) { return w <= 0; }))
		return std::max_element(moves.begin(), moves.end(),
			[](const PolicyMove& a, const PolicyMove& b) { return a.Percent() < b.Percent(); })->Move();
	std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
	return moves[pick(rng)].Move();
}

std::string PickWeakMove(const std::vector<EngineCandidate>& candidates, int temperatureCp,
	std::mt19937& rng)
{
	if (candidates.empty())
		throw std::invalid_argument("PickWeakMove: no candidate moves");

	auto isMate = [](int cp) { return std::abs(cp) > MateScoreCp / 2; };

	// Ordinary scores are used as they are, so even far ahead the picker still prefers the
	// moves that win fastest. Mate scores are replaced by "the best ordinary move plus a
	// margin" (or "the worst minus a margin" when being mated), so a mate is very likely but
	// not certain to be found; shorter mates rank slightly higher.
	static constexpr int MateMarginCp = 600, PerMoveCp = 10;
	int bestCp = INT_MIN, worstCp = INT_MAX;
	for (const auto& c : candidates) {
		if (isMate(c.ScoreCp))
			continue;
		bestCp = std::max(bestCp, c.ScoreCp);
		worstCp = std::min(worstCp, c.ScoreCp);
	}
	if (bestCp == INT_MIN)
		bestCp = worstCp = 0; // every candidate is a mate

	auto effective = [&](const EngineCandidate& c) {
		const int cp = c.ScoreCp;
		if (!isMate(cp))
			return cp + c.BonusCp;
		int moves = MateScoreCp - std::abs(cp);
		return cp > 0 ? bestCp + MateMarginCp - PerMoveCp * moves
		              : worstCp - MateMarginCp + PerMoveCp * moves;
	};

	int top = INT_MIN;
	for (const auto& c : candidates)
		top = std::max(top, effective(c));

	std::vector<double> weights;
	for (const auto& c : candidates)
		weights.push_back(std::exp(-double(top - effective(c)) / std::max(1, temperatureCp)));

	std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
	return candidates[pick(rng)].Move;
}
