#pragma once
#include <functional>
#include "Game.h"
#include "UciConnector.h"
#include "EngineLevel.h"
#include "PlayStyle.h"

namespace Chess {

	enum class PositionMode { StartPos, PureFen, FenWindow };
	constexpr int FenWindowSize = 8;

	// Asks the engine for a move. It never touches the app's Game: it gets a copy of the
	// move list and returns the move, which the caller plays on its own thread (BL-09).
	class ChessEnginePlayer
	{
		UciConnectorAPtr _connector;
		PlayStyle _style;   // as asked
		PlayStyle _playing; // as this engine can play it (PlayStyle::For), known once it has started
		PositionMode _mode;
		StartPosition _start; // the game's set-up: a Chess960 one sets UCI_Chess960 (LI-01A)
		std::mt19937 _rng{ std::random_device{}() };
		std::function<bool()> _cancelled; // set by the worker: true when the request is abandoned

		void StartEngine();
		std::string FindPolicyMove(const StartPosMoveRequest& req, const MovesHistory& history);

	public:
		// startNow false: the engine starts with the first FindMove(), after SetCancelCheck(), so that
		// KillEngine() and the cancel check can end its start too (BL-16 review: the start in the
		// constructor couldn't be stopped). enginePath: the engine's exe (BL-06); empty: the bundled one
		// (UciConnector::EngineCandidates()).
		ChessEnginePlayer(const PlayStyle& style = EngineLevel{3}.Style(),
		                  PositionMode mode = PositionMode::FenWindow, bool startNow = true,
		                  const StartPosition& start = StartPosition(), const std::string& enginePath = {});

		// The engine's move in UCI notation (e.g. "e7e8q") for the game with these moves
		// from the start position. maxMoveTime: the robot's clock caps the style's thinking time (0: no cap).
		std::string FindMove(const MovesHistory& history, std::chrono::milliseconds maxMoveTime = {});
		// What the engine is told for the position after the first `plies` moves of `history`, in `mode`
		// (FenWindow: a FEN every FenWindowSize plies and the moves since, at least those since the last capture or
		// pawn move). The analysis asks the same way.
		// A Chess960 game is always its start FEN and every move since, whatever the mode (LI-01A): the
		// engine then knows the castling rooks from the start, never from a FEN's castling field.
		static StartPosMoveRequest MakeRequest(const MovesHistory& history, size_t plies, PositionMode mode,
		                                       const StartPosition& start = StartPosition());
		// Gives each candidate for the position after `history` its bonus from the taste (BL-54). The chess rules
		// say what a move is (a capture, a check, castling), so it is asked here, not in UciConnector.
		static void AddTaste(std::vector<EngineCandidate>& candidates, const MoveTaste& taste, int temperatureCp,
		                     const MovesHistory& history, const StartPosition& start = StartPosition());
		// A move for the position after `history` as the app writes it: a castling given as the king onto its own
		// rook (Lc0's policy, "e1h1") is the king's own two squares ("e1g1"). Standard chess only.
		static std::string WithOwnCastling(const std::string& move, const MovesHistory& history);
		// Stops the engine process; thread-safe.
		void KillEngine();
		// A request that is no longer wanted (the game was left): FindMove checks this before and after
		// it starts (or restarts) the engine, before it searches.
		void SetCancelCheck(std::function<bool()> cancelled) { _cancelled = std::move(cancelled); }

		// Position, move list and engine state as text, to log when a move request fails.
		std::string DebugDump(const MovesHistory& history);
		// One line: the engine, the style and how it plays it ("UCI_Elo 1320, movetime 500 ms", "weak picker:
		// …"); the app log's line when the engine has started (BL-06 D).
		std::string Describe() const;
	};

	typedef std::shared_ptr<ChessEnginePlayer> ChessEnginePlayerAptr;
}
