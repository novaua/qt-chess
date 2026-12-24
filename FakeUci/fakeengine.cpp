#include "stdafx.h"

#include "fakeengine.h"

#include "Board.h"
#include "BoardPositionsCache.h"
#include "Check.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

using namespace Chess;

namespace
{
	int SquareOf(const std::string& text, size_t at) // "e2" at `at` → 12, or -1
	{
		if (text.size() < at + 2)
			return -1;
		const int file = text[at] - 'a', rank = text[at + 1] - '1';
		return (0 <= file && file < 8 && 0 <= rank && rank < 8) ? rank * 8 + file : -1;
	}

	std::string SquareName(int square)
	{
		return { char('a' + square % 8), char('1' + square / 8) };
	}

	PieceTypes PieceOf(char c) // FEN / UCI letter, either case
	{
		switch (std::tolower(static_cast<unsigned char>(c))) {
		case 'p': return PAWN;
		case 'n': return KNIGHT;
		case 'b': return BISHOP;
		case 'r': return ROOK;
		case 'q': return QUEEN;
		case 'k': return KING;
		default:  return EMPTY;
		}
	}

	std::vector<std::string> Words(const std::string& line)
	{
		std::istringstream in(line);
		std::vector<std::string> words;
		for (std::string w; in >> w;)
			words.push_back(w);
		return words;
	}
}

FakeEngine::FakeEngine(std::vector<std::string> script, int delayMs)
	: _script(std::move(script)), _delayMs(delayMs)
{
	SetStartPosition();
}

void FakeEngine::SetStartPosition(const StartPosition& start)
{
	auto board = std::make_shared<Board>();
	board->Initialize(start);
	_state = { board, std::make_shared<MovesHistory>(), std::make_shared<BoardPositionsCache>(), start };
	_side = PieceColors::Light;
	_ply = 0;
	_castling = "KQkq";
}

// Placement, side to move, castling, (en passant, half-move clock: not used), full-move number.
bool FakeEngine::SetFen(const std::string& fen)
{
	const auto fields = Words(fen);
	if (fields.size() < 2)
		return false;
	auto board = std::make_shared<Board>();
	board->Initialize();
	for (int square = 0; square < 64; ++square)
		board->Place(BoardPosition(square), Piece{ EMPTY, PieceColors::Empty });
	int rank = 7, file = 0;
	for (char c : fields[0]) {
		if (c == '/') { --rank; file = 0; }
		else if (std::isdigit(static_cast<unsigned char>(c))) file += c - '0';
		else {
			if (rank < 0 || file > 7 || PieceOf(c) == EMPTY)
				return false;
			const auto color = std::isupper(static_cast<unsigned char>(c)) ? PieceColors::Light : PieceColors::Dark;
			board->Place(BoardPosition(rank * 8 + file), Piece{ PieceOf(c), color });
			++file;
		}
	}
	_state = { board, std::make_shared<MovesHistory>(), std::make_shared<BoardPositionsCache>() };
	_side = fields[1] == "b" ? PieceColors::Dark : PieceColors::Light;
	_castling = fields.size() > 2 ? fields[2] : "-";

	// MoveGeneration makes castling and en passant only after a first move (an empty history is the
	// start position), and finds en passant in the last one: the other side's double step when the
	// FEN names its square, else an empty move (it moves no king or rook, so castling stays possible;
	// the FEN's castling field decides that, CastlingAllowed).
	const PieceColors other = OppositeSideOf(_side);
	const int ep = fields.size() > 3 ? SquareOf(fields[3], 0) : -1;
	HistoryMove last{};
	if (ep >= 0) {
		const int step = other == PieceColors::Light ? 8 : -8;
		last.From = { BoardPosition(ep - step), Piece{ PAWN, other } };
		last.To = { BoardPosition(ep + step), Piece{ EMPTY, PieceColors::Empty } };
	} else {
		last.From = { a1, Piece{ EMPTY, PieceColors::Empty } };
		last.To = { a1, Piece{ EMPTY, PieceColors::Empty } };
	}
	_state.History->push_back(last);
	const int fullMove = fields.size() > 5 ? std::max(1, std::atoi(fields[5].c_str())) : 1;
	_ply = 2 * (fullMove - 1) + (_side == PieceColors::Dark ? 1 : 0);
	return true;
}

