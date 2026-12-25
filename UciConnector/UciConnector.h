#pragma once
#include <string>
#include <memory>
#include <atomic>
#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

class QProcess;
class QString;

constexpr int DefaultReadTimeoutMs = 10000;

struct Command
{
	std::string Request;
	std::string Response;
	int TimeoutMs = DefaultReadTimeoutMs; // the longest wait for one line of the answer
	bool IsSearch = false;                // an "error …" line of the engine ends it: EngineError
};

// What the engine itself said was wrong ("error The file is truncated.": Lc0 with a broken network, which
// then never answers with a bestmove; BL-54).
class EngineError : public std::runtime_error
{
public:
	using std::runtime_error::runtime_error;
};

// One "option name … type …" line of the engine's answer to "uci": its type and, as given, its default and range.
class UciOption
{
	std::string _type;    // "check", "spin", "combo", "button", "string"
	std::string _default; // may be empty
	int _min = 0, _max = 0;
	bool _hasRange = false;

public:
	UciOption() = default;
	// `rest`: what follows "type " ("spin default 1320 min 1320 max 3190").
	explicit UciOption(const std::string& rest);

	const std::string& Type() const { return _type; }
	const std::string& Default() const { return _default; }
	bool HasRange() const { return _hasRange; } // a spin with both min and max
	int Min() const { return _min; }
	int Max() const { return _max; }
};

struct StartPosMoveRequest
{
	std::string Fen;                 // empty → "position startpos"
	std::vector<std::string> Moves;  // moves appended after the position token
};

struct EngineMoveResponse
{
	std::string BestMove;
	std::string Ponder;
};

// One line of a MultiPV search: a root move and its score from the side to move's view.
struct EngineCandidate
{
	std::string Move;
	int ScoreCp = 0; // mate in N is reported as ±(MateScoreCp - N)
	int BonusCp = 0; // PickWeakMove: how much the player likes this kind of move (BL-54); no part of the score
};

constexpr int MateScoreCp = 100000;

// One "info" line of a search, read for its MultiPV rank, score and first move whatever the order of its
// fields (BL-06): Stockfish says "info depth 10 seldepth 12 multipv 2 score cp 30 … pv d2d4 …", Lc0 says
// "info depth 3 … score cp 26 … tbhits 0 multipv 2 pv d2d4 …", and leaves "multipv" out with MultiPV 1
// (rank 1 then). A line is a result only with a score and a pv, and not a bound (lowerbound / upperbound:
// an aspiration window's, not a final score); "info string …" never is.
class UciInfoLine
{
	bool _isResult = false;
	int _rank = 1;
	int _scoreCp = 0;
	std::string _move;

public:
	explicit UciInfoLine(const std::string& line);

	bool IsResult() const { return _isResult; }
	int Rank() const { return _rank; }
	int ScoreCp() const { return _scoreCp; } // mate in N: ±(MateScoreCp - N), as EngineCandidate
	const std::string& Move() const { return _move; }
};

// A legal move and how likely the engine's network takes it (its policy), before any search (BL-54): Lc0's
// "info string e2e4  (322 ) N:       0 (+ 0) (P: 66.09%) …" with VerboseMoveStats. A castling is written there as
// the king onto its own rook ("e1h1"), in standard chess too.
class PolicyMove
{
	std::string _move;
	double _percent = 0;

public:
	PolicyMove(std::string move, double percent) : _move(std::move(move)), _percent(percent) {}
	static std::optional<PolicyMove> FromInfoLine(const std::string& line); // none: another line

	const std::string& Move() const { return _move; }
	double Percent() const { return _percent; } // 0-100; 0 when the engine didn't say
};

// Picks one of the moves at random, each as often as its policy says, among those with minPercent or more;
// the likeliest one when none has as much.
std::string PickByPolicy(const std::vector<PolicyMove>& moves, double minPercent, std::mt19937& rng);

// Picks one of the candidates at random, weighting each by exp(-loss / temperatureCp), where
// loss is how many centipawns it is worse than the best one. A forced mate counts as only a
// fixed margin better than the best ordinary move, so a weak player can still miss it.
// A move's BonusCp is added to an ordinary score only: it never competes with a mate, given or suffered.
std::string PickWeakMove(const std::vector<EngineCandidate>& candidates, int temperatureCp,
                         std::mt19937& rng);

class UciConnector
{
	bool _initOk = false;
	std::atomic<bool> _killed{ false }; // Kill() ran: the process is gone even if QProcess hasn't noticed
	std::unique_ptr<QProcess> _uciEngine;
	std::map<std::string, std::string> _opt;     // "id", then each option: its type line until it is set, then its value
	std::map<std::string, UciOption> _options;   // each option as the engine described it
	std::string _author;                         // "id author", may be empty
	std::string _requestedPath; // the engine to run; empty: EngineCandidates()
	std::string _enginePath;    // the one running
	std::deque<std::string> _traffic; // last lines sent (">>") and received ("<<"), for DebugState()

