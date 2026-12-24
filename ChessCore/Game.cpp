#include "stdafx.h"
#include "Game.h"
#include "Move.h"
#include "Piece.h"
#include "ChessException.h"
#include "Serializer.h"
#include "San.h"

namespace Chess
{
	Game::Game()
		:_boardAptr(std::make_shared<Board>()),

		//this may be made persistent
		_boardPositionsCacheAptr(std::make_shared<BoardPositionsCache>()),
		_historyAptr(std::make_shared<MovesHistory>()),
		_whiteFirst(true),
		_checkMate(false)
	{
		_gameState = { _boardAptr, _historyAptr, _boardPositionsCacheAptr };
	}

	void Game::NotifyFullBoardReinit()
	{
		std::vector<BoardPosition> range(64);
		for (int i = 0; i < 64; ++i)
		{
			range[i] = BoardPosition(i);
		}

		NotifyBoardChangesListeners(range);
	}

	Game::~Game()
	{}

	void Game::RegisterGameActionsListeners(const GameActionListener& listener)
	{
		_gameActionsListeners.push_back(listener);
	}

	void Game::RegisterBoardChanged(const BoardChangesListener& listener)
	{
		_boardChangesListeners.push_back(listener);
	}

	std::vector<Move> Game::GetPossibleMoves(int index)
	{
		auto side = IsWhiteMove() ? PieceColors::Light : PieceColors::Dark;

		auto moves = MoveGeneration::GenerateMoves(_gameState, (BoardPosition)index, side);
		MoveGeneration::ExcludeCheckMoves(_gameState, moves, side);
		return moves;
	}

	const MovesHistory& Game::GetGameRecord() const
	{
		return *_historyAptr;
	}

	void Game::Restart(bool whiteFirst, const StartPosition& start)
	{
		{
			std::lock_guard<std::mutex> lg(_lock);

			_whiteFirst = whiteFirst;
			_checkMate = false;
			*_historyAptr = {};
			_captured = {};
			_gameState.Start = start;

			_boardAptr->Initialize(start);
		};

		NotifyFullBoardReinit();
	}

	void Game::EndGame()
	{
		Restart(_whiteFirst, _gameState.Start);
	}

	HistoryPlayerAptr Game::MakePlayer()
	{
		auto player = std::make_shared<HistoryPlayer>(shared_from_this());
		player->Play(_loadedHistory);
		assert(_loadedHistory.size() > 0 && "Expected loaded history upon play!");
		return player;
	}

	bool Game::Save(const std::string& path)
	{
		auto moveCount = GetMoveCount();
		std::ofstream outFileStream(path, std::ios::out | std::ios::binary);

		outFileStream.write(SaveGameHeader, strlen(SaveGameHeader) * sizeof(char));

		BinarySerializer::Serialize(moveCount, outFileStream);

		for (auto move : *_historyAptr)
		{
			BinarySerializer::Serialize(move, outFileStream);
		}
		outFileStream.close(); // a full disk shows only when the buffer is written
		return !outFileStream.fail();
	}

	void ValidateHeader(std::ifstream& fs, const std::string& header)
	{
		std::vector<char> buffer(header.size() * sizeof(char), '\0');
		fs.read(&buffer[0], header.size() * sizeof(char));

		std::string fileHeader(buffer.begin(), buffer.end());
		if (fileHeader != header)
		{
			throw ChessException("Invalid Game Save file format!");
		}
	}

	void Game::Load(const std::string& path)
	{
		std::ifstream fs(path, std::ios::in | std::ios::binary);
		ValidateHeader(fs, SaveGameHeader);

		_loadedHistory.clear();

		auto count = BinarySerializer::Deserialize<int>(fs);
		for (auto i = 0; i < count; ++i)
		{
			_loadedHistory.push_back(BinarySerializer::Deserialize<HistoryMove>(fs));
		}
	}

	void Game::NotifyBoardChangesListeners(std::vector<BoardPosition> indexes)
	{
		for (auto listener : _boardChangesListeners)
		{
			if (listener)
			{
				for (auto index : indexes)
				{
					listener(index, _boardAptr->At(index));
				}
			}
		}
	}

	void Game::NotifyActionsListeners(const EventBase& event)
	{
		for (auto listener : _gameActionsListeners)
		{
			if (listener)
			{
				listener(event);
			}
		}
	}

	void Game::LoadMoves(const std::vector<std::string>& uciMoves)
	{
		const auto start = _gameState.Start;
		Restart(_whiteFirst, start);
		for (const auto& uci : uciMoves)
			DoMove(Move::Parse(uci));
		_loadedHistory = *_historyAptr;
		Restart(_whiteFirst, start);
	}

