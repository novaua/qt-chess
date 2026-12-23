#pragma once
#include <algorithm>
#include "Move.h"

namespace Chess {

	// What kinds of moves a robot likes (BL-54): centipawns added, in the picker only, to a move's score. Never
	// more than MaxBonusCp or the picker's temperature, so a liked move is at most e times likelier than its
	// score makes it, and one that loses a piece is never preferred to a sound one.
	class MoveTaste {
	public:
		static constexpr int MaxBonusCp = 100;

		MoveTaste() = default; // no taste

		MoveTaste& Captures(int cp) { _captures = std::max(0, cp); return *this; }
		MoveTaste& Checks(int cp) { _checks = std::max(0, cp); return *this; }
		// A pawn that takes nothing and comes to its own side's fourth rank or further.
		MoveTaste& PawnAdvances(int cp) { _pawnAdvances = std::max(0, cp); return *this; }
		// Takes nothing, gives no check, and is no pawn advance, castling or promotion.
		MoveTaste& QuietMoves(int cp) { _quietMoves = std::max(0, cp); return *this; }
		MoveTaste& Castling(int cp) { _castling = std::max(0, cp); return *this; }

		bool IsNone() const { return _captures + _checks + _pawnAdvances + _quietMoves + _castling == 0; }

		// A check counts on top of what the move is otherwise.
		int BonusCp(const HistoryMove& move, bool givesCheck, int temperatureCp) const
		{
			int bonus = givesCheck ? _checks : 0;
			if (move.IsCastlingMove())
				bonus += _castling;
			else if (move.IsCapturingMove() || move.IsEnPassantMove())
				bonus += _captures;
			else if (IsPawnAdvance(move))
				bonus += _pawnAdvances;
			else if (!givesCheck && !move.IsPawnPromotionMove())
				bonus += _quietMoves;
			return std::min({ bonus, MaxBonusCp, std::max(0, temperatureCp) });
		}

	private:
		static bool IsPawnAdvance(const HistoryMove& move)
		{
			if (move.From.Piece.Type != PAWN || move.IsPawnPromotionMove())
				return false;
			const int rank = static_cast<int>(move.To.Position) / 8;
			return (move.From.Piece.Color == PieceColors::Light ? rank : 7 - rank) >= 3;
		}

		int _captures = 0;
		int _checks = 0;
		int _pawnAdvances = 0;
		int _quietMoves = 0;
		int _castling = 0;
	};
}