// The move as Game::DoMove plays it, without the game's events: the rook of a castling or the pawn
// taken en passant, then the move itself, into the history (castling and en passant read it).
bool FakeEngine::Play(const std::string& uciMove)
{
	if (!IsLegal(uciMove))
		return false;
	Move move{ BoardPosition(SquareOf(uciMove, 0)), BoardPosition(SquareOf(uciMove, 2)), false,
	           Piece{ EMPTY, PieceColors::Empty }, false };
	if (uciMove.size() > 4)
		move.PromotedTo = Piece{ PieceOf(uciMove[4]), _side };
	MoveGeneration::Validate(_state, move, _side);
	_state.History->push_back(MoveGeneration::Play(_state, move));
	_side = OppositeSideOf(_side);
	++_ply;
	return true;
}

std::vector<std::string> FakeEngine::LegalMoves() const
{
	std::vector<std::string> moves;
	for (int square = 0; square < 64; ++square) {
		if (_state.Board->At(square).Color != _side)
			continue;
		auto generated = MoveGeneration::GenerateMoves(_state, BoardPosition(square), _side);
		MoveGeneration::ExcludeCheckMoves(_state, generated, _side);
		for (const auto& move : generated)
			if (CastlingAllowed(move))
				moves.push_back(ToUci(move));
	}
	std::sort(moves.begin(), moves.end());
	moves.erase(std::unique(moves.begin(), moves.end()), moves.end());
	return moves;
}

// A FEN's castling field says what may still castle; the history (empty after a FEN) can't. A Chess960
// game is always played from its start (the app sends it so): its history knows.
bool FakeEngine::CastlingAllowed(const Move& move) const
{
	if (_state.Start.IsChess960())
		return true;
	const Piece piece = _state.Board->At(move.From);
	if (piece.Type != KING || std::abs(int(move.To) % 8 - int(move.From) % 8) != 2)
		return true;
	const bool kingSide = int(move.To) % 8 == 6;
	const char right = piece.Color == PieceColors::Light ? (kingSide ? 'K' : 'Q') : (kingSide ? 'k' : 'q');
	return _castling.find(right) != std::string::npos;
}

// A pawn to the last rank names its piece (a queen unless the move says otherwise), as the app's own
// moves do: without one it would be a promotion still waiting for its choice.
std::string FakeEngine::ToUci(const Move& move) const
{
	std::string text = SquareName(move.From) + SquareName(move.To);
	const int toRank = int(move.To) / 8;
	if (_state.Board->At(move.From).Type == PAWN && (toRank == 0 || toRank == 7)) {
		static const char letters[] = { ' ', 'n', 'b', 'r', 'q', 'k', 'p' };
		const PieceTypes promoted = move.PromotedTo.IsEmpty() ? QUEEN : move.PromotedTo.Type;
		text += letters[promoted];
	}
	return text;
}

// A legal from-to; a promotion to any piece (LegalMoves lists the queen only).
bool FakeEngine::IsLegal(const std::string& uciMove) const
{
	if (uciMove.size() < 4 || uciMove.size() > 5)
		return false;
	const auto legal = LegalMoves();
	return std::any_of(legal.begin(), legal.end(), [&](const std::string& m) {
		return m.compare(0, 4, uciMove, 0, 4) == 0 && (uciMove.size() == 4) == (m.size() == 4)
			&& (uciMove.size() == 4 || PieceOf(uciMove[4]) != EMPTY);
	});
}

std::string FakeEngine::ChooseMove() const
{
	if (_ply < int(_script.size())) {
		std::string scripted = _script[_ply];
		// A promotion written without its piece ("e7e8"): a queen, as Stockfish would choose.
		if (scripted.size() == 4 && !IsLegal(scripted) && IsLegal(scripted + 'q'))
			scripted += 'q';
		if (IsLegal(scripted))
			return scripted;
		// The player left the script, or the script is wrong: said, so a test that fails later shows why.
		std::cerr << "FakeUci: the script's move " << _script[_ply] << " at ply " << _ply
		          << " isn't legal there: the first legal move instead" << std::endl;
	}
	const auto legal = LegalMoves();
	return legal.empty() ? std::string() : legal.front();
}