	// The engine process's own Win32 handle (PROCESS_TERMINATE), so Kill() can stop it from
	// another thread without touching QProcess, which belongs to the engine thread.
	struct ProcessHandleDeleter { void operator()(void* handle) const; };
	std::mutex _processMutex; // guards _processHandle
	std::unique_ptr<void, ProcessHandleDeleter> _processHandle; // owns CloseHandle
	void OpenProcessHandle();  // after a successful start (engine thread)
	void CloseProcessHandle(); // takes the lock; the handle is closed inside `operator()`

	void Trace(const std::string& line);
	static std::mutex _ownEngineMutex; // guards _ownEngine
	static std::string _ownEngine;
	static bool InCodePage(const QString& text);
	void NameOwnNetwork(); // Lc0's, in a folder whose letters it can't read
	static std::string PathForEngine(const std::string& path, const QString& engineFolder);

protected:
	// Lines received before the expected response are appended to 'lines' when it is given.
	std::string ProcessCommand(const Command& comm, std::vector<std::string>* lines = nullptr);

public:
	// enginePath: the engine's executable (BL-06); empty: the first of EngineCandidates() that starts.
	explicit UciConnector(std::string enginePath = {});
	// stockfish.exe paths Init() tries, in order (empty: no engine installed).
	static std::vector<std::string> EngineCandidates();
	// The app's own engine (BL-53: the Stockfish it downloaded), the first candidate while its file is there; "" none.
	// From any thread; an engine already running stays.
	static void SetOwnEngine(const std::string& path);
	// Starts the engine in its own folder (an engine may read its network or NNUE file from there) and reads
	// its options. Also the restart after it exited.
	void Init();
	const std::string& EnginePath() const { return _enginePath; }
	std::string Name() const;                             // "id name" ("Stockfish 17.1"), empty before Init()
	const std::string& Author() const { return _author; } // "id author"
	bool IsInitialized();
	// False once the engine process has exited or Kill() ran; Init() starts a fresh one.
	bool IsRunning() const;
	bool CheckReady();
	bool NewGame();
	std::string GetOption(const std::string& op);
	void SetOption(const std::string& op, const std::string& value);
	std::vector<std::string> GetOptions();
	bool HasOption(const std::string& op) const { return _options.count(op) > 0; }
	const UciOption* Option(const std::string& op) const; // null when the engine has no such option
	// UCI_LimitStrength and UCI_Elo: the levels' Elo can be asked of it (Lc0 has neither).
	bool HasStrengthLimit() const;
	bool PlaysChess960() const; // UCI_Chess960
	// The engine's own move after moveTime; MultiPV goes back to 1 first when GetCandidateMoves() raised it.
	EngineMoveResponse GetEngineMove(const StartPosMoveRequest& req,
	                                 std::chrono::milliseconds moveTime);
	// Target Elo strength, clamped to the engine's UCI_Elo range (1320-3190 when it gives none).
	// Throws for an engine without a strength limit.
	void SetDifficulty(int elo);
	// Chess960 (LI-01A): UCI_Chess960, so the engine reads castling as the king onto its own rook. Only sent
	// when it changes something; throws for an engine without the option when `on`.
	void SetChess960(bool on);

	// The engine's 'count' best moves after a full-strength search to 'depth', best first.
	// maxTime > 0 also stops the search then ("go depth N movetime T"): an engine whose depth is slow,
	// like Lc0's, still answers in time; Stockfish reaches the depth first.
	// For a finished game it returns the single "(none)" move, like GetEngineMove().
	std::vector<EngineCandidate> GetCandidateMoves(const StartPosMoveRequest& req, int count, int depth,
	                                               std::chrono::milliseconds maxTime = {});
	// The engine plays from a network file and says what the network makes of each move (Lc0; BL-54):
	// WeightsFile, VerboseMoveStats and PolicyTemperature.
	bool TakesNetworks() const;
	// The network file it plays with from now on, its policy as the network gives it (PolicyTemperature 1: Lc0's
	// own 1.359 flattens it). It loads with the next search, and a broken file is an EngineError only then.
	// Throws for an engine that doesn't take networks.
	void SetNetwork(const std::string& path);
	// The network's own choice, without a search ("go nodes 1"): every legal move, the likeliest first. An engine
	// that doesn't tell: its best move alone, at 0 %.
	std::vector<PolicyMove> GetPolicyMoves(const StartPosMoveRequest& req);
	void Kill();

	// Multi-line, human-readable engine state for bug reports: executable, process state /
	// exit code, stderr and the recent command traffic. Works in Release builds.
	std::string DebugState();
	~UciConnector();
};

typedef std::shared_ptr<UciConnector> UciConnectorAPtr;