	void Game::ResumeFromLoad()
	{
		{
			std::lock_guard<std::mutex> lg(_lock);
			_checkMate = false;
			*_historyAptr = {};
			_captured = {};
			_boardAptr->Initialize(_gameState.Start);
		}
		NotifyFullBoardReinit();

		for (const auto& move : _loadedHistory)
			DoMove(move.ToMove());
	}

	void Game::DoMove(const Move& move1)
	{
		if (move1.IsCheckmate) {
			NotifyActionsListeners(EtCheckMate);
			_checkMate = true;
			return;
		}

		auto move = move1;
		auto side = _boardAptr->At(move.From).Color;
		MoveGeneration::Validate(_gameState, move, side);

		if (move.PromotedTo.Type != PieceTypes::EMPTY) { // ensure side when prometed from engine's move
			move.PromotedTo.Color = side;
		}

		// Castling moves its rook too, en passant takes the pawn beside: neither is a move of the history.
		std::vector<BoardPosition> changedPositions;
		auto historyMove = MoveGeneration::Play(_gameState, move, &changedPositions);

		historyMove.Id = GetMoveCount();

		NotifyBoardChangesListeners(changedPositions);

		if (historyMove.IsCapturingMove())
		{
			_captured.push(historyMove.To.Piece);
		}

		_historyAptr->push_back(historyMove);
		GameChecks check(_gameState);

		int ppIndex = move.PromotedTo.IsEmpty() ? check.IsInPawnPromotion(side) : -1;
		if (ppIndex >= 0)
		{
			auto pawnPromotionEvent = PawnPromotionEvent(EtPawnPromotion, ppIndex, (int)side);

			pawnPromotionEvent.OnPromoted = [this, side](const PositionPiece& positionPiece)
				{
					_historyAptr->rbegin()->PromotedTo = positionPiece.Piece;

					_boardAptr->Place(positionPiece.Position, positionPiece.Piece);
					NotifyBoardChangesListeners({ positionPiece.Position });

					// The promoted piece may give check or mate; that is only known now.
					NotifyCheckState(side);
				};

			NotifyActionsListeners(pawnPromotionEvent);
		}
		else
		{
			NotifyCheckState(side);
		}
	}

	// Raises EtCheck / EtCheckMate if the side opposite to `movedSide` is in check.
	void Game::NotifyCheckState(PieceColors movedSide)
	{
		GameChecks check(_gameState);
		auto opponent = OppositeSideOf(movedSide);
		if (!check.IsInCheck(opponent))
			return;

		if (check.IsCheckMate(opponent))
		{
			NotifyActionsListeners(EtCheckMate);
			_checkMate = true;
		}
		else
		{
			NotifyActionsListeners(EtCheck);
		}
	}

	void Game::DoMove(BoardPosition from, BoardPosition to)
	{
		DoMove({ from, to });
	}

	std::vector<std::string> Game::FormatHistorySan(const MovesHistory& history, const StartPosition& start)
	{
		std::vector<std::string> result;
		result.reserve(history.size());

		Game game;
		game.Restart(true, start);
		bool mate = false;
		game.RegisterGameActionsListeners([&mate](const EventBase& event) {
			if (event.GetType() == EtCheckMate)
				mate = true;
			});

		for (const auto& m : history) {
			mate = false;
			game.DoMove(m.ToMove());
			result.push_back(FormatMoveSan(m, game.GetCurrentBoard(), mate));
		}
		return result;
	}

	void Game::UndoMove()
	{
		if (GetMoveCount() == 0)
		{
			throw CannotUndoException();
		}

		HistoryMove topMove = *_historyAptr->rbegin();
		_historyAptr->pop_back();
		_checkMate = false; // a mate can only be the last move

		const auto from = topMove.From.Position;
		const auto to = topMove.To.Position;

		// Castling: the king and the rook go back to their squares, in one step (they may have swapped).
		if (topMove.IsCastlingMove())
		{
			const auto c = topMove.Castling();
			_boardAptr->DoCastling(c.KingTo, c.KingFrom, c.RookTo, c.RookFrom);
			NotifyBoardChangesListeners({ c.KingFrom, c.RookFrom, c.KingTo, c.RookTo });
			return;
		}

		std::vector<BoardPosition> changedPositions = { from, to };

		// The piece goes back; a promoted one as the pawn it was.
		Move undoMove{ to, from };
		if (topMove.IsPawnPromotionMove())
			undoMove.PromotedTo = topMove.From.Piece;
		_boardAptr->DoMove(undoMove);

		// placing removed item
		if (topMove.IsCapturingMove())
		{
			Piece lastPiece = _captured.top();
			_captured.pop();
			assert(topMove.To.Piece == lastPiece && "Has to be the same Piece!");

			// En passant is recorded as a capture on the target square (DoMove moves the taken pawn
			// there first), but the pawn stood beside the capturing one: on the target's file and the
			// capturer's rank. The move before it was then a double step over the target square.
			const bool enPassant = topMove.From.Piece.Type == PAWN && ElPasantPosition() == to;
			const auto capturedAt = enPassant ? (BoardPosition)(from / 8 * 8 + to % 8) : to;
			_boardAptr->Place(capturedAt, lastPiece);
			changedPositions.push_back(capturedAt);
		}

		NotifyBoardChangesListeners(changedPositions);
	}