int FakeEngine::Material() const
{
	static const int values[] = { 0, 300, 300, 500, 900, 0, 100 }; // by PieceTypes: EMPTY, KNIGHT … PAWN
	int balance = 0;
	for (int square = 0; square < 64; ++square) {
		const Piece piece = _state.Board->At(square);
		if (piece.Color == PieceColors::Empty)
			continue;
		const int value = values[piece.Type];
		balance += piece.Color == _side ? value : -value;
	}
	return balance;
}

std::string FakeEngine::ScoreOf(const std::string& uciMove) const
{
	FakeEngine after(*this); // its own board: Play changes it
	after._state = { std::make_shared<Board>(*_state.Board), std::make_shared<MovesHistory>(*_state.History),
	                 std::make_shared<BoardPositionsCache>(), _state.Start };
	if (!after.Play(uciMove))
		return "cp 0";
	if (after.LegalMoves().empty())
		return GameChecks(after._state).IsInCheck(after._side) ? "mate 1" : "cp 0";
	return "cp " + std::to_string(-after.Material()); // the other side moves there
}

void FakeEngine::OnPosition(const std::string& args)
{
	// "startpos [moves …]" or "fen <6 fields> [moves …]"
	const auto words = Words(args);
	size_t next = 0;
	if (!words.empty() && words[0] == "startpos") {
		SetStartPosition(_chess960 ? StartPosition::Chess960(StartPosition::StandardNumber) : StartPosition());
		next = 1;
	} else if (!words.empty() && words[0] == "fen") {
		std::string fen;
		for (next = 1; next < words.size() && words[next] != "moves"; ++next)
			fen += (fen.empty() ? "" : " ") + words[next];
		const auto start960 = _chess960 ? StartPosition::FromFen(fen) : std::nullopt;
		if (start960)
			SetStartPosition(*start960);
		else if (!SetFen(fen))
			SetStartPosition();
	}
	if (next < words.size() && words[next] == "moves")
		for (++next; next < words.size(); ++next)
			if (!Play(words[next]))
				break; // as Stockfish: the rest of an illegal list is ignored
}

void FakeEngine::OnGo(std::ostream& out)
{
	if (_delayMs > 0)
		std::this_thread::sleep_for(std::chrono::milliseconds(_delayMs));
	if (!_networkError.empty()) {
		out << _networkError << std::endl;
		return;
	}
	const std::string move = ChooseMove();
	if (move.empty()) {
		out << "bestmove (none)" << std::endl;
		return;
	}
	if (_break == "illegal") {
		out << "bestmove e2e5" << std::endl;
		return;
	}
	// One candidate, as GetCandidateMoves (MultiPV) reads it (also for MultiPV > 1: the robot's weak
	// levels pick among the candidates at random, and the UI tests need its one move).
	out << InfoLine(1, ScoreOf(move), move) << std::endl;
	// MultiPV > 1 (BL-06: the engine check asks for 3 lines): the other legal moves, 200 pawns worse than
	// any score the first line can have, so the weak levels' picker still plays the first one.
	int rank = 2;
	for (const auto& other : LegalMoves()) {
		if (rank > _multiPv)
			break;
		if (other != move)
			out << InfoLine(rank++, "cp -20000", other) << std::endl;
	}
	if (_moveStats) { // the likeliest last, as Lc0
		for (const auto& other : LegalMoves())
			if (other != move)
				out << PolicyLine(other, " 0.50") << "\n";
		out << PolicyLine(move, "90.00") << "\n"
		       "info string node  (  20) N:       1 (+ 0) (P:  0.00%) (WL:  0.04324) (D: 0.037) (V:  0.0456)\n";
	}
	out << "bestmove " << move << std::endl;
}

