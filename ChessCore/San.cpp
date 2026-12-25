#include "stdafx.h"
#include "San.h"
#include "Game.h"
#include "MovesGen.h"

using namespace Chess;

namespace {
	bool isKingInCheck(const Board& board, PieceColors sideInCheck) {
		auto kings = MoveGeneration::GetPositionsOf(board, KING, sideInCheck);
		if (kings.empty()) return false;
		auto kingPos = kings[0].Position;
		auto attacker = OppositeSideOf(sideInCheck);
		bool inCheck = false;
		board.ForEachPiece([&](BoardPosition pos) {
			if (inCheck) return;
			for (const auto& mv : MoveGeneration::GenerateBasicMoves(board, pos, attacker, true))
				if (mv.To == kingPos) { inCheck = true; break; }
			}, attacker);
		return inCheck;
	}
}

std::string Chess::FormatMoveSan(const HistoryMove& m,
	const Board& boardAfter,
	bool isMate)
{
	auto fromPos = m.From.Position;
	auto toPos = m.To.Position;
	auto piece = m.From.Piece;
	const Board& boardBefore = *boardAfter.BeforeLastMove();

	std::string result;

	if (m.IsCastlingMove()) {
		// By the rook that castled, not the king's way: in Chess960 the king may not move at all.
		result = m.Castling().Kingside ? "O-O" : "O-O-O";
	}
	else if (piece.Type == PAWN) {
		bool isCapture = m.IsCapturingMove() || m.IsEnPassantMove();
		result = isCapture
			? std::string(1, BoardPositionToString(fromPos)[0]) + "x" + BoardPositionToString(toPos)
			: BoardPositionToString(toPos);
		if (m.IsPawnPromotionMove()) {
			result += "=";
			result += m.PromotedTo.ToSANString();
		}
	}
	else {
		auto sym = piece.ToSANString();
		auto candidates = MoveGeneration::GetPositionsOf(boardBefore, piece.Type, piece.Color);
		bool needsRank = false, needsFile = false;
		for (const auto& pp : candidates) {
			if (pp.Position == fromPos) continue;
			for (const auto& mv : MoveGeneration::GenerateBasicMoves(
				boardBefore, pp.Position, piece.Color)) {
				if (mv.To == toPos) {
					if ((int)pp.Position % 8 == (int)fromPos % 8)
						needsRank = true;
					else
						needsFile = true;
				}
			}
		}
		std::string disambig;
		if (needsRank && needsFile)
			disambig = BoardPositionToString(fromPos);
		else if (needsRank)
			disambig = std::string(1, BoardPositionToString(fromPos)[1]);
		else if (needsFile)
			disambig = std::string(1, BoardPositionToString(fromPos)[0]);

		result = sym;
		result += disambig;
		result += (m.IsCapturingMove() ? "x" : "");
		result += BoardPositionToString(toPos);
	}

	auto oppColor = OppositeSideOf(piece.Color);
	bool isCheck = !isMate && isKingInCheck(boardAfter, oppColor);
	if (isMate)       result += "#";
	else if (isCheck) result += "+";
	return result;
}

SanReader::SanReader(const StartPosition& start)
	: _game(std::make_shared<Game>())
{
	_game->Restart(true, start);
}

std::string SanReader::MakeFen() const
{
	return _game->MakeFen();
}

bool SanReader::Play(const std::string& san)
{
	const std::string uci = UciOf(san);
	if (uci.empty())
		return false;
	_game->DoMove(Move::Parse(uci));
	_uci.push_back(uci);
	return true;
}