	bool Game::IsInCheck()
	{
		GameChecks check(_gameState);
		return check.IsInCheck(IsWhiteMove() ? PieceColors::Light : PieceColors::Dark);
	}

	bool Game::IsStalemate()
	{
		if (IsInCheck())
			return false;
		for (int i = 0; i < 64; ++i)
			if (!GetAllowedMoves(i).empty())
				return false;
		return true;
	}

	DrawReason Game::FindDraw()
	{
		if (_checkMate)
			return DrawReason::None;
		if (IsStalemate())
			return DrawReason::Stalemate;
		if (!_boardAptr->CanMate(PieceColors::Light) && !_boardAptr->CanMate(PieceColors::Dark))
			return DrawReason::Material;
		if (GetRepetitionCount() >= 3)
			return DrawReason::Repetition;
		if (GetHalfMovesCount() >= 100)
			return DrawReason::FiftyMoves;
		return DrawReason::None;
	}

	// The game is stepped back on a copy, to the last capture or pawn move: before it no position can be the same.
	int Game::GetRepetitionCount()
	{
		const int reversible = GetHalfMovesCount();
		if (reversible < 4) // no position comes back sooner
			return 1;

		const auto side = IsWhiteMove() ? PieceColors::Light : PieceColors::Dark;
		auto board = std::make_shared<Board>(*_boardAptr);
		board->BoardChanged = nullptr;
		auto history = std::make_shared<MovesHistory>(*_historyAptr);
		const GameState past{ board, history, _boardPositionsCacheAptr, _gameState.Start };

		auto castlingRights = [](const GameState& state) {
			int rights = 0;
			for (auto color : { PieceColors::Light, PieceColors::Dark })
				for (bool kingside : { true, false })
					rights = rights * 2 + (MoveGeneration::HasCastlingRight(state, color, kingside) ? 1 : 0);
			return rights;
		};
		const int rightsNow = castlingRights(_gameState);

		int count = 1;
		for (int back = 1; back <= reversible; ++back)
		{
			const HistoryMove move = history->back();
			if (move.From.Piece.IsEmpty())
				break; // a placeholder (FakeUci after a FEN), not a move
			history->pop_back();
			if (move.IsCastlingMove())
			{
				const auto c = move.Castling();
				board->DoCastling(c.KingTo, c.KingFrom, c.RookTo, c.RookFrom);
			}
			else
			{
				board->Place(move.To.Position, Piece{ PieceTypes::EMPTY, PieceColors::Empty });
				board->Place(move.From.Position, move.From.Piece);
			}
			// Now a capture en passant isn't possible (the last move wasn't a pawn's): it must not have been then.
			if (back % 2 == 0 && board->piece() == _boardAptr->piece() && board->color() == _boardAptr->color()
				&& castlingRights(past) == rightsNow && !CanTakeEnPassant(past, side))
				++count;
		}
		return count;
	}

	bool Game::CanTakeEnPassant(const GameState& state, PieceColors side)
	{
		if (state.History->empty())
			return false;
		const auto& last = state.History->back();
		const int from = last.From.Position, to = last.To.Position;
		if (last.From.Piece.Type != PAWN || std::abs(to - from) != 16)
			return false;
		const int target = (from + to) / 2;
		for (int file : { target % 8 - 1, target % 8 + 1 })
		{
			const int square = to / 8 * 8 + file;
			if (file < 0 || file > 7 || !(state.Board->At(square) == Piece{ PAWN, side }))
				continue;
			auto moves = MoveGeneration::GenerateMoves(state, (BoardPosition)square, side);
			MoveGeneration::ExcludeCheckMoves(state, moves, side);
			for (const auto& move : moves)
				if (move.To == target)
					return true;
		}
		return false;
	}