// "info string e1h1  (103 ) N:       0 (+ 0) (P: 19.04%) (WL:  -.-----) …" (a real v0.32.1 line, cut short)
std::string FakeEngine::PolicyLine(const std::string& move, const std::string& percent) const
{
	std::string shown = move;
	if (_state.Board->At(SquareOf(move, 0)).Type == KING && std::abs(move[2] - move[0]) == 2)
		shown[2] = move[2] == 'g' ? 'h' : 'a';
	return "info string " + shown + "  (322 ) N:       0 (+ 0) (P: " + percent + "%) (WL:  -.-----) (V:  -.----)";
}

std::string FakeEngine::NetworkError(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return "error Cannot read weights from " + path;
	std::string word;
	file >> word;
	return word == "broken" ? "error The file is truncated." : "";
}

// Stockfish: "info depth 1 multipv 2 score cp -20000 pv a2a3"; Lc0 (a real v0.32.1 line):
// "info depth 3 seldepth 8 time 312 nodes 45 score cp 26 nps 159 tbhits 0 multipv 2 pv d2d4 g8f6".
std::string FakeEngine::InfoLine(int rank, const std::string& score, const std::string& move) const
{
	if (!_lc0Info)
		return "info depth 1 multipv " + std::to_string(rank) + " score " + score + " pv " + move;
	std::string line = "info depth 1 seldepth 1 time 1 nodes 1 score " + score + " nps 1000 tbhits 0";
	if (_multiPv > 1)
		line += " multipv " + std::to_string(rank);
	return line + " pv " + move;
}

void FakeEngine::OnUci(std::ostream& out) const
{
	if (_banner)
		out << "       _\n|   _ | |\n|_ |_ |_| FakeUci\nSearch algorithm: classic\n";
	out << "id name " << _name << "\n"
	       "id author " << _author << "\n";
	if (Has("UCI_LimitStrength"))
		out << "option name UCI_LimitStrength type check default false\n";
	if (Has("UCI_Elo"))
		out << "option name UCI_Elo type spin default " << _eloMin << " min " << _eloMin << " max " << _eloMax << "\n";
	if (Has("MultiPV"))
		out << "option name MultiPV type spin default 1 min 1 max 500\n";
	if (Has("UCI_Chess960"))
		out << "option name UCI_Chess960 type check default false\n";
	if (_takesNetworks)
		out << "option name WeightsFile type string default <autodiscover>\n"
		       "option name VerboseMoveStats type check default false\n"
		       "option name PolicyTemperature type string default 1.359000\n";
	if (_break == "nouciok") {
		out << std::flush;
		return;
	}
	out << "uciok" << std::endl;
}

void FakeEngine::Run(std::istream& in, std::ostream& out, std::ostream* log)
{
	for (std::string line; std::getline(in, line);) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (log)
			*log << line << std::endl;
		const std::string command = line.substr(0, line.find(' '));
		const std::string args = line.size() > command.size() ? line.substr(command.size() + 1) : "";
		if (command == "uci") {
			OnUci(out);
		} else if (command == "isready") {
			out << "readyok" << std::endl;
		} else if (command == "ucinewgame") {
			SetStartPosition();
		} else if (command == "position") {
			OnPosition(args);
			if (!_networkError.empty())
				out << _networkError << std::endl; // here already, as Lc0
		} else if (command == "go") {
			OnGo(out);
		} else if (command == "moves") { // not UCI: the legal moves here, for looking into a test
			for (const auto& move : LegalMoves())
				out << move << ' ';
			out << "(ply " << _ply << ')' << std::endl;
		} else if (command == "setoption") {
			// "name UCI_Chess960 value true"; the other options change nothing here
			const auto words = Words(args);
			if (words.size() >= 4 && words[1] == "UCI_Chess960" && words[2] == "value" && Has("UCI_Chess960"))
				_chess960 = words[3] == "true";
			if (words.size() >= 4 && words[1] == "MultiPV" && words[2] == "value" && Has("MultiPV"))
				_multiPv = std::max(1, std::atoi(words[3].c_str()));
			const std::string weights = "name WeightsFile value ";
			if (_takesNetworks && args.rfind(weights, 0) == 0) // the path may have spaces
				_networkError = NetworkError(args.substr(weights.size()));
			if (_takesNetworks && args == "name VerboseMoveStats value true")
				_moveStats = true;
		} else if (command == "quit") {
			return;
		}
		// stop, debug, …: nothing to do
	}
}
