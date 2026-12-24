#pragma once

#include <iosfwd>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "MovesGen.h"

// A stand-in UCI engine for the UI tests (BL-05 step 3, docs/UiTestSuitePlan.md §4): what the app
// asks of Stockfish (uci, isready, ucinewgame, setoption, position, go, quit), answered at once and
// the same way every time. Its moves:
//  - FAKEUCI_MOVES, a whole game in UCI ("e2e4 e7e5 g1f3 …"): asked at ply N, it plays the game's
//    move N when that is legal there (a promotion without its piece: a queen). A test writes the
//    line it expects; the robot plays its half.
//  - otherwise the first legal move in a fixed order (by the UCI text); a scripted move it can't
//    play is said on stderr.
// FAKEUCI_DELAY_MS: it "thinks" that long before it answers (a test can leave while it thinks).
// Its one line's score (BL-19 step 6, the analysis) is "mate 1" when its move mates, else the material
// after its move from the side to move's view (pawn 100, knight and bishop 300, rook 500, queen 900):
// an analysis sees a piece taken or left to be taken, and a mate, the same way every time.
// Chess960 (LI-01A) as Stockfish plays it: "setoption name UCI_Chess960 value true", then "position fen"
// of a Chess960 start and its moves; castling is the king onto its own rook.
// Other engines than Stockfish (BL-06): options left out (Lc0 has no UCI_Elo), another UCI_Elo range, a
// banner before "id name" (as Lc0 prints), and a log of every line it was sent.
class FakeEngine
{
public:
	FakeEngine(std::vector<std::string> script, int delayMs);

	// Options it doesn't have: not listed for "uci", and setting them does nothing ("UCI_Elo", "MultiPV", …).
	void LeaveOut(std::set<std::string> options) { _leftOut = std::move(options); }
	void SetEloRange(int min, int max) { _eloMin = min; _eloMax = max; }
	void SetBanner(bool on) { _banner = on; } // lines before "id name", as Lc0's logo
	// A broken engine, for the engine check's tests (BL-06): "nouciok" never ends its answer to "uci";
	// "illegal" answers every "go" with e2e5.
	void SetBreak(const std::string& how) { _break = how; }
	void SetName(const std::string& name) { if (!name.empty()) _name = name; } // its "id name"
	void SetAuthor(const std::string& author) { if (!author.empty()) _author = author; } // its "id author"
	// Its "info" lines as Lc0 prints them (BL-06): "score" before "multipv", more fields between, and no
	// "multipv" at all with MultiPV 1. Else Stockfish's order: "multipv N score … pv …".
	void SetLc0Info(bool on) { _lc0Info = on; }

	// Plays with network files as Lc0 (BL-54): WeightsFile, VerboseMoveStats and PolicyTemperature. With
	// VerboseMoveStats a search says each move's policy: its own move 90 %, the others 0.5 % each, castling as the
	// king onto its rook. A WeightsFile that isn't there, or that begins with "broken": "error …" for each
	// position and go, and never a bestmove.
	void SetTakesNetworks(bool on) { _takesNetworks = on; }

	// Reads commands until "quit" or the end of the input; `log` (when given) gets each line as it comes.
	void Run(std::istream& in, std::ostream& out, std::ostream* log = nullptr);

	// The position (for the tests of the engine itself, and the "position" command)
	void SetStartPosition(const Chess::StartPosition& start = Chess::StartPosition());
	bool SetFen(const std::string& fen);   // false: not a FEN it understands
	void SetChess960(bool on) { _chess960 = on; } // UCI_Chess960: a start FEN is then a Chess960 game's
	bool Play(const std::string& uciMove); // false: not legal here (the position is unchanged)
	std::vector<std::string> LegalMoves() const; // in UCI, sorted
	std::string ChooseMove() const;              // "" when there is none (mate, stalemate)
	std::string ScoreOf(const std::string& uciMove) const; // the UCI score of a legal move here: "cp 100", "mate 1"
	int Material() const;                        // the material balance, the side to move's view
	bool IsLegal(const std::string& uciMove) const;
	int Ply() const { return _ply; }

private:
	void OnPosition(const std::string& args);
	void OnGo(std::ostream& out);
	bool CastlingAllowed(const Chess::Move& move) const;
	std::string ToUci(const Chess::Move& move) const;

	std::vector<std::string> _script;
	int _delayMs;
	Chess::GameState _state;
	Chess::PieceColors _side = Chess::PieceColors::Light;
	int _ply = 0;
	std::string _castling = "KQkq"; // from the FEN: what may still castle
	bool _chess960 = false;
	std::set<std::string> _leftOut;
	int _eloMin = 1320, _eloMax = 3190;
	bool _banner = false;
	std::string _break;
	std::string _name = "FakeUci (Chess++ tests)";
	std::string _author = "Chess++";
	int _multiPv = 1; // the MultiPV set: the lines after the first are the other legal moves, far worse
	bool _lc0Info = false;
	bool _takesNetworks = false;
	bool _moveStats = false;
	std::string _networkError; // why the network set can't be used

	std::string InfoLine(int rank, const std::string& score, const std::string& move) const;

	bool Has(const std::string& option) const { return _leftOut.count(option) == 0; }
	void OnUci(std::ostream& out) const;
	std::string PolicyLine(const std::string& move, const std::string& percent) const;
	static std::string NetworkError(const std::string& path);
};