	bool Game::IsWhiteMove()
	{
		auto isEven = GetMoveCount() % 2 == 0;
		return _whiteFirst ? isEven : !isEven;
	}

	int Game::GetMoveCount()
	{
		std::lock_guard<std::mutex> lg(_lock);
		return (int)_historyAptr->size();
	}

	void Game::AssureMove(BoardPosition from, BoardPosition to)
	{
		auto fromPiece = _boardAptr->At(from);
		auto toPiece = _boardAptr->At(to);

		if (!CanMoveFrom(from) || fromPiece.Color == toPiece.Color)
		{
			throw ChessException("Invalid move!");
		}
	}

	bool Game::CanMoveFrom(BoardPosition from)
	{
		auto fromPiece = _boardAptr->At(from);
		return !(fromPiece.Color == PieceColors::Light && !IsWhiteMove()
			|| fromPiece.Color == PieceColors::Dark && IsWhiteMove()
			|| fromPiece.Color == PieceColors::Empty);
	}

	Piece Game::GetPieceAt(int index) const
	{
		return _boardAptr->At(index);
	}

	std::vector<Move> Game::GetAllowedMoves(int index)
	{
		return (0 <= index && index < 64 && CanMoveFrom(BoardPosition(index)))
			? GetPossibleMoves(index)
			: std::vector<Move>();
	}

	std::vector<BoardPosition> Game::GetPremoveTargets(int index) const
	{
		std::vector<BoardPosition> targets;
		if (index < 0 || index >= BpMax)
			return targets;
		const Board& board = *_boardAptr;
		const Piece piece = board.At(index);
		const PieceColors own = piece.Color;
		if (own == PieceColors::Empty)
			return targets;

		const int file = index % 8;
		const int rank = index / 8;
		auto onBoard = [](int f, int r) { return 0 <= f && f < 8 && 0 <= r && r < 8; };
		auto colorAt = [&](int f, int r) { return board.At(r * 8 + f).Color; };
		auto add = [&](int f, int r) {
			const Piece target = board.At(r * 8 + f);
			if (!(target.Color == own && target.Type == KING)) // our king is never taken
				targets.push_back(BoardPosition(r * 8 + f));
		};
		auto line = [&](int df, int dr) {
			int theirs = 0;
			for (int f = file + df, r = rank + dr; onBoard(f, r); f += df, r += dr) {
				add(f, r);
				const auto color = colorAt(f, r);
				if (color == own || (color != PieceColors::Empty && ++theirs == 2))
					break;
			}
		};

		switch (piece.Type) {
		case PAWN: {
			const int dir = own == PieceColors::Light ? 1 : -1;
			const int next = rank + dir;
			if (!onBoard(file, next))
				break;
			if (colorAt(file, next) != own)
				add(file, next);
			for (int df : { -1, 1 }) // a capture, also one the other side may walk into, or en passant
				if (onBoard(file + df, next))
					add(file + df, next);
			if (rank == (own == PieceColors::Light ? 1 : 6)) {
				const auto middle = colorAt(file, next);
				const auto far = colorAt(file, next + dir);
				if (middle != own && far != own && (middle == PieceColors::Empty || far == PieceColors::Empty))
					add(file, next + dir);
			}
			break;
		}
		case KNIGHT: {
			static const int jumps[8][2] = { { 1, 2 }, { 2, 1 }, { 2, -1 }, { 1, -2 }, { -1, -2 }, { -2, -1 }, { -2, 1 }, { -1, 2 } };
			for (const auto& jump : jumps)
				if (onBoard(file + jump[0], rank + jump[1]))
					add(file + jump[0], rank + jump[1]);
			break;
		}
		case BISHOP:
		case ROOK:
		case QUEEN:
			for (int df = -1; df <= 1; ++df)
				for (int dr = -1; dr <= 1; ++dr) {
					const bool diagonal = df != 0 && dr != 0;
					if ((df == 0 && dr == 0) || (piece.Type == BISHOP && !diagonal) || (piece.Type == ROOK && diagonal))
						continue;
					line(df, dr);
				}
			break;
		case KING: {
			for (int df = -1; df <= 1; ++df)
				for (int dr = -1; dr <= 1; ++dr)
					if ((df != 0 || dr != 0) && onBoard(file + df, rank + dr))
						add(file + df, rank + dr);
			// Castling: the king and that rook haven't moved, and none of our other pieces stands where
			// the two go or between. The king's square, and in Chess960 also the rook's (the king onto
			// its rook, as the move is written there).
			const int home = (own == PieceColors::Light ? 0 : 56) + _gameState.Start.KingFile();
			for (bool kingside : { true, false }) {
				if (index != home)
					continue;
				const auto path = MoveGeneration::CastlingPath(_gameState, own, kingside,
					[&board, own](BoardPosition sq) { return board.At(sq).Color == own; });
				if (!path)
					continue;
				const auto& c = *path;
				auto addOnce = [&](BoardPosition sq) {
					if (std::find(targets.begin(), targets.end(), sq) == targets.end())
						targets.push_back(sq);
				};
				if (_gameState.Start.IsChess960())
					addOnce(c.RookFrom);
				if (c.KingTo != c.KingFrom)
					addOnce(c.KingTo);
			}
			break;
		}
		default:
			break;
		}
		return targets;
	}

