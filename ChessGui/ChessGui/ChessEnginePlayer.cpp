#include "stdafx.h"
#include "ChessEnginePlayer.h"
#include "ChessException.h"

using namespace Chess;

ChessEnginePlayer::ChessEnginePlayer(EngineLevel level, PositionMode mode, bool startNow, const StartPosition& start,
                                     const std::string& enginePath)
	: _level(level), _mode(mode), _start(start)
{
	_connector = std::make_shared<UciConnector>(enginePath);
	if (startNow)
		StartEngine();
}

void ChessEnginePlayer::StartEngine()
{
	if (_cancelled && _cancelled())
		throw std::logic_error("engine request cancelled");
	_connector->Init();
	if (_cancelled && _cancelled()) // killed during the handshake: don't go on with its options
		throw std::logic_error("engine request cancelled");
	if (_start.IsChess960())
		_connector->SetChess960(true);
	// The level as this engine can play it (BL-06): one without UCI_Elo (Lc0) gets the picker, or its full
	// strength at the top level.
	_level = EngineLevel(_level.Level(), _connector->HasStrengthLimit());
	if (_level.UsesEngineElo())
		_connector->SetDifficulty(_level.Elo());
}

// The level's own time, shortened by the robot's clock (0: no cap).
static std::chrono::milliseconds Capped(std::chrono::milliseconds own, std::chrono::milliseconds clockCap)
{
	return clockCap.count() > 0 ? std::min(own, clockCap) : own;
}

// A pawn that reached the last rank but has no piece chosen yet. Sent to the engine
// as "e7e8" it is an illegal move, which makes Stockfish 18+ exit.
static bool IsUnresolvedPromotion(const HistoryMove& m)
{
	auto to = static_cast<int>(m.To.Position);
	return m.From.Piece.Type == PAWN && (to < 8 || to >= 56) && m.PromotedTo.IsEmpty();
}

// A game with the first `count` moves of `history`, played from its start position.
static GameAptr Replay(const MovesHistory& history, size_t count, const StartPosition& start)
{
	auto game = std::make_shared<Game>();
	game->Restart(true, start);
	for (size_t i = 0; i < count && i < history.size(); ++i)
		game->DoMove(history[i].ToMove());
	return game;
}

StartPosMoveRequest ChessEnginePlayer::MakeRequest(const MovesHistory& history, size_t plies, PositionMode mode,
                                                   const StartPosition& start)
{
	const int n = static_cast<int>(std::min(plies, history.size()));
	StartPosMoveRequest req;
	if (start.IsChess960())
	{
		req.Fen = start.Fen();
		for (int i = 0; i < n; ++i)
			req.Moves.push_back(history[i].ToUciString());
	}
	else if (mode == PositionMode::PureFen)
	{
		req.Fen = Replay(history, n, start)->MakeFen();
	}
	else if (mode == PositionMode::FenWindow && n > FenWindowSize)
	{
		int snapshotAt = (n / FenWindowSize) * FenWindowSize;

		req.Fen = Replay(history, snapshotAt, start)->MakeFen();

		for (int i = snapshotAt; i < n; ++i)
			req.Moves.push_back(history[i].ToUciString());
	}
	else
	{
		for (int i = 0; i < n; ++i)
			req.Moves.push_back(history[i].ToUciString());
	}
	return req;
}

std::string ChessEnginePlayer::FindMove(const MovesHistory& history, std::chrono::milliseconds maxMoveTime)
{
	int n = static_cast<int>(history.size());

	if (n > 0 && IsUnresolvedPromotion(history.back()))
		throw std::logic_error("Pawn promotion piece has not been chosen yet");

	// The engine process may have died on an earlier request; start a fresh one
	// instead of failing every following move with an empty response.
	if (!_connector->IsRunning())
		StartEngine();
	if (_cancelled && _cancelled())
		throw std::logic_error("engine request cancelled");

	const StartPosMoveRequest req = MakeRequest(history, history.size(), _mode, _start);

	const auto thinkTime = Capped(_level.ThinkTime(), maxMoveTime);
	// The picker needs the engine's best moves (MultiPV); without it the engine plays its own best for the time.
	if (!_level.UsesPicker() || !_connector->HasOption("MultiPV"))
		return _connector->GetEngineMove(req, thinkTime).BestMove;

	auto candidates = _connector->GetCandidateMoves(req, _level.CandidateCount(), _level.SearchDepth(), thinkTime);
	return PickWeakMove(candidates, _level.TemperatureCp(), _rng);
}

std::string ChessEnginePlayer::Describe() const
{
	static const char* modeNames[] = { "StartPos", "PureFen", "FenWindow" };
	const std::string name = _connector->Name();
	std::string out = "engine: " + (name.empty() ? std::string("(not started)") : name)
		+ " (" + (_connector->EnginePath().empty() ? std::string("-") : _connector->EnginePath()) + ")"
		+ ", mode: " + modeNames[static_cast<int>(_mode)]
		+ (_start.IsChess960() ? ", Chess960 #" + std::to_string(_start.Number()) : std::string())
		+ ", level " + std::to_string(_level.Level());
	if (!_level.EngineHasElo())
		out += " (the engine has no UCI_Elo)";
	if (_level.UsesEngineElo())
		out += ", UCI_Elo " + std::to_string(_level.Elo())
			+ ", movetime " + std::to_string(_level.MoveTime().count()) + " ms";
	else if (_level.UsesPicker())
		out += std::string(", weak picker") + (_connector->HasOption("MultiPV") ? "" : " (no MultiPV: its best move)")
			+ ": " + std::to_string(_level.CandidateCount()) + " candidates"
			+ ", depth " + std::to_string(_level.SearchDepth())
			+ " or " + std::to_string(_level.SearchCap().count()) + " ms"
			+ ", temperature " + std::to_string(_level.TemperatureCp()) + " cp";
	else
		out += ", full strength, movetime " + std::to_string(_level.MoveTime().count()) + " ms";
	return out;
}

void ChessEnginePlayer::KillEngine()
{
	_connector->Kill(); // thread-safe: terminates the process, never touches QProcess
}

std::string ChessEnginePlayer::DebugDump(const MovesHistory& history)
{
	auto game = Replay(history, history.size(), _start);

	std::string out = Describe() + "\n";
	out += std::string("side to move: ") + (game->IsWhiteMove() ? "white" : "black")
		+ ", plies played: " + std::to_string(history.size()) + "\n";
	out += "fen: " + game->MakeFen() + "\n";

	out += "moves:";
	for (const auto& m : history)
		out += " " + m.ToUciString();
	out += "\n";

	out += "board (white at the bottom, '.' = empty):\n";
	for (int rank = 7; rank >= 0; --rank) {
		out += "  " + std::to_string(rank + 1) + " ";
		for (int file = 0; file < 8; ++file) {
			auto piece = game->GetPieceAt(rank * 8 + file);
			out += piece.IsEmpty() ? "." : piece.ToString();
			out += " ";
		}
		out += "\n";
	}
	out += "    a b c d e f g h\n";

	return out + _connector->DebugState();
}