std::string SanReader::UciOf(std::string san) const
{
	// "+", "#", "!" and "?" say nothing the board doesn't.
	san.erase(san.find_last_not_of("+#!?") + 1);
	const PieceColors side = _game->IsWhiteMove() ? PieceColors::Light : PieceColors::Dark;
	const int backRank = side == PieceColors::Light ? 0 : 7;
	auto isLegal = [this](int from, int to) {
		const auto moves = _game->GetAllowedMoves(from);
		return std::any_of(moves.begin(), moves.end(), [to](const Move& m) { return m.To == to; });
	};
	auto uciOf = [](int from, int to) {
		return BoardPositionToString(BoardPosition(from)) + BoardPositionToString(BoardPosition(to));
	};

	if (san == "O-O" || san == "O-O-O") {
		const bool kingside = san == "O-O";
		const auto& start = _game->GetStartPosition();
		// Standard chess: the king two files over; Chess960: onto its own rook.
		const int from = backRank * 8 + start.KingFile();
		const int to = start.IsChess960() ? backRank * 8 + start.RookFile(kingside) : from + (kingside ? 2 : -2);
		return _game->GetPieceAt(from).Type == KING && isLegal(from, to) ? uciOf(from, to) : std::string();
	}

	std::string promotion;
	if (const size_t at = san.find('='); at != std::string::npos) {
		promotion = san.substr(at + 1);
		if (promotion.size() != 1 || std::string("QRBN").find(promotion[0]) == std::string::npos)
			return {};
		promotion[0] = (char)std::tolower((unsigned char)promotion[0]);
		san.erase(at);
	}

	static const std::map<char, PieceTypes> pieces = { { 'K', KING }, { 'Q', QUEEN }, { 'R', ROOK }, { 'B', BISHOP }, { 'N', KNIGHT } };
	PieceTypes type = PAWN;
	if (const auto piece = san.empty() ? pieces.end() : pieces.find(san[0]); piece != pieces.end()) {
		type = piece->second;
		san.erase(0, 1);
	}
	san.erase(std::remove(san.begin(), san.end(), 'x'), san.end());
	// What is left: the target square, and before it the file, the rank or both of the square it comes from.
	if (san.size() < 2 || san.size() > 4)
		return {};
	int fileFrom = -1, rankFrom = -1;
	auto fileOf = [](char c) { return c >= 'a' && c <= 'h' ? c - 'a' : -1; };
	auto rankOf = [](char c) { return c >= '1' && c <= '8' ? c - '1' : -1; };
	const std::string target = san.substr(san.size() - 2);
	if (fileOf(target[0]) < 0 || rankOf(target[1]) < 0)
		return {};
	const int to = rankOf(target[1]) * 8 + fileOf(target[0]);
	for (char c : san.substr(0, san.size() - 2)) {
		if (fileOf(c) >= 0)
			fileFrom = fileOf(c);
		else if (rankOf(c) >= 0)
			rankFrom = rankOf(c);
		else
			return {};
	}

	int found = -1;
	for (int from = 0; from < 64; ++from) {
		const Piece piece = _game->GetPieceAt(from);
		if (piece.Type != type || piece.Color != side || (fileFrom >= 0 && from % 8 != fileFrom)
			|| (rankFrom >= 0 && from / 8 != rankFrom) || !isLegal(from, to))
			continue;
		if (found >= 0)
			return {}; // two pieces fit
		found = from;
	}
	if (found < 0 || _game->IsPromotion(found, to) != !promotion.empty())
		return {};
	return uciOf(found, to) + promotion;
}

std::string Chess::FormatPgn(const std::vector<PgnTag>& tags,
	const std::vector<std::string>& sanMoves,
	const std::string& result)
{
	std::string pgn;
	for (const auto& tag : tags) {
		std::string value;
		for (char c : tag.Value) {
			if (c == '"' || c == '\\')
				value += '\\';
			value += c;
		}
		pgn += "[" + tag.Name + " \"" + value + "\"]\n";
	}
	pgn += "\n";

	// Movetext: "1. e4 e5 2. Nf3", lines no longer than 80 characters.
	const size_t maxLine = 80;
	std::string line;
	auto addToken = [&](const std::string& token) {
		if (!line.empty() && line.size() + 1 + token.size() > maxLine) {
			pgn += line + "\n";
			line.clear();
		}
		if (!line.empty())
			line += ' ';
		line += token;
	};

	for (size_t i = 0; i < sanMoves.size(); ++i) {
		if (i % 2 == 0)
			addToken(std::to_string(i / 2 + 1) + ".");
		addToken(sanMoves[i]);
	}
	addToken(result.empty() ? "*" : result);
	pgn += line + "\n";
	return pgn;
}