	bool Game::IsPromotion(int from, int to) const
	{
		return 0 <= from && from < BpMax && _boardAptr->At(from).Type == PAWN && (to / 8 == 0 || to / 8 == 7);
	}

	void Game::RegisterLogger(const LoggerCallback& loggerCallback)
	{
		_logger = loggerCallback;
	}

	void Game::Log(const std::string& message)
	{
		if (_logger)
		{
			_logger(message);
		}
	}

	// X-FEN: K / Q for the outermost rook on that side, which Stockfish and Lichess read in standard
	// chess and Chess960 alike; the rook's file letter when another rook of ours stands further out
	// on the back rank (the castling rook isn't the outermost one).
	std::string Game::CastlingFen() const
	{
		std::string field;
		for (auto side : { PieceColors::Light, PieceColors::Dark })
		{
			const bool white = side == PieceColors::Light;
			const int rank = white ? 0 : 56;
			for (bool kingside : { true, false })
			{
				if (!MoveGeneration::HasCastlingRight(_gameState, side, kingside))
					continue;
				const int rookFile = _gameState.Start.RookFile(kingside);
				bool outermost = true;
				for (int f = kingside ? rookFile + 1 : rookFile - 1; 0 <= f && f < 8; f += kingside ? 1 : -1)
					if (_boardAptr->At(rank + f) == Piece{ ROOK, side })
						outermost = false;
				const char letter = outermost ? (kingside ? 'K' : 'Q') : (char)('A' + rookFile);
				field += white ? letter : (char)std::tolower((unsigned char)letter);
			}
		}
		return field.empty() ? "-" : field;
	}

	BoardPosition Game::ElPasantPosition()
	{
		if (GetMoveCount() == 0)
			return BpMax;

		auto lastMove = *_historyAptr->rbegin();
		if (lastMove.From.Piece.Type == PAWN)
		{
			int dt = lastMove.To.Position - lastMove.From.Position;
			if (dt == 2 * 8)
				return BoardPosition(lastMove.From.Position + 8);

			if (dt == -2 * 8)
				return BoardPosition(lastMove.From.Position - 8);
		}

		return BpMax;
	}

	int Game::GetHalfMovesCount() {
		int i = 0;
		for (auto p = _historyAptr->crbegin(); p != _historyAptr->crend(); ++p, i++)
		{
			auto move = *p;

			if (move.IsCapturingMove() || move.From.Piece.Type == PAWN) {
				break;
			}
		}

		return i;
	}

	// Based on: https://en.wikipedia.org/wiki/Forsyth%E2%80%93Edwards_Notation
	std::string Game::MakeFen()
	{
		std::string fen;
		int emptyCount = 0;

		for (int line = 7; line >= 0; line--) {
			for (int col = 0; col < 8; ++col) {
				auto i = line * 8 + col;

				auto piece = GetPieceAt(i);

				if (piece.IsEmpty()) {
					emptyCount += 1;
				}
				else if (0 < emptyCount)
				{
					fen += std::to_string(emptyCount);
					emptyCount = 0;
				}

				if (!piece.IsEmpty())
					fen += piece.ToString();
			} // for

			if (0 < emptyCount)
			{
				fen += std::to_string(emptyCount);
				emptyCount = 0;
			}

			if (line != 0)
				fen += "/";
		} // for

		fen += IsWhiteMove() ? " w" : " b";

		fen += " " + CastlingFen();

		fen += " " + BoardPositionToString(ElPasantPosition());

		fen += " " + std::to_string(GetHalfMovesCount());
		fen += " " + std::to_string(1 + GetMoveCount() / 2);

		return fen;
	}
}
