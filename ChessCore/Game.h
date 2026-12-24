#pragma once
#include <memory>
#include <stack>
#include <functional>
#include <mutex>
#include "Board.h"
#include "Events.h"
#include "Move.h"
#include "HistoryPlayer.h"
#include "BoardPositionsCache.h"
#include "Check.h"

namespace Chess
{
	typedef std::function<void(const EventBase &)> GameActionListener;
	typedef std::function<void(int index, const Piece &piece)> BoardChangesListener;
	typedef std::function<void(const std::string &message)> LoggerCallback;

	typedef std::list<BoardChangesListener> BoardChangesListeners;
	typedef std::list<GameActionListener> GameActionListeners;

	// Why a position is a draw by itself, nobody asking for it (CE-02).
	enum class DrawReason
	{
		None,
		Stalemate,
		Material,   // neither side can mate (Board::CanMate)
		Repetition, // the position is there for the third time
		FiftyMoves, // 50 moves by each side without a capture or a pawn move
	};

	class Game : public std::enable_shared_from_this < Game >
	{
		const char *SaveGameHeader = "com.chess.0.1";

		GameActionListeners _gameActionsListeners;
		BoardChangesListeners _boardChangesListeners;
		BoardPositionsCacheAptr _boardPositionsCacheAptr;

		std::shared_ptr<Board> _boardAptr;
		MovesHistoryAptr _historyAptr;
		MovesHistory _loadedHistory;

		GameState _gameState;

		std::stack<Piece> _captured;

		bool _whiteFirst;
		bool _checkMate;

		std::mutex _lock;
		LoggerCallback _logger;
		
	public:
		Game();

		void RegisterGameActionsListeners(const GameActionListener & listener);
		void RegisterBoardChanged(const BoardChangesListener &listener);
		
		void RegisterLogger(const LoggerCallback &loggerCallback);
		void Log(const std::string &message);

		std::vector<Move> GetPossibleMoves(int index);
		std::vector<Move> GetAllowedMoves(int index);
		// A premove (LI-05): the squares the piece on that square might go to once the other side has
		// made one move. By the piece's shape, without checks: a line stops at our own piece (it may be
		// taken, then we take back) and passes one of theirs (it may move away). Whether the move is
		// legal is decided when it is played.
		std::vector<BoardPosition> GetPremoveTargets(int index) const;
		bool IsPromotion(int from, int to) const; // the piece there is a pawn and `to` is on the last rank

		Piece GetPieceAt(int index) const;
		const Board& GetCurrentBoard() const { return *_boardAptr; }

		// A new game from `start` (the standard set-up unless one is given: a Chess960 game names its own).
		void Restart(bool whiteFirst = true, const StartPosition& start = StartPosition());
		const StartPosition& GetStartPosition() const { return _gameState.Start; }
		void EndGame();

		const MovesHistory &GetGameRecord() const;
		HistoryPlayerAptr MakePlayer();

		// The binary save files of versions before the games library (BL-19): read only to migrate them
		// (GameLibrary). Save: false when the file couldn't be written.
		bool Save(const std::string &path);
		void Load(const std::string &path);
		void ResumeFromLoad();
		// A game record (the games library): the moves in UCI ("e2e4", "e7e8q") become the loaded history,
		// as Load() makes it; the board is back at the start position after. Throws at an illegal move.
		void LoadMoves(const std::vector<std::string>& uciMoves);

		void DoMove(BoardPosition from, BoardPosition to);
		void DoMove(const Move &move);
		void UndoMove();

		bool IsWhiteMove();
		bool IsCheckMate() const { return _checkMate; } // the last move mated
		bool IsInCheck();                               // the side to move is in check
		bool IsStalemate();                             // the side to move isn't in check and has no legal move
		// Whether the position on the board is a draw, and why. Never after a mate, which comes first. The game
		// doesn't end itself: its owner asks after each move (a kept or online game may go on past one).
		DrawReason FindDraw();
		// How often the position on the board has been there, this time included: the same pieces, side to
		// move, castling rights and en passant (only when the pawn can really be taken, as FIDE has it).
		int GetRepetitionCount();
		int GetMoveCount();
		int GetHalfMovesCount(); // plies since the last capture or pawn move

		BoardPosition ElPasantPosition();

		std::string MakeFen();

		// SAN of every move of a game from its start position, with '+' and '#'
		// (replays the game to find the mate).
		static std::vector<std::string> FormatHistorySan(const MovesHistory& history, const StartPosition& start = StartPosition());

		~Game();
	private:
		static bool CanTakeEnPassant(const GameState& state, PieceColors side); // legally: the side to move
		std::string CastlingFen() const; // FEN's castling field: "KQkq" (X-FEN), "-" when none

		void AssureMove(BoardPosition from, BoardPosition to);
		bool CanMoveFrom(BoardPosition from);
		void NotifyFullBoardReinit();
		void NotifyCheckState(PieceColors movedSide);

		void NotifyBoardChangesListeners(std::vector<BoardPosition> indexes);
		void NotifyActionsListeners(const EventBase &event);
	};

	typedef std::shared_ptr<Game> GameAptr;
}
