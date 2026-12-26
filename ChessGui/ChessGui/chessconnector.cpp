#include "stdafx.h"
#include "chessconnector.h"
#include "recentgames.h"
#include "characterlist.h"
#include "enginelist.h"
#include "frametrace.h"
#include "ChessException.h"
#include "AppConfig.h"
#include "San.h"
#include "gamepgn.h"

#include <algorithm>
#include <utility>
#include <QClipboard>
#include <QDate>
#include <QDir>
#include <QDebug>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QQuickWindow>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScopeGuard>

using namespace Chess;

const char* EmptyFlag = " ";

// GameResult of a checkmate.
static const QString MateResultWhite = QStringLiteral("1-0 White victorious");
static const QString MateResultBlack = QStringLiteral("0-1 Black victorious");
static const QString OutOfTimeText = QStringLiteral(" ran out of time");

void ClearBoard(QStringList& board, const QString& cleanValue = EmptyFlag)
{
	auto newBoard = board.empty();
	for (auto i = 0; i < 64; ++i)
	{
		if (newBoard)
			board.append(cleanValue);
		else
			board[i] = cleanValue;
	}
}

ChessConnector::ChessConnector(QObject* parent)
	: QObject(parent),
	_game(GameAptr(new Game())),
	_config(AppConfig::load())
{
	_pieces = new BoardPieces(this);
	_moveList = new MoveListModel(this);
	_gate = new MoveGate(this);
	_robot = new RobotSeat(this);
	_whiteRobot = new RobotSeat(this);
	for (RobotSeat* seat : { _robot, _whiteRobot }) {
		connect(seat, &RobotSeat::moveFound, this, &ChessConnector::onEngineMoveFound);
		connect(seat, &RobotSeat::moveFailed, this, [this, seat](const QString& message, const QString& details) {
			onEngineMoveError(seat, message, details);
		});
		connect(seat, &RobotSeat::thinkingChanged, this, &ChessConnector::engineThinkingChanged);
		connect(seat, &RobotSeat::enginesChanged, this, &ChessConnector::robotEngineChanged);
	}
	connect(this, &ChessConnector::reviewStateChanged, this, &ChessConnector::updateRobotsHold);
	connect(_gate, &MoveGate::release, this, [this](const QString& uciMove, MoveGate::Source source) {
		onGateRelease(uciMove, source);
	});
	connect(_gate, &MoveGate::releaseBatch, this, &ChessConnector::playOnlineMoves);
	connect(_gate, &MoveGate::idle, this, &ChessConnector::boardIdle);
	_clock = new GameClock(this);
	_analyzer = new GameAnalyzer(this);
	connect(_analyzer, &GameAnalyzer::runningChanged, this, &ChessConnector::analysisChanged);
	connect(_analyzer, &GameAnalyzer::runningChanged, this, &ChessConnector::analysisProgressChanged);
	connect(_analyzer, &GameAnalyzer::progressChanged, this, &ChessConnector::analysisProgressChanged);
	connect(_analyzer, &GameAnalyzer::finished, this, &ChessConnector::analysisFinished);
	connect(_analyzer, &GameAnalyzer::failed, this, &ChessConnector::analysisFailed);
	connect(_analyzer, &GameAnalyzer::interrupted, this, &ChessConnector::analysisInterrupted);
	// BL-19 step 7: what the board's game's analysis shows follows its moves, its record and the review.
	for (auto changed : { &ChessConnector::moveHistoryChanged, &ChessConnector::gameResultChanged,
	                      &ChessConnector::gameInfoChanged, &ChessConnector::analysisChanged })
		connect(this, changed, this, &ChessConnector::refreshBoardAnalysis);
	connect(this, &ChessConnector::reviewStateChanged, this, &ChessConnector::shownAnalysisChanged);
	// Play from here follows the review and whether the game is over.
	for (auto changed : { &ChessConnector::reviewStateChanged, &ChessConnector::gameResultChanged })
		connect(this, changed, this, &ChessConnector::playFromHereChanged);
	_claimWin = new ClaimWin(this);
	connect(_claimWin, &ClaimWin::goneChanged, this, &ChessConnector::opponentGoneChanged);
	connect(_claimWin, &ClaimWin::secondsLeftChanged, this, &ChessConnector::claimWinSecondsChanged);
	connect(_claimWin, &ClaimWin::canClaimChanged, this, &ChessConnector::canClaimVictoryChanged);
	_chat = new ChatModel(this);
	connect(_chat, &ChatModel::unreadChanged, this, &ChessConnector::chatUnreadChanged);
	_chatPoll.setInterval(_chatPollFastMs);
	connect(&_chatPoll, &QTimer::timeout, this, &ChessConnector::pollChat);
	_firstMove = new FirstMoveTimer(this);
	connect(_firstMove, &FirstMoveTimer::secondsLeftChanged, this, &ChessConnector::firstMoveSecondsChanged);
	connect(_clock, &GameClock::flagged, this, &ChessConnector::onClockFlagged);
	_leaveAfterResign.setSingleShot(true);
	connect(&_leaveAfterResign, &QTimer::timeout, this, &ChessConnector::endGame);
	_premoveTimer.setSingleShot(true);
	connect(&_premoveTimer, &QTimer::timeout, this, &ChessConnector::playPremove);
	_pieces->sync(_game->GetCurrentBoard());

	_game->RegisterBoardChanged(
		[&](int, const Piece&)
		{
			schedulePiecesSync();
		});

	_game->RegisterGameActionsListeners(
		[&](const EventBase& event)
		{
			if (event.GetType() == EtCheck)
			{
				// The game page tells about a check in the resumed position once it is shown.
				if (!_resuming)
					emit checkNotify();
			}
			else if (event.GetType() == EtCheckMate)
			{
				if (!_resuming) // a joined game that ended in mate: its page shows the result
					emit checkMateNotify();
				if (_player || _loadingRecord) return;
				const bool whiteMated = _game->IsWhiteMove(); // the side to move is mated
				endGameWithLoser(whiteMated, whiteMated ? MateResultBlack : MateResultWhite,
					sideName(!whiteMated) + QStringLiteral(" wins by checkmate"));
			}
			else if (event.GetType() == EtCastling)
			{
				emit castlingNotify();
			}
			else if (event.GetType() == EtPawnPromotion)
			{
				const PawnPromotionEvent& ppEvent = (PawnPromotionEvent&)event;
				_onPawnPromotedCallback = ppEvent.OnPromoted;
				_promotionPending = true;
				emit pawnPromotionNotify(ppEvent.GetIndex(), ppEvent.GetColor());
			}
		});

	_game->RegisterLogger(
		[&](const std::string& message)
		{
			qDebug() << "[Game] " << message.c_str();
		});

	ClearBoard(_possibleMoves);

	connect(this, &ChessConnector::reviewStateChanged, this, &ChessConnector::flaggedKingChanged);
	connect(this, &ChessConnector::reviewStateChanged, this, &ChessConnector::premoveChanged); // hidden while reviewing
	connect(this, &ChessConnector::reviewStateChanged, this, &ChessConnector::capturedChanged); // of the reviewed position

	// What canPlayerMove() depends on. (_gameOver changes with the result or a new game.)
	for (auto changed : { &ChessConnector::moveCountChanged, &ChessConnector::engineThinkingChanged,
	                      &ChessConnector::reviewStateChanged, &ChessConnector::IsOnPlayerModeChanged,
	                      &ChessConnector::isOnlineGameChanged, &ChessConnector::playerPlaysWhiteChanged,
	                      &ChessConnector::gameResultChanged })
		connect(this, changed, this, &ChessConnector::scheduleMovableColorChanged);
	connect(this, &ChessConnector::pawnPromotionNotify, this, &ChessConnector::scheduleMovableColorChanged);
	for (auto changed : { &ChessConnector::isOnlineGameChanged, &ChessConnector::gameResultChanged })
		connect(this, changed, this, &ChessConnector::canAcceptChallengeChanged);
}

int ChessConnector::MoveCount()
{
	return _game->GetMoveCount();
}

int ChessConnector::IsWhiteMove()
{
	return _game->IsWhiteMove() ? 1 : 0;
}

bool ChessConnector::canPlayerMove() const
{
	if (_robotsGame) // BL-52: watched, not played
		return false;
	if (_player || reviewMode() || engineThinking() || _promotionPending)
		return false;

	// No moves once the game has ended (mate, resignation, Lichess result). Undo against the
	// robot clears _gameOver to resume.
	if (_gameOver)
		return false;

	// In online games only allow moving when it's the local player's turn.
	if (!_onlineGameId.isEmpty() && _game->IsWhiteMove() != _config.playerPlaysWhite)
		return false;

	// Vs the robot, only the player's own pieces: if its answer never came, the human must not be
	// able to move the robot's pieces and silently swap the sides.
	if (_wasVsComputer && _game->IsWhiteMove() != _config.playerPlaysWhite)
		return false;
	return true;
}

int ChessConnector::movableColor() const
{
	if (canPlayerMove())
		return _game->IsWhiteMove() ? 1 : 2;
	return canPremove() ? (_config.playerPlaysWhite ? 1 : 2) : 0;
}

// Once the current change is complete, as schedulePiecesSync. Always sent, not only when the value
// differs from the last one: some of what movableColor() reads changes without a signal, so an
// "unchanged" could hide a change that a piece made in between has seen.
void ChessConnector::scheduleMovableColorChanged()
{
	if (_movableColorPosted)
		return;
	_movableColorPosted = true;
	QMetaObject::invokeMethod(this, [this] {
		_movableColorPosted = false;
		emit movableColorChanged();
	}, Qt::QueuedConnection);
}

// Not in a two-player game: both sides sit at this board and move in turn.
bool ChessConnector::canPremove() const
{
	if (_player || reviewMode() || _promotionPending || _gameOver)
		return false;
	if (!isOnlineGame() && !_wasVsComputer)
		return false;
	return _game->IsWhiteMove() != _config.playerPlaysWhite;
}

bool ChessConnector::isPlayerPiece(int square) const
{
	const auto own = _config.playerPlaysWhite ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
	return 0 <= square && square < 64 && _game->GetPieceAt(square).Color == own;
}

void ChessConnector::setPremove(int from, int to)
{
	if (_premoveFrom == from && _premoveTo == to)
		return;
	_premoveFrom = from;
	_premoveTo = to;
	emit premoveChanged();
}

void ChessConnector::cancelPremove()
{
	_premoveTimer.stop();
	setPremove(-1, -1);
	if (_premoveDots)
		clearPossibleMoves();
}

// Like Lichess: the premove is played as soon as the opponent's move is there, without waiting for
// its slide (on a clock that time counts, LI-06). Queued after the opponent's move's pieces sync
// (posted to this object before it, so it runs first): its piece starts sliding before ours does.
void ChessConnector::opponentMoveShown()
{
	if (_premoveFrom >= 0)
		QMetaObject::invokeMethod(this, &ChessConnector::playPremove, Qt::QueuedConnection);
	else
		refreshSelection();
}

void ChessConnector::playPremove()
{
	const int from = _premoveFrom;
	const int to = _premoveTo;
	if (from < 0 || reviewMode()) // reviewing: it waits for the live position (reviewLast)
		return;
	if (!canPlayerMove()) {
		if (!canPremove()) // e.g. the opponent's move ended the game
			cancelPremove();
		return;            // not our turn yet: it waits for the next move
	}
	setPremove(-1, -1);
	const int target = moveTarget(from, to); // a Chess960 castling premoved onto the king's square: onto its rook
	if (target < 0) {
		qDebug() << "Premove" << from << "->" << to << "isn't legal any more: dropped";
		refreshSelection(); // dropped silently, as on Lichess
		return;
	}
	clearPossibleMoves();
	// Lichess's premove promotes to a queen: there is no time to ask.
	makeMove(from, target, _game->IsPromotion(from, target) ? Chess::QUEEN : Chess::EMPTY);
}

void ChessConnector::refreshSelection()
{
	const int square = _selectedSquare;
	if (square < 0)
		return;
	clearPossibleMoves();
	figureSelected(square);
}

void ChessConnector::clearPossibleMoves()
{
	// Already clear (a review step, a move without a selection): no signal, so the 64 dots aren't
	// evaluated again for nothing (BL-11).
	if (_selectedSquare < 0 && !_premoveDots
			&& std::all_of(_possibleMoves.cbegin(), _possibleMoves.cend(), [](const QString& m) { return m == EmptyFlag; }))
		return;
	ClearBoard(_possibleMoves);
	_selectedSquare = -1;
	_premoveDots = false;
	FrameTraceScope trace("move dots cleared");
	emit PossibleMovesChanged();
}

// During the opponent's turn the clicks pick a premove instead: our piece shows where it may go
// (a pending premove stays until another one is picked), a dot sets it, any other square cancels it.
// A click on our own piece always selects it, also on a dot: a recapture premove is dragged there.
void ChessConnector::figureSelected(int index)
{
	const bool premove = !canPlayerMove() && canPremove();
	if ((!premove && !canPlayerMove()) || index < 0 || index >= 64)
		return;

	//find possible moves for the position and notify IU
	auto pmString = _possibleMoves[index];
	// The dots and the selection as they were: a click that changes neither (an empty square with
	// nothing selected) doesn't signal (BL-11).
	const QStringList dotsBefore = _possibleMoves;
	const int selectedBefore = _selectedSquare;
	const bool premoveDotsBefore = _premoveDots;

	auto selected = pmString == EmptyFlag
		? -1
		: pmString.toInt();

	ClearBoard(_possibleMoves);
	_selectedSquare = -1;
	_premoveDots = false;
	if (selected != -1 && premove && (!isPlayerPiece(index) || isChess960Castling(selected, index)))
	{
		setPremove(selected, index);
	}
	else if (selected != -1)
	{
		const int target = moveTarget(selected, index);
		makeMove(BoardPosition(selected), BoardPosition(target < 0 ? index : target));
	}
	else if (premove)
	{
		if (isPlayerPiece(index)) {
			for (auto to : _game->GetPremoveTargets(index))
				_possibleMoves[to] = QString::number(index);
			_selectedSquare = index;
			_premoveDots = true;
		}
		else {
			setPremove(-1, -1);
		}
	}
	else
	{
		// A dot wherever a click plays a move (Chess960: also the king's castling square, moveTargets).
		for (const auto& [square, target] : moveTargets(index))
			_possibleMoves[square] = QString::number(index);
		const auto side = _game->IsWhiteMove() ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
		if (_game->GetPieceAt(index).Color == side)
			_selectedSquare = index;
	}

	if (_possibleMoves == dotsBefore && _selectedSquare == selectedBefore && _premoveDots == premoveDotsBefore)
		return;
	FrameTraceScope trace("move dots");
	emit PossibleMovesChanged();
}

bool ChessConnector::movePiece(int from, int to)
{
	// A premove: the piece goes back to its square and the two squares show the move; a drop
	// anywhere else cancels the premove.
	if (!canPlayerMove() && canPremove()) {
		std::vector<Chess::BoardPosition> targets;
		if (isPlayerPiece(from))
			targets = _game->GetPremoveTargets(from);
		const bool target = std::find(targets.begin(), targets.end(), to) != targets.end();
		clearPossibleMoves();
		setPremove(target ? from : -1, target ? to : -1);
		return false;
	}

	const int target = canPlayerMove() ? moveTarget(from, to) : -1;
	clearPossibleMoves();
	if (target >= 0)
		makeMove(from, target);
	return target >= 0;
}

void ChessConnector::pawnPromote(int index, const QString& piece)
{
	if (!_promotionPending)
		return; // e.g. a second click on the promotion dialog

	_promotionPending = false;
	auto promotedPiece = Piece::Parse(piece.toStdString());
	_onPawnPromotedCallback({ (BoardPosition)index, promotedPiece });

	qDebug() << "Pawn promoted at " << index << " to "
		<< piece;

	// The move is only complete now; the history shows the chosen piece (c8=Q).
	appendMoveToHistory();
	// Lichess's list changed while the piece was chosen (e.g. a takeback accepted): the move isn't
	// sent, the list replaces it.
	if (_listAfterPromotion) {
		const auto [moves, refused] = *std::exchange(_listAfterPromotion, std::nullopt);
		onOnlineMoveListReplaced(moves, refused);
		return;
	}
	onHumanMoveDone();
}

// Everything that needs the final move: counters, the online opponent, the engine's reply.
void ChessConnector::onHumanMoveDone()
{
	EmitMoveCountUpdates();
	_gate->playerMoveShown(); // the player's move is on the board: the robot's answer waits for it
	moveOnBoard();
	updateRecord();

	if (!_onlineGameId.isEmpty() && _onlineClient) {
		const auto& rec = _game->GetGameRecord();
		if (!rec.empty())
			_onlineClient->postMove(_onlineGameId,
				QString::fromStdString(rec.back().ToUciString()), _gameOver); // a mate: sent even if the player leaves
	}

	if (_robot->isRunning() && !_gameOver && _engineAutoPlay)
		askRobot();
}

// The result card's words for a draw; "" for none.
static QString drawText(DrawReason reason)
{
	switch (reason) {
	case DrawReason::Stalemate:  return QStringLiteral("Draw by stalemate");
	case DrawReason::Material:   return QStringLiteral("Draw: not enough pieces to checkmate");
	case DrawReason::Repetition: return QStringLiteral("Draw by repetition");
	case DrawReason::FiftyMoves: return QStringLiteral("Draw by the 50-move rule");
	case DrawReason::None:       break;
	}
	return {};
}

// Before the robot is asked: its clock runs while it thinks. A Lichess game: our move switches the
// clock at once, and Lichess's next state brings the exact times.
void ChessConnector::moveOnBoard()
{
	if (_gameOver)
		return;
	// Game only reports a mate. A draw ends a local game by itself (CE-02: nobody has to claim it); the server
	// ends an online one.
	if (!isOnlineGame()) {
		if (const QString draw = drawText(_game->FindDraw()); !draw.isEmpty()) {
			recordResult(0);
			setResult(QStringLiteral("1/2-1/2 ") + draw, draw);
			return;
		}
	}
	_clock->moveMade(!_game->IsWhiteMove(), clockPly());
}

QStringList& ChessConnector::PossibleMoves()
{
	return _possibleMoves;
}

void ChessConnector::setPossibleMoves(const QStringList& moves)
{
	_possibleMoves = moves;
	emit PossibleMovesChanged();
}

// BL-21: worked out from the dots when QML reads it (once per change): a dot's square holds the moving
// piece's square. A capture is a piece of the other side on the target, except straight ahead of a
// pawn (a premove may push onto a piece that should move away first: a pawn never takes there); or,
// for a legal move (not a premove: its pawn may take whatever stands there then), a pawn going aside
// onto an empty square: en passant. A Chess960 king onto its own rook castles: not a capture.
QList<bool> ChessConnector::captureSquares() const
{
	QList<bool> captures(64, false);
	for (int to = 0; to < 64 && to < _possibleMoves.size(); ++to) {
		if (_possibleMoves[to] == EmptyFlag)
			continue;
		bool ok = false;
		const int from = _possibleMoves[to].toInt(&ok);
		if (!ok || from < 0 || from >= 64)
			continue;
		const Piece mover = _game->GetPieceAt(from);
		const Piece target = _game->GetPieceAt(to);
		const bool pawnAside = mover.Type == Chess::PAWN && from % 8 != to % 8;
		if (!target.IsEmpty())
			captures[to] = target.Color != mover.Color && (mover.Type != Chess::PAWN || pawnAside);
		else
			captures[to] = !_premoveDots && pawnAside;
	}
	return captures;
}

namespace {
	static const char pieceCodes[] = " nbrqkp";
	// "N" for a white knight, "n" for a black one: the piece image keys QML uses.
	QString pieceKey(Chess::PieceTypes type, Chess::PieceColors color) {
		const QChar code(pieceCodes[type]);
		return color == Chess::PieceColors::Light ? QString(code.toUpper()) : QString(code);
	}

	// From the game's own start position (a Chess960 one too, LI-01A).
	static std::shared_ptr<Chess::Game> replayHistory(const Chess::MovesHistory& history, int count,
	                                                  const Chess::StartPosition& start) {
		auto game = std::make_shared<Chess::Game>();
		game->Restart(true, start);
		for (int i = 0; i < count && i < (int)history.size(); ++i)
			game->DoMove(history[i].ToMove());
		return game;
	}
}

// The game whose position is on the board: a saved game's replay up to the shown move, a replay
// up to the reviewed move, or the game itself.
std::shared_ptr<Chess::Game> ChessConnector::shownGame() const
{
	if (_player)
		return replayHistory(_player->GetHistory(), _player->GetPointer(), _game->GetStartPosition());
	if (reviewMode())
		return replayHistory(_game->GetGameRecord(), _reviewIndex, _game->GetStartPosition());
	return _game;
}

// A move changes the board square by square (castling: four Place() calls, a takeback of two
// moves: more), so Pieces is compared with the position once, when the change is complete.
void ChessConnector::schedulePiecesSync()
{
	if (_piecesSyncPosted)
		return;
	_piecesSyncPosted = true;
	QMetaObject::invokeMethod(this, [this] {
		_piecesSyncPosted = false;
		FrameTraceScope trace("pieces sync");
		if (_piecesAnew) {
			_piecesAnew = false;
			_pieces->reset(shownGame()->GetCurrentBoard());
		}
		else
			_pieces->sync(shownGame()->GetCurrentBoard());
	}, Qt::QueuedConnection);
}

void ChessConnector::EmitMoveCountUpdates(bool emitHistoryChanged)
{
	FrameTraceScope trace("after-move signals");
	emit moveCountChanged();
	emit IsWhiteMoveChanged();
	updateClaimTurn();
	emit firstMoveSecondsChanged(); // shown only while the board is at its ply (LI-26)
	emit lastMoveChanged();
	if (emitHistoryChanged)
		emit moveHistoryChanged();
	emit reviewStateChanged(); // also capturedChanged (constructor)
	emit canOfferDrawChanged();
}

void ChessConnector::resetMoveHistoryCache() {
	_sanCache.clear();
	_moveList->show(_sanCache);
}

const Chess::MovesHistory& ChessConnector::shownHistory() const
{
	return _player ? _player->GetHistory() : _game->GetGameRecord();
}

// After undo, load or several moves at once: Game::FormatHistorySan replays the game.
void ChessConnector::buildFullHistoryCache() {
	_sanCache = Chess::Game::FormatHistorySan(shownHistory(), _game->GetStartPosition());
	_moveList->show(_sanCache);
}

// After one move of the live game: only that move, with the game's own mate state.
void ChessConnector::appendMoveToHistory() {
	const auto& rec = _game->GetGameRecord();
	if (_player || rec.size() != _sanCache.size() + 1) {
		buildFullHistoryCache();
		return;
	}
	_sanCache.push_back(Chess::FormatMoveSan(rec.back(), _game->GetCurrentBoard(), _game->IsCheckMate()));
	_moveList->show(_sanCache);
}

QString ChessConnector::shownMove() const
{
	const int ply = shownPly();
	if (ply <= 0 || ply > (int)_sanCache.size())
		return {};
	return QStringLiteral("%1%2%3").arg((ply + 1) / 2)
		.arg(ply % 2 == 1 ? QStringLiteral(". ") : QStringLiteral("\u2026 "))
		.arg(QString::fromStdString(_sanCache[ply - 1]));
}

int ChessConnector::shownPly() const
{
	if (_player) return _player->GetPointer();
	return reviewMode() ? _reviewIndex : (int)_game->GetGameRecord().size();
}

// The game on the board as PGN; a kept game shown as a replay is written from its record (the robot's
// level, the clock), the same as from its card.
QJsonObject ChessConnector::broadcastState() const
{
	if (isOnlineGame() && _gameResult.isEmpty())
		return { { "onBoard", true }, { "hidden", true } };
	if (!inGame())
		return { { "onBoard", false } };

	const bool replay = _gameMode == QLatin1String("replay");
	const auto game = replay ? shownGame() : _game;
	const Chess::MovesHistory history = shownHistory();
	const int ply = replay ? shownPly() : (int)history.size();
	const auto square = [](int position) {
		return QStringLiteral("%1%2").arg(QChar('a' + position % 8)).arg(position / 8 + 1);
	};

	QJsonArray san, uci, lastMove;
	for (const std::string& move : _sanCache)
		san.append(QString::fromStdString(move));
	for (const auto& move : history)
		uci.append(QString::fromStdString(move.ToUciString()));
	if (ply > 0 && ply <= (int)history.size())
		lastMove = { square((int)history[ply - 1].From.Position), square((int)history[ply - 1].To.Position) };

	QJsonObject state{
		{ "onBoard", true },
		{ "white", sideName(true) }, { "black", sideName(false) },
		{ "blackBelow", !_config.playerPlaysWhite },
		{ "fen", QString::fromStdString(game->MakeFen()) },
		{ "turn", game->IsWhiteMove() ? "white" : "black" },
		{ "lastMove", lastMove }, { "moves", san }, { "uci", uci }, { "ply", ply },
		{ "pgn", boardPgn().text() },
	};
	if (game->IsInCheck()) {
		const auto side = game->IsWhiteMove() ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
		for (int i = 0; i < 64; ++i)
			if (const auto piece = game->GetPieceAt(i); piece.Type == Chess::KING && piece.Color == side)
				state.insert("check", square(i));
	}
	if (replay)
		state.insert("replay", true);
	else if (!_gameResult.isEmpty()) {
		state.insert("result", _gameResult.section(' ', 0, 0));
		state.insert("resultText", _resultText);
		if (_flaggedKing >= 0)
			state.insert("flaggedKing", square(_flaggedKing));
	}
	if (_clock->enabled() && !replay)
		state.insert("clock", QJsonObject{
			{ "whiteMs", _clock->remainingMs(true) }, { "blackMs", _clock->remainingMs(false) },
			{ "running", _clock->whiteRunning() ? "white" : _clock->blackRunning() ? "black" : "" },
		});
	return state;
}

GamePgn ChessConnector::boardPgn() const
{
	if (_gameMode == QLatin1String("replay") && _library) {
		if (const auto rec = _unkeptGame ? _unkeptGame : _library->find(_recordId)) // LI-15: a server's game, not kept
			if (auto pgn = GamePgn::ofRecord(*rec, playerName()))
				return *pgn;
	}
	GamePgn pgn(sideName(true), sideName(false), _sanCache);
	pgn.setStartPosition(_game->GetStartPosition());
	pgn.setDate(_gameDate); // unknown ("????.??.??") only for a game begun elsewhere
	pgn.setResult(_gameMode == QLatin1String("replay") ? _replayResult : _gameResult.section(' ', 0, 0));
	if (isOnlineGame())
		pgn.setOnlineGame(onlineGameUrl());
	else if (_gameMode == QLatin1String("computer")) {
		if (_robot->gameCharacter().isNone())
			pgn.setRobot(_robot->level(), !_config.playerPlaysWhite, _robot->engines());
		else
			pgn.setCharacter(_robot->gameCharacter(), !_config.playerPlaysWhite, _robot->engines());
		if (const auto rec = _library ? _library->find(_recordId) : std::nullopt; rec && rec->rated)
			pgn.setPlayerElo(rec->ratingBefore, _config.playerPlaysWhite);
		pgn.setTimeControl(_clockLimitSec, _clockIncSec);
	}
	else if (_robotsGame) {
		pgn.setRobots(_whiteRobot->side(), _robot->side());
		pgn.setTimeControl(_clockLimitSec, _clockIncSec);
	}
	else if (_gameMode == QLatin1String("local")) {
		pgn.setTwoPlayers();
		pgn.setTimeControl(_clockLimitSec, _clockIncSec);
	}
	return pgn;
}

// A kept game (gameId) or the game on the board ("").
std::optional<GamePgn> ChessConnector::pgnOf(const QString& gameId) const
{
	if (gameId.isEmpty())
		return boardPgn();
	const auto rec = _library ? _library->find(gameId) : std::nullopt;
	if (!rec)
		return std::nullopt;
	return GamePgn::ofRecord(*rec, playerName());
}

QString ChessConnector::pgn(const QString& gameId) const
{
	const auto pgn = pgnOf(gameId);
	return pgn ? pgn->text() : QString();
}

QString ChessConnector::pgnFileName(const QString& gameId) const
{
	const auto pgn = pgnOf(gameId);
	return pgn ? pgn->fileName() : QStringLiteral("game.pgn");
}

void ChessConnector::copyPgn()
{
	QGuiApplication::clipboard()->setText(pgn());
	emit pgnCopied();
}

void ChessConnector::exportPgn(const QUrl& file, const QString& gameId)
{
	const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
	const QString text = pgn(gameId);
	QSaveFile out(path);
	const bool ok = file.isLocalFile() && !text.isEmpty()
		&& out.open(QIODevice::WriteOnly | QIODevice::Text)
		&& out.write(text.toUtf8()) >= 0
		&& out.commit();
	if (!ok)
		qDebug() << "exportPgn: can't write" << path << (text.isEmpty() ? QStringLiteral("no such game") : out.errorString());
	emit pgnExported(ok, QDir::toNativeSeparators(path));
}

void ChessConnector::setResult(const QString& result, const QString& text)
{
	_gameResult = result;
	_resultText = text;
	if (!result.isEmpty()) {
		_gameOver = true;
		_clock->pause();      // the times stay on the cards
		clearPossibleMoves(); // drop move highlights of a selected piece
		cancelPremove();
		setPendingOffer({});
		setOpponentGone(false);
		_firstMove->stop();
		if (_robotsGame) // no takeback asks them again: their engines go (two of them hold memory)
			stopSeats();
	}
	emit gameResultChanged();
	if (!result.isEmpty())
		updateRecord(); // finished: the result and when
}

void ChessConnector::setPendingOffer(const QString& offer)
{
	if (_pendingOffer == offer) return;
	_pendingOffer = offer;
	emit pendingOfferChanged();
}

void ChessConnector::setReconnecting(bool reconnecting)
{
	if (_reconnecting == reconnecting)
		return;
	_reconnecting = reconnecting;
	emit reconnectingChanged();
}

// LI-06: OnlineClient reconnects on its own. Our board keeps the game meanwhile: the player may
// move (the move is posted; the resync tells whether it arrived), and the clock goes on, as on Lichess.
void ChessConnector::onOnlineConnectionChanged(bool connected)
{
	if (!isOnlineGame())
		return;
	setReconnecting(!connected);
	if (connected)
		emit reconnected();
}

void ChessConnector::setOpponentGone(bool gone, int claimWinInSeconds)
{
	updateClaimTurn();
	_claimWin->setGone(gone, claimWinInSeconds);
}

void ChessConnector::updateClaimTurn()
{
	_claimWin->setOpponentToMove(_game->IsWhiteMove() != _config.playerPlaysWhite);
}

void ChessConnector::setGameMode(const QString& mode, const QString& opponentName, const QString& opponentUserId)
{
	_gameMode = mode;
	_opponentName = opponentName;
	_opponentUserId = opponentUserId;
	emit gameInfoChanged(); // also when only the opponent changed: the title shows it
}

// Statistics of every profile that played: vs Robot by level or character, two players by opponent (both
// profiles get the game; a Guest only counts for the profile), Lichess. Once per game: undo after
// mate resumes the game, and a second mate must not count again.
void ChessConnector::recordResult(int whiteScore)
{
	if (_robotsGame) // BL-52: nobody played
		return;
	if (!_userManager || _resultRecorded || _gameMode == QLatin1String("replay") || _gameMode.isEmpty())
		return;
	_resultRecorded = true;
	const QString me = _userManager->activeUserId();
	const int myScore = _config.playerPlaysWhite ? whiteScore : -whiteScore;
	if (_gameMode == QLatin1String("computer") && !_robot->gameCharacter().isNone()) { // BL-54
		_userManager->recordResult(me, myScore, UserManager::characterKey(_robot->gameCharacter().id()), _robot->gameCharacter().name());
	} else if (_gameMode == QLatin1String("computer")) {
		_userManager->recordResult(me, myScore, UserManager::computerKey(_robot->level()), QStringLiteral("Robot"));
	} else if (_gameMode == QLatin1String("online")) {
		_userManager->recordResult(me, myScore, _onlineClient->server().id(), _onlineClient->server().name()); // "lichess"
	} else if (_opponentUserId.isEmpty()) {
		_userManager->recordResult(me, myScore, QStringLiteral("guest"), QStringLiteral("Guest"));
	} else {
		_userManager->recordResult(me, myScore, UserManager::userKey(_opponentUserId), _opponentName);
		_userManager->recordResult(_opponentUserId, -myScore, UserManager::userKey(me), playerName());
	}
}

QString ChessConnector::playerName() const
{
	const QString name = _userManager ? _userManager->activeUserName() : QString();
	return name.isEmpty() ? QStringLiteral("You") : name;
}

QString ChessConnector::sideName(bool white) const
{
	if (_robotsGame || _replayRobots) {
		const QString whiteName = (_robotsGame ? _whiteRobot->side() : _replayRobots->first).name();
		const QString blackName = (_robotsGame ? _robot->side() : _replayRobots->second).name();
		// Merlin against Merlin: which one is thinking, or won, is told by the colour.
		const QString color = whiteName != blackName ? QString() : white ? QStringLiteral(" (White)") : QStringLiteral(" (Black)");
		return (white ? whiteName : blackName) + color;
	}
	return white == _config.playerPlaysWhite ? shownPlayerName() : _opponentName;
}

// The source has no /utf-8: non-ASCII characters only as \u escapes in u"" (QStringLiteral) strings.
static const QString Dot = QStringLiteral(" \u00B7 ");

// LI-07: a Lichess game shows the Lichess players (the result, the title and the messages name them too).
QString ChessConnector::shownPlayerName() const
{
	if (lichessPlayersShown() && !_lichessMe.name().isEmpty())
		return _lichessMe.name();
	if (_robotsGame || _replayRobots) // White is at the bottom
		return sideName(_config.playerPlaysWhite);
	return playerName();
}

QString ChessConnector::playerTitle() const
{
	return lichessPlayersShown() ? _lichessMe.title() : QString();
}

QString ChessConnector::opponentTitle() const
{
	return lichessPlayersShown() ? _lichessOpponent.title() : QString();
}

// The player's profile stays visible beside the Lichess name: "Ninja", Dot, "1523?".
QString ChessConnector::playerDetail() const
{
	if (!lichessPlayersShown())
		return {};
	QStringList parts;
	const QString profile = playerName();
	if (profile.compare(shownPlayerName(), Qt::CaseInsensitive) != 0)
		parts << profile;
	if (const QString rating = _lichessMe.ratingText(); !rating.isEmpty())
		parts << rating;
	return parts.join(Dot);
}

QString ChessConnector::opponentDetail() const
{
	return lichessPlayersShown() ? _lichessOpponent.ratingText() : QString();
}

QString ChessConnector::playerFlair() const
{
	return lichessPlayersShown() ? _lichessMe.flairUrl() : QString();
}

QVariantMap ChessConnector::playerRatingChange() const
{
	if (!lichessPlayersShown() || !_lichessMe.hasRatingDiff() || _lichessMe.rating() <= 0)
		return {};
	return { { QStringLiteral("rating"), _lichessMe.rating() + _lichessMe.ratingDiff() },
	         { QStringLiteral("diff"),   _lichessMe.ratingDiff() } };
}

QString ChessConnector::onlineGameUrl() const
{
	if (isOnlineGame())
		return _onlineGameId.isEmpty() || !_onlineClient ? QString() : _onlineClient->server().gameUrl(_onlineGameId);
	return _keptOnlineGame.url();
}

QString ChessConnector::onlineGameHost() const
{
	return OnlineGameInfo::hostOf(onlineGameUrl());
}

// A kept game may be from another address than the one its server is at now: the name there is someone else's.
QString ChessConnector::opponentProfileUrl() const
{
	const OnlineServer* server = gameServer();
	if (!server || !_lichessOpponent.hasProfile() || onlineGameHost() != server->webHost())
		return {};
	return server->profileUrl(_lichessOpponent.name());
}

OnlineServer* ChessConnector::gameServer() const
{
	if (!_onlineClient)
		return nullptr;
	if (isOnlineGame() || _keptOnlineGame.server() == _onlineClient->server().id())
		return _onlineClient->serverObject();
	return nullptr;
}

// LI-11: the flairs of the game's players came after its start (OnlineClient asks /api/users): the
// opponent's is their avatar, the player's shows after their name.
void ChessConnector::onOnlinePlayersChanged()
{
	if (!isOnlineGame() || _onlineGameId != _onlineClient->currentGameId())
		return;
	_lichessMe       = _onlineClient->gamePlayer(_config.playerPlaysWhite);
	_lichessOpponent = _onlineClient->gamePlayer(!_config.playerPlaysWhite);
	if (_avatarProvider)
		_avatarProvider->setOpponentOnline(_lichessOpponent.flairUrl());
	emit gameInfoChanged();
}

static QString vsRobotTitle(int level)
{
	return QStringLiteral("vs Robot") + Dot + QStringLiteral("Level %1").arg(level);
}

QVariantMap ChessConnector::character() const
{
	return _gameMode == QLatin1String("computer") && _robot->character() ? _robot->character()->toVariant() : QVariantMap{};
}

QString ChessConnector::gameTitle() const
{
	QString title;
	if (_gameMode == QLatin1String("computer"))
		title = _robot->character() ? QStringLiteral("vs ") + _robot->character()->name() : vsRobotTitle(_robot->level());
	else if (_gameMode == QLatin1String("online"))
		title = (_onlineClient ? _onlineClient->server().name() + Dot : QString()) + QStringLiteral("vs ")
			+ (opponentTitle().isEmpty() ? QString() : opponentTitle() + QLatin1Char(' ')) + _opponentName;
	else if (_gameMode == QLatin1String("replay"))
		title = (_keptOnlineGame.isEmpty() ? QString() : _keptOnlineGame.serverName() + Dot) // LI-14
			+ sideName(true) + QStringLiteral(" vs ") + sideName(false)
			+ (_gameDate.isValid() ? Dot + _gameDate.toString(QStringLiteral("d MMM yyyy")) : QString());
	else if (_gameMode == QLatin1String("local") || _robotsGame)
		title = sideName(true) + QStringLiteral(" vs ") + sideName(false);
	else
		return {};
	// LI-01A: a Chess960 game names its position, as lichess.org does ("Chess960 #518" too)
	return chess960() ? title + Dot + QStringLiteral("Chess960 #%1").arg(startPositionNumber()) : title;
}

// BL-17/BL-19: the one unfinished game, local (the library) or on Lichess, starts at once.
bool ChessConnector::continueOnlyGame()
{
	const QList<GameRecord> local = _library ? _library->unfinished() : QList<GameRecord>{};
	// Before a server's games have ever come, the list shows the local games at once and the online
	// ones when they come. Once they have, a refresh in flight (and there are several in the first
	// seconds after a start) doesn't make the last list wrong: decide on it (BL-24). LI-21: every server's; one
	// whose list failed (unreachable) counts as none, so it doesn't keep Continue from the only game.
	const QList<OnlineClient*> clients = _onlineHub ? _onlineHub->clients() : QList<OnlineClient*>{};
	for (const OnlineClient* client : clients) {
		if (_userManager && _userManager->accountConnected(client->server().id()) && !client->ongoingGamesLoaded()
		    && client->ongoingGamesError().isEmpty()) {
			qDebug() << "ChessConnector: Continue opens the list | local:" << local.size() << "|" << client->server().id()
			         << "games not loaded yet";
			return false;
		}
	}
	const QVariantList online = _onlineHub ? _onlineHub->ongoingGames() : QVariantList{};
	if (local.size() == 1 && online.isEmpty()) {
		if (const auto gone = goneRobot(local.first())) {
			askContinueWithoutEngine(local.first(), *gone); // handled: the window asks (BL-06 step 3)
			return true;
		}
		return continueGame(local.first().id);
	}
	if (local.isEmpty() && online.size() == 1 && online.first().toMap().value(QStringLiteral("canPlayHere")).toBool()) {
		const QVariantMap game = online.first().toMap();
		return continueOnlineGame(game.value(QStringLiteral("gameId")).toString(), game.value(QStringLiteral("server")).toString());
	}
	qDebug() << "ChessConnector: Continue opens the list | local:" << local.size() << "| online:" << online.size()
	         << (_onlineHub && _onlineHub->ongoingGamesLoading() ? "(refreshing)" : "");
	return false;
}

bool ChessConnector::continueOnlineGame(const QString& gameId, const QString& serverId)
{
	if (gameId.isEmpty() || !useOnlineServer(serverId) || !onlineAccountConnected())
		return false;
	_onlineStartUserId = _userManager->activeUserId();
	_startTiming.begin(QStringLiteral("continue on Lichess"));
	_onlineClient->rejoinGame(gameId);
	return true;
}

void ChessConnector::cancelOnlineStart()
{
	_startTiming.cancel();
	if (startingOnlineGame() || !acceptingChallengeId().isEmpty())
		_onlineClient->stopStream(); // no game is on yet: nothing else is lost
}

void ChessConnector::checkOnlineStart()
{
	if ((startingOnlineGame() || !acceptingChallengeId().isEmpty())
		&& (!_userManager->isLoggedIn() || _userManager->activeUserId() != _onlineStartUserId || !onlineAccountConnected()))
		cancelOnlineStart();
}

bool ChessConnector::onlineAccountConnected() const
{
	return _onlineClient && _userManager && _userManager->accountConnected(_onlineClient->server().id());
}

bool ChessConnector::useOnlineServer(const QString& serverId)
{
	if (serverId.isEmpty() || (_onlineClient && _onlineClient->server().id() == serverId))
		return true;
	if (!_onlineHub || !_onlineHub->client(serverId) || !_userManager || !_userManager->accountConnected(serverId))
		return false;
	// An online game on the board, even finished (its rematch, its server's page), or a start under way here
	// stays with the current client: never two starts, nor a game whose client isn't current (review of #282).
	if (isOnlineGame() || startingOnlineGame() || !acceptingChallengeId().isEmpty()) {
		qWarning() << "ChessConnector:" << serverId << "not made current: a game or a start on"
		           << (_onlineClient ? _onlineClient->server().id() : QString());
		return false;
	}
	_onlineHub->setCurrent(serverId); // onOnlineCurrentChanged: _onlineClient, the account (UserManager) follow
	return _onlineClient == _onlineHub->client(serverId);
}

void ChessConnector::flagKing(bool white)
{
	const auto color = white ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
	for (int i = 0; i < 64; ++i) {
		const auto piece = _game->GetPieceAt(i);
		if (piece.Type == Chess::KING && piece.Color == color) {
			setFlaggedKing(i);
			return;
		}
	}
}

void ChessConnector::setFlaggedKing(int square)
{
	if (_flaggedKing == square) return;
	_flaggedKing = square;
	emit flaggedKingChanged();
}

int ChessConnector::lastMoveFrom() const
{
	const auto& rec = _game->GetGameRecord();
	if (reviewMode())
		return (_reviewIndex == 0 || rec.empty()) ? -1 : (int)rec[_reviewIndex - 1].From.Position;
	return rec.empty() ? -1 : (int)rec.back().From.Position;
}

int ChessConnector::lastMoveTo() const
{
	const auto& rec = _game->GetGameRecord();
	if (reviewMode())
		return (_reviewIndex == 0 || rec.empty()) ? -1 : (int)rec[_reviewIndex - 1].To.Position;
	return rec.empty() ? -1 : (int)rec.back().To.Position;
}

// Up to the position on the board (while reviewing, the reviewed one), in value order P N B R Q.
QStringList ChessConnector::capturedPieces(Chess::PieceColors capturedColor) const
{
	static const std::vector<Chess::PieceTypes> order = { Chess::PAWN, Chess::KNIGHT, Chess::BISHOP, Chess::ROOK, Chess::QUEEN };
	const auto& rec = _game->GetGameRecord();
	const int count = reviewMode() ? std::min(_reviewIndex, (int)rec.size()) : (int)rec.size();
	std::vector<int> taken(Chess::EPC_MAX, 0);
	for (int i = 0; i < count; ++i) {
		const auto piece = rec[i].CapturedPiece(); // also en passant
		if (piece.Color == capturedColor)
			++taken[piece.Type];
	}
	QStringList result;
	for (auto type : order)
		for (int n = 0; n < taken[type]; ++n)
			result << pieceKey(type, capturedColor);
	return result;
}

QStringList ChessConnector::capturedByDark() const
{
	return capturedPieces(Chess::PieceColors::Light);
}

QStringList ChessConnector::capturedByLight() const
{
	return capturedPieces(Chess::PieceColors::Dark);
}

// In the position on the board: live, reviewed, or a saved game's replay.
int ChessConnector::checkedKing() const
{
	const auto shown = shownGame();
	Chess::Game& game = *shown;
	if (!game.IsInCheck())
		return -1;
	const auto color = game.IsWhiteMove() ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
	for (int i = 0; i < 64; ++i) {
		const auto piece = game.GetPieceAt(i);
		if (piece.Type == Chess::KING && piece.Color == color)
			return i;
	}
	return -1;
}

int ChessConnector::materialBalance() const
{
	return Chess::MaterialBalance(shownGame()->GetCurrentBoard());
}

void ChessConnector::makeMove(int from, int to, Chess::PieceTypes promoteTo)
{
	// The player's own move (also in the moment the premove waits for the opponent's slide): a
	// pending premove was meant for the position before it.
	_premoveTimer.stop();
	setPremove(-1, -1);
	try
	{
		_game->DoMove(Move{ (BoardPosition)from, (BoardPosition)to, false, { promoteTo, PieceColors::Empty } });
	}
	catch (ChessException& ex)
	{
		qDebug() << "Exception caught moving [" << from << ", " << to << "]:" << ex.what();
		return;
	}

	// A pawn reaching the last rank waits for the player's piece choice; the rest
	// of the move handling runs from pawnPromote() so nobody sees "c7c8" without a piece.
	if (_promotionPending)
		return;

	appendMoveToHistory();
	onHumanMoveDone();
}

bool ChessConnector::isChess960Castling(int from, int to) const
{
	if (!chess960() || from < 0 || from >= 64 || to < 0 || to >= 64)
		return false;
	const auto king = _game->GetPieceAt(from);
	const auto rook = _game->GetPieceAt(to);
	return king.Type == Chess::KING && rook.Type == Chess::ROOK && rook.Color == king.Color;
}

std::map<int, int> ChessConnector::moveTargets(int from) const
{
	std::map<int, int> targets;
	if (from < 0 || from >= 64)
		return targets;
	const auto moves = _game->GetAllowedMoves(from);
	for (const auto& m : moves)
		targets[m.To] = m.To;
	// Chess960 (as lichess.org): the king's castling square castles too, when no move of its own goes
	// there (emplace keeps that one) and the king leaves its square.
	for (const auto& m : moves)
		if (isChess960Castling(from, m.To)) {
			const int kingTo = Chess::CastlingSquares::Of(BoardPosition(from), m.To).KingTo;
			if (kingTo != from)
				targets.emplace(kingTo, m.To);
		}
	return targets;
}

int ChessConnector::moveTarget(int from, int to) const
{
	const auto targets = moveTargets(from);
	const auto it = targets.find(to);
	return it == targets.end() ? -1 : it->second;
}

void ChessConnector::restartGame(const Chess::StartPosition& start)
{
	const bool changed = !(start == _game->GetStartPosition());
	_game->Restart(true, start);
	if (changed) {
		emit startPositionChanged();
		emit gameInfoChanged(); // the title names a Chess960 position
	}
}

bool ChessConnector::startOnlineGame(const QString& gameId, bool playingAsWhite, const Chess::StartPosition& start,
	const QStringList& joinedMoves)
{
	_clock->stop();
	stopRobot();
	_promotionPending = false;
	_player = nullptr;
	_reviewIndex = -1;
	_gameOver = false;
	if (!_gameResult.isEmpty()) setResult({}, {});
	setPendingOffer({});
	setOpponentGone(false);
	setReconnecting(false);
	_firstMove->stop(); // its state's expiration starts it (LI-26)
	_onlineRealTime = false; // until its clock says (onOnlineClockStarted)
	_engineAutoPlay = false;
	_onlineGameId = gameId;
	_drawOfferPly = -1;
	resetChat(); // LI-08: a fresh chat for this game
	if (_onlineClient)
		_chat->setPeople(_lichessMe.name(), _lichessOpponent.name(), _lichessOpponent.title(),
		                 _onlineClient->server().chatSystemUser(),
		                 playingAsWhite ? QStringLiteral("white") : QStringLiteral("black"));
	emit isOnlineGameChanged();
	_wasVsComputer = false;
	beginGame(true);

	_config.playerPlaysWhite = playingAsWhite;
	emit playerPlaysWhiteChanged();

	resetMoveHistoryCache();
	restartGame(start); // the joined moves and every move after are played from it
	bool allPlayed = true;
	if (joinedMoves.isEmpty()) {
		EmitMoveCountUpdates();
	} else {
		// BL-18: the position at once, without slides (also on a game page that is already open), sounds
		// or "Check": the page tells a check in the position it opens on (newGameStarted).
		_piecesAnew = true;
		allPlayed = playMoves(joinedMoves, false) == joinedMoves.size();
		// The board is busy for a moment, then idle: the page asks about a check or a result then,
		// also when it was open already.
		_gate->moveShown();
	}
	emit newGameStarted(false);

	if (_onlineClient) {
		connect(_onlineClient, &OnlineClient::opponentMoveReceived,
			this, &ChessConnector::onOnlineOpponentMoves,
			Qt::UniqueConnection);
		connect(_onlineClient, &OnlineClient::moveListReplaced,
			this, &ChessConnector::onOnlineMoveListReplaced,
			Qt::UniqueConnection);
	}
	return allPlayed;
}

void ChessConnector::onOnlineGameStarted(const QString& gameId, bool playingAsWhite,
	const QString& opponentName, const QString& opponentAvatar, const QStringList& moves,
	const QString& variant, const QString& startFen)
{
	_rematchChallengeId.clear(); // a game started: the challenge waits no more (its own game, or another)
	// LI-01A stage 2: standard or Chess960, from the position Lichess gives. Anything else (a link to a
	// Crazyhouse game, a challenge accepted on lichess.org) is refused before it replaces the game on
	// the board: a board out of step with Lichess can't be played move by move.
	std::optional<Chess::StartPosition> start;
	if (variant == QLatin1String("standard") && startFen.isEmpty())
		start = Chess::StartPosition();
	else if (variant == QLatin1String("chess960"))
		start = startFen.isEmpty() ? Chess::StartPosition::Chess960(Chess::StartPosition::StandardNumber) // "startpos": #518
		                           : Chess::StartPosition::FromFen(startFen.toStdString()); // #518 too: castles as Chess960
	if (!start) {
		qWarning() << "ChessConnector: Lichess game" << gameId << "can't be played here | variant:" << variant
		           << "| initialFen:" << startFen;
		_startTiming.cancel();
		const OnlineServer& server = _onlineClient->server();
		emit gameStartFailed(server.playsVariant(variant)
			? QStringLiteral("its start position isn't one Chess++ can play. Open it on %1.").arg(server.webHost())
			: QStringLiteral("it is %1, and Chess++ plays standard chess and Chess960. "
			                 "Open it on %2.").arg(OnlineClient::variantName(variant), server.webHost()));
		_onlineClient->stopStream(); // the game on the board (if any) stays as it was
		return;
	}
	// A Lichess game replaces a local game (BL-10: a challenge accepted during it): kept for
	// Continue, as when leaving it for Home.
	keepGameOnLeave();
	const QString opponent = opponentName.isEmpty() ? QStringLiteral("Anonymous") : opponentName;
	// BL-18: a game joined in progress (two moves or more: a rejoin) is on the board before setGameMode()
	// opens its page, so the first frame shows its position. Zero or one move: a new game, whose
	// opponent may have moved already: that move comes as the opponent's, through the gate (it slides,
	// with its sound, and plays a premove).
	const bool joined = moves.size() > 1;
	if (!_startTiming.running()) // started on Lichess's side: a challenge accepted there, a rematch
		_startTiming.begin(QStringLiteral("Lichess game"));
	_startTiming.step("Lichess"); // the answer's wait: the network
	// Already this game's mode and opponent while its moves are played: a mate among them is recorded
	// and told as this game's (setGameMode() below announces it).
	_gameMode = QStringLiteral("online");
	_opponentName = opponent;
	_opponentUserId.clear();
	_lichessMe       = _onlineClient->gamePlayer(playingAsWhite);
	_lichessOpponent = _onlineClient->gamePlayer(!playingAsWhite);
	_onlineGameFull  = _onlineClient->currentGameFull(); // LI-14: its record once it ends (a mate among the joined moves too)
	if (!startOnlineGame(gameId, playingAsWhite, *start, joined ? moves : QStringList{})) {
		emit gameStartFailed(QStringLiteral("%1 sent a move Chess++ can't play").arg(_onlineClient->server().name()));
		endGame(); // stops the stream; back where the player was (Home), not a board out of step with Lichess
		return;
	}
	// LI-11: a Lichess player: their flair once it comes (onOnlinePlayersChanged), until then (and without
	// one) the standard avatar, never one of the library's.
	Q_UNUSED(opponentAvatar); // Lichess sends none
	if (_avatarProvider)
		_avatarProvider->setOpponentOnline(_lichessOpponent.flairUrl());
	_startTiming.step("setup");
	setGameMode(QStringLiteral("online"), opponent);
	if (!joined && !moves.isEmpty())
		onOnlineOpponentMoves(moves.join(QLatin1Char(' ')));
}

void ChessConnector::onOnlineGameEnded(const QString& status, const QString& winner)
{
	if (!isOnlineGame())
		return; // not the game on the board: its result isn't this game's
	_chatEnded = true; // LI-08: the stream closes, the chat goes on: its end phrases, and a poll for the opponent's lines
	updateChatPoll();
	emit chatChanged();
	if (_onlineClient) {
		_onlineClient->stopStream();
		_onlineClient->watchForRematch();
	}
	// resignAndLeave(): leave once the result is in, after this signal (not inside it).
	if (_leaveAfterResign.isActive())
		_leaveAfterResign.start(0);

	// The game is over at once (no moves, offers or resignation any more), even if the opponent's
	// last move still waits in the gate: the result card waits for the board (GamePage).
	// Checkmate is already announced by the local game when the mating move arrives.
	if (status == QLatin1String("mate") && !_gameResult.isEmpty())
		return;

	const OnlineGameResult result(status, winner);
	const bool whiteWon = result.whiteWon();
	QString text;
	if (status == QLatin1String("aborted") && _firstMove->expired()) // LI-26: the side to move's first move
		text = QStringLiteral("Game aborted: %1 didn't move in time").arg(sideName(_firstMove->ply() % 2 == 0));
	else
		text = result.text(sideName(true), sideName(false));

	// Like Lichess: a red flag on the king of the side that gave up or ran out of time.
	if (result.loserKnown())
		flagKing(!whiteWon);

	// Counted as the game is kept (LI-14, keepOnlineGame): not aborted, and with a move played, so that
	// statistics rebuilt from the kept games are the same.
	if (status != QLatin1String("aborted") && plyCount() > 0)
		recordResult(result.hasWinner() ? (whiteWon ? 1 : -1) : 0);
	setResult(result.result(), text);
}

// LI-20: a rated online game's rating changes came after its end: the result card shows the player's
// (PlayerRatingChange) while the game is on the board, and its kept record has both (its PGN tags them),
// also when the player has left it already.
void ChessConnector::onOnlineRatingChanged(const QString& gameId, int whiteDiff, int blackDiff)
{
	if (isOnlineGame() && gameId == _onlineGameId) {
		const bool white = _config.playerPlaysWhite;
		_lichessMe.setRatingDiff(white ? whiteDiff : blackDiff);
		_lichessOpponent.setRatingDiff(white ? blackDiff : whiteDiff);
		emit gameInfoChanged();
	}
	if (!_library || !_onlineClient)
		return;
	const QString recordId = GameRecord::onlineRecordId(_onlineClient->server().id(), gameId);
	if (auto kept = _library->find(recordId)) {
		kept->online.setRatingDiffs(whiteDiff, blackDiff);
		_library->put(*kept);
	}
}

void ChessConnector::onOnlineOpponentGone(bool gone, int claimWinInSeconds)
{
	if (_gameOver && gone)
		return;
	setOpponentGone(gone, claimWinInSeconds);
}

void ChessConnector::onOnlineClockStarted(qint64 limitMs, qint64 incrementMs, bool correspondence)
{
	if (!isOnlineGame())
		return; // a Lichess game that isn't on the board (refused): the local game's clock stays its own
	_clock->setLowTimeSides(_config.playerPlaysWhite, !_config.playerPlaysWhite);
	// Real time: the opponent's reply isn't held for our move's slide and pause (up to 0.4 s of our
	// clock on Lichess, LI-06). Days per move: no hurry, the board shows one thing at a time.
	_gate->setHoldOnline(correspondence);
	_onlineRealTime = !correspondence;
	emit canAcceptChallengeChanged();
	if (correspondence)
		_clock->startCorrespondence(limitMs);
	else
		_clock->start(limitMs, incrementMs, false);
}

void ChessConnector::resignGame()
{
	if (!_onlineGameId.isEmpty() && _onlineClient) {
		// A game in which both sides haven't moved yet is aborted, as the Board API has it: lichess.org turns a resign
		// then into an abort, rookrelay refuses it ("Nobody has moved yet. Abort the game instead.", BL-47).
		if (_game->GetMoveCount() < 2)
			_onlineClient->abortGame(_onlineGameId);
		else
			_onlineClient->resign(_onlineGameId);
		return;
	}
	if (_gameOver || _robotsGame)
		return;
	// The robot's move would still be played after the resignation: resign once it lands.
	if (_robot->isThinking()) {
		_resignAfterEngineMove = true;
		return;
	}
	// vs Robot the human resigns. Two players on one device: the side to move resigns.
	const bool whiteResigns = _wasVsComputer ? _config.playerPlaysWhite : IsWhiteMove() == 1;
	endGameWithLoser(whiteResigns, whiteResigns ? QStringLiteral("0-1 Black won by resignation") : QStringLiteral("1-0 White won by resignation"),
		sideName(whiteResigns) + QStringLiteral(" resigned"));
}

void ChessConnector::endGameWithLoser(bool white, const QString& result, const QString& text)
{
	_gameOver = true;
	flagKing(white);
	recordResult(white ? -1 : 1);
	setResult(result, text);
	if (!_resuming)
		emit checkMateResult(white ? QStringLiteral("Black Won") : QStringLiteral("White Won"));
}

// Lichess's rule: the side out of time loses, unless the other side can't mate. Lichess ends its own
// games (GameClock doesn't flag there).
void ChessConnector::onClockFlagged(bool white)
{
	dropRobotAnswer(); // it comes too late
	// The piece was still being chosen: the move isn't finished, so it doesn't stand.
	if (_promotionPending) {
		_promotionPending = false;
		_game->UndoMove();
		emit pawnPromotionCancelled();
	}
	_gameOver = true;
	const QString outOfTime = sideName(white) + OutOfTimeText;
	if (!_game->GetCurrentBoard().CanMate(white ? PieceColors::Dark : PieceColors::Light)) {
		recordResult(0);
		setResult(QStringLiteral("1/2-1/2 Draw on time"), QStringLiteral("Draw: ") + outOfTime);
		return;
	}
	endGameWithLoser(white, white ? QStringLiteral("0-1 Black won on time") : QStringLiteral("1-0 White won on time"), outOfTime);
}

void ChessConnector::dropRobotAnswer()
{
	_gate->clear();
	_resignAfterEngineMove = false;
	_robot->dropAnswer();
	_whiteRobot->dropAnswer();
}

bool ChessConnector::canOfferDraw() const
{
	// Lichess's rule (its own button is disabled the same way): not before both sides moved,
	// and not again until 20 plies after our previous offer. Lichess ignores such an offer.
	// _drawOfferPly is unknown after a rejoin; Viger Chess tells its limit itself (LI-33).
	const int ply = _game->GetMoveCount();
	return isOnlineGame() && ply >= 2 && (_drawOfferPly < 0 || _drawOfferPly < ply - 20) && ply >= _drawFromPly;
}

void ChessConnector::setOfferLimits(int drawFromPly, bool takebackUsed)
{
	if (_drawFromPly != drawFromPly) {
		_drawFromPly = drawFromPly;
		emit canOfferDrawChanged();
	}
	if (_takebackUsed != takebackUsed) {
		_takebackUsed = takebackUsed;
		emit takebackUsedChanged();
	}
}

void ChessConnector::offerDraw()
{
	if (!canOfferDraw() || !_onlineClient)
		return;
	_onlineClient->offerDraw(_onlineGameId, true);
	_drawOfferPly = _game->GetMoveCount();
	emit canOfferDrawChanged();
}

void ChessConnector::claimVictory()
{
	if (canClaimVictory() && !_onlineGameId.isEmpty() && _onlineClient)
		_onlineClient->claimVictory(_onlineGameId);
}

void ChessConnector::respondDraw(bool accept)
{
	setPendingOffer({});
	if (!_onlineGameId.isEmpty() && _onlineClient)
		_onlineClient->offerDraw(_onlineGameId, accept);
}

void ChessConnector::requestTakeback()
{
	if (_takebackUsed) // the server would refuse it (Ctrl+Z; the button is disabled)
		return;
	if (!_onlineGameId.isEmpty() && _onlineClient)
		_onlineClient->requestTakeback(_onlineGameId, true);
	else if (!_clock->timeUp()) // a flag ends the game for good: the side out of time has nothing to go on with
		movePrev();
}

void ChessConnector::respondTakeback(bool accept)
{
	setPendingOffer({});
	if (!_onlineGameId.isEmpty() && _onlineClient)
		_onlineClient->requestTakeback(_onlineGameId, accept);
}

void ChessConnector::respondRematch(bool accept)
{
	setPendingOffer({});
	if (!_onlineClient)
		return;
	if (accept) {
		_startTiming.begin(QStringLiteral("rematch on Lichess"));
		_onlineClient->acceptRematch(); // the game starts through OnlineClient::gameStarted
	}
	else
		_onlineClient->declineRematch();
}

void ChessConnector::setUserManager(UserManager* um)
{
	_userManager = um;
	connect(_userManager, &UserManager::activeUserChanged, this, &ChessConnector::gameInfoChanged); // a renamed profile: the title
	// A rejoin belongs to the profile and the Lichess account that started it.
	connect(_userManager, &UserManager::activeUserChanged, this, &ChessConnector::checkOnlineStart);
	connect(_userManager, &UserManager::accountsChanged, this, &ChessConnector::checkOnlineStart);
}

void ChessConnector::setGameLibrary(GameLibrary* library)
{
	_library = library;
	_analyzer->setLibrary(library);
	if (_library)
		connect(_library, &GameLibrary::gamesChanged, this, &ChessConnector::refreshBoardAnalysis);
}

namespace {
	QString markOf(GameAnalysis::Judgement j)
	{
		switch (j) {
		case GameAnalysis::Judgement::Inaccuracy: return QStringLiteral("?!");
		case GameAnalysis::Judgement::Mistake:    return QStringLiteral("?");
		case GameAnalysis::Judgement::Blunder:    return QStringLiteral("??");
		default:                                  return QString();
		}
	}

	// As lichess.org: "+0.4", "−1.2", "#3" (White mates in 3), "#−2", and the result once mated.
	QString evalText(int cp)
	{
		const QString minus(QChar(0x2212));
		if (GameAnalysis::isMate(cp)) {
			const int n = GameAnalysis::mateIn(cp);
			if (n == 0)
				return cp > 0 ? QStringLiteral("1-0") : QStringLiteral("0-1");
			return n > 0 ? QStringLiteral("#%1").arg(n) : QStringLiteral("#") + minus + QString::number(-n);
		}
		if (cp == 0)
			return QStringLiteral("0.0");
		return (cp > 0 ? QStringLiteral("+") : minus) + QString::number(std::abs(cp) / 100.0, 'f', 1);
	}

	// A UCI move's squares ("e2e4": 12, 28; 0 = a1 … 63 = h8); -1, -1 when it isn't one.
	std::pair<int, int> squaresOf(const QString& uci)
	{
		if (uci.size() < 4)
			return { -1, -1 };
		auto square = [&uci](int at) {
			const int file = uci.at(at).unicode() - 'a';
			const int rank = uci.at(at + 1).unicode() - '1';
			return file >= 0 && file < 8 && rank >= 0 && rank < 8 ? rank * 8 + file : -1;
		};
		const int from = square(0), to = square(2);
		return from < 0 || to < 0 ? std::pair{ -1, -1 } : std::pair{ from, to };
	}
}

// The board's game's analysis, when its record has one for the moves it has now; whether it is being
// analysed (the record of the game on the board changes with a new game, a rematch, a replay: not only
// when an analysis starts or ends) or can be. The move list's marks, the summary and the best moves with it.
void ChessConnector::refreshBoardAnalysis()
{
	GameAnalysis analysis;
	QStringList moves;
	// A Lichess game has a record only once it is over (LI-14): then it is analysed as a local game.
	const bool kept = _library && !_recordId.isEmpty();
	if (kept)
		if (const auto rec = _library->find(_recordId)) {
			analysis = GameAnalysis::fromJson(rec->analysis);
			moves = rec->moves;
			if (!analysis.fits(moves) || analysis.plyCount() != plyCount())
				analysis = {};
		}
	const bool analysing = kept && _analyzer->running() && _analyzer->gameId() == _recordId;
	const bool can = (kept || _unkeptGame) && plyCount() > 0 && !analysing
		&& (_gameMode == QLatin1String("replay") || !_gameResult.isEmpty()); // not a game going on: no hints
	const bool changed = !(analysis == _boardAnalysis) || (!analysis.isEmpty() && moves != _analysisMoves);
	if (!changed && can == _canAnalyse && analysing == _analysingThisGame)
		return;
	_boardAnalysis = analysis;
	_analysisMoves = analysis.isEmpty() ? QStringList() : moves;
	_canAnalyse = can;
	_analysingThisGame = analysing;
	if (changed) {
		QStringList marks;
		_bestSan.clear();
		for (int ply = 0; ply < analysis.plyCount(); ++ply) {
			const auto judgement = analysis.judgement(ply);
			marks.append(markOf(judgement));
			const QString best = analysis.bestMove(ply);
			_bestSan.append(judgement != GameAnalysis::Judgement::None && !best.isEmpty() && best != moves.value(ply)
			                ? sanOf(ply, best) : QString());
		}
		_moveList->setMarks(marks);
		_analysisSummary = summaryOf(analysis);
	}
	emit boardAnalysisChanged();
	emit shownAnalysisChanged();
}

QVariantMap ChessConnector::summaryOf(const GameAnalysis& analysis)
{
	if (analysis.isEmpty())
		return {};
	using J = GameAnalysis::Judgement;
	auto side = [&analysis](bool white) {
		const double accuracy = analysis.accuracy(white);
		return QVariantMap{
			{ QStringLiteral("accuracy"),     accuracy < 0 ? -1 : qRound(accuracy) },
			{ QStringLiteral("inaccuracies"), analysis.count(white, J::Inaccuracy) },
			{ QStringLiteral("mistakes"),     analysis.count(white, J::Mistake) },
			{ QStringLiteral("blunders"),     analysis.count(white, J::Blunder) },
		};
	};
	return QVariantMap{
		{ QStringLiteral("depth"), analysis.depth() },
		{ QStringLiteral("white"), side(true) },
		{ QStringLiteral("black"), side(false) },
	};
}

QVariantMap ChessConnector::shownAnalysis() const
{
	if (_boardAnalysis.isEmpty())
		return {};
	const int position = std::clamp(shownPly(), 0, _boardAnalysis.plyCount());
	const int cp = _boardAnalysis.eval(position);
	QVariantMap shown{
		{ QStringLiteral("evalText"),     evalText(cp) },
		{ QStringLiteral("whitePercent"), GameAnalysis::winPercent(cp) },
		{ QStringLiteral("mark"),         QString() },
		{ QStringLiteral("judgement"),    QString() },
		{ QStringLiteral("best"),         QString() },
		{ QStringLiteral("playedFrom"),   -1 },
		{ QStringLiteral("playedTo"),     -1 },
		{ QStringLiteral("bestFrom"),     -1 },
		{ QStringLiteral("bestTo"),       -1 },
	};
	if (position > 0) {
		const auto judgement = _boardAnalysis.judgement(position - 1);
		const QString name = GameAnalysis::judgementName(judgement);
		const QString best = _bestSan.value(position - 1);
		shown[QStringLiteral("mark")] = markOf(judgement);
		shown[QStringLiteral("judgement")] = name.isEmpty() ? name : name.left(1).toUpper() + name.mid(1);
		shown[QStringLiteral("best")] = best;
		// The board's two arrows, with best (a judged move whose engine move was another).
		if (!best.isEmpty()) {
			const auto played = squaresOf(_analysisMoves.value(position - 1));
			const auto engine = squaresOf(_boardAnalysis.bestMove(position - 1));
			if (played.first >= 0 && engine.first >= 0) {
				shown[QStringLiteral("playedFrom")] = played.first;
				shown[QStringLiteral("playedTo")]   = played.second;
				shown[QStringLiteral("bestFrom")]   = engine.first;
				shown[QStringLiteral("bestTo")]     = engine.second;
			}
		}
	}
	return shown;
}

QString ChessConnector::sanOf(int position, const QString& uciMove) const
{
	const auto game = GameRecord::play(_analysisMoves.mid(0, position), _game->GetStartPosition());
	if (!game || !GameRecord::playOn(*game, { uciMove }))
		return {};
	const auto san = Chess::Game::FormatHistorySan(game->GetGameRecord(), game->GetStartPosition());
	return san.empty() ? QString() : QString::fromStdString(san.back());
}

void ChessConnector::setAnalysisDepth(int depth)
{
	const int before = _analyzer->depth();
	_analyzer->setDepth(depth);
	if (_analyzer->depth() != before)
		emit analysisDepthChanged();
}

bool ChessConnector::analyseGame(const QString& gameId)
{
	if (gameId.isEmpty() && _unkeptGame && !keepOpenedGame())
		return false;
	const QString id = gameId.isEmpty() ? _recordId : gameId;
	if (id.isEmpty())
		return false;
	_analyzer->setPositionMode(_config.useFen ? Chess::PositionMode::FenWindow : Chess::PositionMode::StartPos);
	if (_engines) { // BL-06: the engine used now (the default once its check passed, else the bundled one)
		_analyzer->setEngine(_engines->enginePathForGame(), _engines->name());
		_engines->keepForThisRun(_engines->enginePathForGame());
	}
	return _analyzer->start(id);
}

// LI-15: the analysis belongs to a record, so a game opened from the server is kept now.
bool ChessConnector::keepOpenedGame()
{
	const GameRecord game = *_unkeptGame;
	_unkeptGame.reset();
	_recordId = game.id; // before put(): its gamesChanged refreshes the board's analysis, which looks for it
	if (_library)
		_library->put(game);
	if (_library && _library->find(game.id))
		return true;
	// Older than every kept game: it went at once.
	_recordId.clear();
	_unkeptGame = game;
	refreshBoardAnalysis();
	emit keptGameFailed(QStringLiteral("Only a kept game can be analysed, and this one is older than the %1 that are kept. Settings can keep more.")
		.arg(_library ? _library->keepCount() : 0));
	return false;
}

void ChessConnector::cancelAnalysis()
{
	_analyzer->cancel();
}

void ChessConnector::setOnlineHub(OnlineHub* hub)
{
	_onlineHub = hub;
	if (!hub)
		return;
	for (OnlineClient* client : hub->clients())
		connectOnlineClient(client);
	connect(hub, &OnlineHub::currentChanged, this, &ChessConnector::onOnlineCurrentChanged);
	onOnlineCurrentChanged();
}

void ChessConnector::onOnlineCurrentChanged()
{
	OnlineClient* const current = _onlineHub ? _onlineHub->current() : nullptr;
	if (current == _onlineClient)
		return;
	_onlineClient = current;
	emit canRematchChanged();
	emit startingOnlineGameChanged();
	emit acceptingChallengeChanged();
	emit gameInfoChanged(); // GameServer
	emit chatChanged();
}

// Every client's signals, each heard only while it is the current one (_onlineClient): the game is played on
// that one. A game that starts on another makes it current (LI-18 step 5b).
void ChessConnector::connectOnlineClient(OnlineClient* client)
{
	connect(client, &OnlineClient::canRematchChanged, this, [this, client]() {
		if (client == _onlineClient) emit canRematchChanged();
	});
	connect(client, &OnlineClient::gameStarted, this, [this, client](const QString& gameId, bool playingAsWhite,
		const QString& opponentName, const QString& opponentAvatar, const QStringList& moves,
		const QString& variant, const QString& startFen) {
		// Another server's game (e.g. a seek there that paired as the Online page switched away): it becomes
		// current, unless a game is going on here; then it stays on its server (its Continue).
		if (client != _onlineClient) {
			if (!_onlineHub || (isOnlineGame() && !_gameOver)) {
				qWarning() << "ChessConnector: a game started on" << client->server().id() << "during this one: left there";
				client->stopStream();
				return;
			}
			_onlineHub->setCurrent(client->server().id());
		}
		onOnlineGameStarted(gameId, playingAsWhite, opponentName, opponentAvatar, moves, variant, startFen);
	});
	connect(client, &OnlineClient::gamePlayersChanged, this, [this, client]() {
		if (client == _onlineClient) onOnlinePlayersChanged();
	});
	connect(client, &OnlineClient::rejoiningChanged, this, [this, client]() {
		if (client == _onlineClient) emit startingOnlineGameChanged();
	});
	connect(client, &OnlineClient::acceptingChanged, this, [this, client]() {
		if (client == _onlineClient) emit acceptingChallengeChanged();
	});
	// A refused Accept, or a Lichess game that never came (a challenge canceled, an error): not timed.
	connect(client, &OnlineClient::challengeAcceptFailed, this, [this, client] {
		if (client == _onlineClient) _startTiming.cancel();
	});
	connect(client, &OnlineClient::challengeCanceled, this, [this, client] {
		if (client != _onlineClient) return;
		_startTiming.cancel();
		_rematchChallengeId.clear();
	});
	connect(client, &OnlineClient::challengeDeclined, this, [this, client] {
		if (client != _onlineClient) return;
		_startTiming.cancel();
		_rematchChallengeId.clear();
	});
	connect(client, &OnlineClient::directChallengeLeft, this, [this, client] {
		if (client != _onlineClient) return;
		_startTiming.cancel();
		_rematchChallengeId.clear(); // LI-37: left on its server: leaving the game doesn't withdraw it
	});
	// BL-36: a challenge made with a game on the board is its rematch (the Online page is reached from
	// Home only); leaving the game withdraws it (endGame()).
	connect(client, &OnlineClient::challengeCreated, this, [this, client](const QString& gameId) {
		if (client == _onlineClient && inGame()) _rematchChallengeId = gameId;
	});
	connect(client, &OnlineClient::directChallengeSent, this, [this, client](const QString& challengeId) {
		if (client == _onlineClient && inGame()) _rematchChallengeId = challengeId;
	});
	// LI-13: a game action Lichess refused, or didn't answer, is said; also after the game was left (a
	// Resign that never got there: the game goes on, and is lost on time). A Resign-and-leave stays.
	connect(client, &OnlineClient::gameActionFailed, this,
	        [this, client](const QString& gameId, const QString& action, const QString& message) {
		if (client != _onlineClient) return;
		const bool thisGame = gameId == _onlineGameId;
		if (thisGame && !_gameResult.isEmpty())
			return; // over anyway (e.g. the opponent's flag at the same time)
		if (thisGame && (action == QLatin1String("resign") || action == QLatin1String("abort")) && _leaveAfterResign.isActive()) {
			_leaveAfterResign.stop();
			emit resignAndLeaveStopped();
		}
		emit gameActionFailed(message);
	});
	// e.g. the game ended meanwhile: the list is out of date.
	connect(client, &OnlineClient::rejoinFailed, this, [this, client](const QString&, const QString& message) {
		if (client != _onlineClient) return;
		_startTiming.cancel();
		emit gameStartFailed(message);
		client->refreshOngoingGames();
	});
	connect(client, &OnlineClient::gameEnded, this, [this, client](const QString& status, const QString& winner) {
		if (client == _onlineClient) onOnlineGameEnded(status, winner);
	});
	connect(client, &OnlineClient::gameRatingChanged, this, [this, client](const QString& gameId, int whiteDiff, int blackDiff) {
		if (client == _onlineClient) onOnlineRatingChanged(gameId, whiteDiff, blackDiff);
	});
	connect(client, &OnlineClient::opponentGone, this, [this, client](bool gone, int claimWinInSeconds) {
		if (client == _onlineClient) onOnlineOpponentGone(gone, claimWinInSeconds);
	});
	connect(client, &OnlineClient::opponentLeft, this, [this, client](qint64 forfeitAtMs) {
		if (client == _onlineClient && isOnlineGame() && !_gameOver)
			emit opponentLeft(forfeitAtMs > 0 ? QDateTime::fromMSecsSinceEpoch(forfeitAtMs) : QDateTime());
	});
	// LI-08: the game's chat; only of the game on the board.
	connect(client, &OnlineClient::chatReceived, this, [this, client](const QString& gameId, const OnlineChatLine& line) {
		if (client == _onlineClient && gameId == _onlineGameId) onOnlineChatLine(line);
	});
	connect(client, &OnlineClient::chatAllowedChanged, this, [this, client]() {
		if (client == _onlineClient) onChatAllowedChanged();
	});
	connect(client, &OnlineClient::chatSent, this, [this, client](const QString& gameId, const QString& text) {
		if (client != _onlineClient || gameId != _onlineGameId || !chatAvailable()) return;
		_chat->addMine(text);
		if (!chatPhrasesOnly() && chatPhrases().contains(text))
			_chatGroupsUsed.append(chatGroup()); // lichess.org: the group goes once one of its phrases is said
		emit chatChanged();
	});
	connect(client, &OnlineClient::chatLoaded, this, [this, client](const QString& gameId, const QList<OnlineChatLine>& lines) {
		if (client == _onlineClient && gameId == _onlineGameId) onOnlineChatLoaded(lines);
	});
	connect(client, &OnlineClient::chatFailed, this, [this, client](const QString& gameId, const QString& text, const QString& message) {
		if (client != _onlineClient || gameId != _onlineGameId) return;
		_chat->dropPending(text);
		if (chatAvailable())
			emit chatFailed(message);
	});
	connect(client, &OnlineClient::clockStarted, this, [this, client](qint64 limitMs, qint64 incrementMs, bool correspondence) {
		if (client == _onlineClient) onOnlineClockStarted(limitMs, incrementMs, correspondence);
	});
	connect(client, &OnlineClient::gameConnectionChanged, this, [this, client](bool connected) {
		if (client == _onlineClient) onOnlineConnectionChanged(connected);
	});
	connect(client, &OnlineClient::gameStreamStopped, this, [this, client]() {
		if (client == _onlineClient) setReconnecting(false);
	});
	connect(client, &OnlineClient::firstMoveExpiration, this, [this, client](qint64 msLeft, int plies) {
		if (client == _onlineClient && isOnlineGame() && !_gameOver) { // LI-26
			_firstMove->start(msLeft, plies);
			emit firstMoveSecondsChanged(); // another ply, maybe the same seconds
		}
	});
	connect(client, &OnlineClient::offerLimits, this, [this, client](int drawFromPly, bool takebackUsed) {
		if (client == _onlineClient && isOnlineGame() && !_gameOver) // LI-33
			setOfferLimits(drawFromPly, takebackUsed);
	});
	connect(client, &OnlineClient::clockUpdated, this,
		[this, client](qint64 whiteMs, qint64 blackMs, bool whiteToMove, bool running) {
			if (client == _onlineClient && isOnlineGame()) // the server's times are for its game only, never a local game's clock
				_clock->setSnapshot(whiteMs, blackMs, whiteToMove, running);
		});
	// An offer that comes with the opponent's move is shown after the move.
	connect(client, &OnlineClient::drawOfferReceived, this, [this, client]() {
		if (client != _onlineClient) return;
		afterHeldMoves([this] { if (isOnlineGame() && !_gameOver) setPendingOffer(QStringLiteral("draw")); });
	});
	connect(client, &OnlineClient::takebackRequested, this, [this, client]() {
		if (client != _onlineClient) return;
		afterHeldMoves([this] { if (isOnlineGame() && !_gameOver) setPendingOffer(QStringLiteral("takeback")); });
	});
	connect(client, &OnlineClient::rematchOffered, this, [this, client]() {
		if (client == _onlineClient && isOnlineGame() && _gameOver) setPendingOffer(QStringLiteral("rematch"));
	});
	connect(client, &OnlineClient::rematchOfferCanceled, this, [this, client]() {
		if (client == _onlineClient && _pendingOffer == QLatin1String("rematch")) setPendingOffer({});
	});
}

// Called whenever a new game starts (local, vs Robot, continued, or online).
void ChessConnector::beginGame(bool online)
{
	_gate->clear(); // a held move belongs to the game being left
	_gate->setHoldOnline(true);
	resetRobots();
	cancelPremove();
	_afterHeldMoves.clear();
	_listAfterPromotion.reset();
	_gameDate = QDate::currentDate();
	setFlaggedKing(-1);
	_resultRecorded = false;
	_resignAfterEngineMove = false;
	_recordId.clear(); // a new game: its record is made at its first move (updateRecord)
	_recordStarted = QDateTime::currentDateTime();
	_undoCount = 0;
	_forkOfId.clear();
	_forkPly = 0;
	_replayResult.clear();
	_keptOnlineGame = {};
	_unkeptGame.reset();
	setOfferLimits(-1, false); // an online game's own come with its state, after the start
	if (_lastGameOnline == online) return;
	_lastGameOnline = online;
	emit canRematchChanged();
}

bool ChessConnector::acceptChallenge(const QString& challengeId, const QString& serverId)
{
	if (!canAcceptChallenge() || !useOnlineServer(serverId) || !_onlineClient)
		return false;
	_startTiming.begin(QStringLiteral("accept a Lichess challenge"));
	_onlineStartUserId = _userManager ? _userManager->activeUserId() : QString();
	_onlineClient->acceptChallenge(challengeId); // the challenger chose the sides
	return true;
}

void ChessConnector::rematch()
{
	_startTiming.begin(QStringLiteral("rematch"));
	// Lichess has no rematch endpoint: send a new challenge with the same settings.
	// The game starts through OnlineClient::gameStarted → startOnlineGame().
	if (_lastGameOnline) {
		if (_pendingOffer == QLatin1String("rematch"))
			respondRematch(true); // like Lichess: asking back accepts the opponent's offer
		else if (_onlineClient)
			_onlineClient->createRematch();
		return;
	}
	_nextStart = _game->GetStartPosition(); // a Chess960 rematch: the same position (LI-01A)
	if (_robotsGame) {
		if (_rematchSwapsColours)
			std::swap(_robot, _whiteRobot);
		for (RobotSeat* seat : { _whiteRobot, _robot })
			replaceGoneCharacter(seat);
		startRobots(_whiteRobot->level(), _robot->level());
		return;
	}
	// The board turns to the player's new side. Not saved here: a robot game's start saves the config once,
	// and the setup dialogs offer the side chosen in them, not this one (#193).
	if (_rematchSwapsColours)
		applyPlayerSide(!_config.playerPlaysWhite);
	if (_wasVsComputer) {
		const bool gone = replaceGoneCharacter(_robot);
		if (gone && _avatarProvider)
			_avatarProvider->randomize(true); // the opponent shows the robot
		startNewGameWithComputer(_robot->level());
		if (gone)
			setGameMode(QStringLiteral("computer"), QStringLiteral("Robot"));
	} else
		startNewGame();
}

bool ChessConnector::replaceGoneCharacter(RobotSeat* seat)
{
	const int level = seat->replacingLevel();
	if (level == 0)
		return false;
	emit gameActionFailed(QStringLiteral("%1 can't play here any more: the robot plays at level %2.").arg(seat->character()->name()).arg(level));
	seat->sit(std::nullopt, QString::fromLatin1(EngineList::BundledId));
	seat->beginGame(level);
	return true;
}

void ChessConnector::newOpponent()
{
	if (!isOnlineGame() || _gameResult.isEmpty() || !canSeekAgain() || _onlineClient->seeking())
		return; // a seek waits already: Cancel is the command bar's
	// First: startSeek refuses while a challenge of ours waits. cancelChallenge clears that at once.
	withdrawRematch();
	_onlineClient->seekAgain();
}

// LI-01A: StandardGame, RandomChess960 or a Chess960 position's number.
static Chess::StartPosition startPositionOf(int chess960)
{
	if (0 <= chess960 && chess960 < Chess::StartPosition::Count)
		return Chess::StartPosition::Chess960(chess960);
	return chess960 == ChessConnector::RandomChess960 ? Chess::StartPosition::Random() : Chess::StartPosition();
}

void ChessConnector::startComputerGame(int level, int side, int limitSec, int incSec, int chess960, const QString& engineId)
{
	startRobotGame(std::nullopt, level, engineId, side, limitSec, incSec, chess960);
}

bool ChessConnector::startCharacterGame(const QString& characterId, int side, int limitSec, int incSec, int chess960)
{
	const auto character = _characters ? _characters->find(characterId) : std::nullopt;
	const QString engineId = character ? _characters->engineFor(*character) : QString();
	const bool from960 = _startFrom ? _startFrom->start.IsChess960() : chess960 != StandardGame;
	if (engineId.isEmpty() || (from960 && !character->playsChess960())) {
		qWarning().noquote() << "[Robot] the character" << characterId << "can't play now";
		_startFrom.reset(); // startCharacterGameFrom's: not the next new game's
		return false;
	}
	startRobotGame(character, _config.lastLevel, engineId, side, limitSec, incSec, chess960); // LastLevel stays the last level played
	return true;
}

void ChessConnector::startRobotGame(const std::optional<RobotCharacter>& character, int level, const QString& engineId,
                                    int side, int limitSec, int incSec, int chess960)
{
	_startTiming.begin(character ? QStringLiteral("vs ") + character->name() : QStringLiteral("vs Robot (level %1)").arg(level));
	_robot->sit(character, engineId);
	_nextStart = startPositionOf(chess960);
	_clockLimitSec = limitSec;
	_clockIncSec = incSec;
	setPlayerPlaysWhite(side == 2 ? QRandomGenerator::global()->bounded(2) == 0 : side == 0);
	if (_avatarProvider) {
		if (character) _avatarProvider->setOpponentFromUser(character->avatar());
		else           _avatarProvider->randomize(true); // the opponent shows the robot
	}
	startNewGameWithComputer(level);
	setGameMode(QStringLiteral("computer"), character ? character->name() : QStringLiteral("Robot"));
}

// BL-52 ----------------------------------------------------------------------------------------------------
std::optional<ChessConnector::RobotChoice> ChessConnector::robotChoice(const QVariantMap& robot, bool chess960) const
{
	RobotChoice choice;
	const QString characterId = robot.value(QStringLiteral("characterId")).toString();
	if (characterId.isEmpty()) {
		choice.level = robot.value(QStringLiteral("level")).toInt();
		choice.engineId = robot.value(QStringLiteral("engineId")).toString();
		if (choice.level < 1 || choice.level > Chess::EngineLevel::Count)
			return std::nullopt;
		return choice;
	}
	choice.character = _characters ? _characters->find(characterId) : std::nullopt;
	if (!choice.character || (chess960 && !choice.character->playsChess960()))
		return std::nullopt;
	choice.level = choice.character->level();
	choice.engineId = _characters->engineFor(*choice.character);
	if (choice.engineId.isEmpty())
		return std::nullopt;
	return choice;
}

bool ChessConnector::startRobotsGame(const QVariantMap& white, const QVariantMap& black, int limitSec, int incSec, int chess960)
{
	const auto whiteChoice = robotChoice(white, chess960 != StandardGame);
	const auto blackChoice = robotChoice(black, chess960 != StandardGame);
	if (!whiteChoice || !blackChoice) {
		qWarning() << "[Robot] robot vs robot: can't play now:" << (whiteChoice ? black : white);
		return false;
	}
	_startTiming.begin(QStringLiteral("robot vs robot"));
	_whiteRobot->sit(whiteChoice->character, whiteChoice->engineId);
	_robot->sit(blackChoice->character, blackChoice->engineId);
	_nextStart = startPositionOf(chess960);
	_clockLimitSec = limitSec;
	_clockIncSec = incSec;
	startRobots(whiteChoice->level, blackChoice->level);
	return true;
}

// The two who sit at the board begin a new game; White is at the bottom.
void ChessConnector::startRobots(int whiteLevel, int blackLevel)
{
	_wasVsComputer = false;
	beginGame(false);
	_robotsGame = true;
	resetMoveHistoryCache();
	stopRobot();
	_startTiming.step("stop engine");
	_whiteRobot->beginGame(whiteLevel);
	_robot->beginGame(blackLevel);
	_promotionPending = false;
	_player = nullptr;
	_reviewIndex = -1;
	_gameOver = false;
	if (!_gameResult.isEmpty()) setResult({}, {});
	restartGame(newGameStart());
	applyPlayerSide(true); // not saved: the player's own side stays their choice
	showRobotAvatars();
	startClock();
	EmitMoveCountUpdates();
	emit newGameStarted(true);
	_startTiming.step("setup");
	seatRobots();
	_startTiming.step("start engine");
}

// Both engines on the position on the board; the one to move is asked, unless the game is paused.
void ChessConnector::seatRobots()
{
	_gate->setRobotPace(robotPaceMs());
	for (RobotSeat* seat : { _whiteRobot, _robot })
		seat->start(_game->GetStartPosition(), _game->GetMoveCount(), _config.useFen);
	setGameMode(QStringLiteral("robots"), sideName(false)); // a level's name has its engine's: known now
	updateRobotsHold();
}

void ChessConnector::showRobotAvatars()
{
	if (!_avatarProvider)
		return;
	auto avatar = [](const RobotSeat* seat) { return seat->character() ? seat->character()->avatar() : QStringLiteral("robot"); };
	_playerAvatarLent = true;
	_avatarProvider->restore(avatar(_whiteRobot), avatar(_robot), false);
}

QVariantList ChessConnector::robots() const
{
	if (!_robotsGame && !_replayRobots)
		return {};
	auto shown = [this](const RobotSide& side) {
		const bool plays = side.character().plays();
		const auto character = plays && _characters ? _characters->find(side.character().id()) : std::nullopt;
		const QString engine = side.engines().shownName();
		return QVariantMap{
			{ QStringLiteral("name"),          plays ? side.character().name() : engine },
			{ QStringLiteral("level"),         plays ? 0 : side.level() },
			{ QStringLiteral("engineName"),    engine },
			{ QStringLiteral("engineBundled"), side.engines().bundled() },
			{ QStringLiteral("engineId"),      keptEngineId(side) },
			{ QStringLiteral("strength"),      character ? character->strength() : QString() },
			{ QStringLiteral("bio"),           character ? character->bio() : QString() },
		};
	};
	if (_robotsGame)
		return { shown(_whiteRobot->side()), shown(_robot->side()) };
	return { shown(_replayRobots->first), shown(_replayRobots->second) };
}

void ChessConnector::resetRobots()
{
	_robotsGame = false;
	_replayRobots.reset();
	_failedRobot = nullptr;
	_gate->setRobotPace(0);
	_gate->setPaused(false);
	if (std::exchange(_robotsPaused, false))
		emit robotsPausedChanged();
	if (std::exchange(_playerAvatarLent, false) && _avatarProvider && _userManager)
		_avatarProvider->setPlayerFromUser(_userManager->activeUserAvatar());
}

void ChessConnector::pauseRobots(bool on)
{
	if (!_robotsGame || _gameOver || _robotsPaused == on)
		return;
	_robotsPaused = on;
	emit robotsPausedChanged();
	updateRobotsHold();
}

void ChessConnector::setRobotsSpeed(int speed)
{
	speed = std::clamp(speed, int(SlowRobots), int(FastRobots));
	if (_robotsSpeed == speed)
		return;
	_robotsSpeed = speed;
	if (_robotsGame)
		_gate->setRobotPace(robotPaceMs());
	emit robotsSpeedChanged();
}

bool ChessConnector::robotsBullet() const
{
	const int estimate = _clockLimitSec + 40 * _clockIncSec;
	return _robotsGame && estimate > 0 && estimate < 180;
}

int ChessConnector::robotPaceMs() const
{
	return _robotsSpeed == SlowRobots ? 7000 : _robotsSpeed == FastRobots ? 1000 : 3000;
}

// Paused, or the watcher looks at an earlier move: an answer waits in the gate, the next question isn't asked, and
// the clock stands still. It runs only while a robot thinks: the pause between two moves isn't the robot's time.
void ChessConnector::updateRobotsHold()
{
	if (!_robotsGame || _gameOver)
		return;
	const bool hold = _robotsPaused || reviewMode();
	_gate->setPaused(hold);
	if (hold)
		_clock->pause();
	else if (!engineThinking())
		askNextRobot();
	else if (!_gate->holding())
		_clock->resume();
}

void ChessConnector::askNextRobot()
{
	if (!_robotsGame || _gameOver || _robotsPaused || reviewMode() || engineThinking())
		return;
	RobotSeat* const seat = robotToMove();
	if (!seat)
		return;
	if (std::exchange(_failedRobot, nullptr) == seat) { // Go on after a failure: a new engine process
		seat->stop();
		seat->start(_game->GetStartPosition(), _game->GetMoveCount(), _config.useFen);
	}
	_clock->resume();
	askRobot();
}

void ChessConnector::startLocalGame(bool playerPlaysWhite, const QString& opponentUserId, int limitSec, int incSec, int chess960)
{
	_startTiming.begin(QStringLiteral("two players"));
	_nextStart = startPositionOf(chess960);
	_clockLimitSec = limitSec;
	_clockIncSec = incSec;
	// Another profile, or a Guest (no id, or a profile that is gone).
	const QString profileName = _userManager && !opponentUserId.isEmpty() ? _userManager->nameOf(opponentUserId) : QString();
	const QString name = profileName.isEmpty() ? QStringLiteral("Guest") : profileName;
	const QString avatar = profileName.isEmpty() ? QString() : _userManager->avatarOf(opponentUserId);
	const QString opponentId = profileName.isEmpty() ? QString() : opponentUserId;
	setPlayerPlaysWhite(playerPlaysWhite);
	startNewGame();
	if (_avatarProvider) {
		if (avatar.isEmpty()) _avatarProvider->randomize(false); // a Guest gets a random avatar
		else                  _avatarProvider->setOpponentFromUser(avatar);
	}
	setGameMode(QStringLiteral("local"), name, opponentId);
}

void ChessConnector::startNewGame()
{
	_wasVsComputer = false;
	beginGame(false);
	resetMoveHistoryCache();
	stopRobot();
	_startTiming.step("stop engine");
	_promotionPending = false;
	_player = nullptr;
	_reviewIndex = -1;
	_gameOver = false;
	if (!_gameResult.isEmpty()) setResult({}, {});
	restartGame(newGameStart());
	applyStartFrom();
	startClock();
	EmitMoveCountUpdates();
	emit newGameStarted(false);
	_startTiming.step("setup");

	qDebug() << "Cpp Game restarted!";
}

void ChessConnector::startClock()
{
	if (_clockLimitSec == 0 && _clockIncSec == 0) {
		_clock->stop();
		return;
	}
	// The low-time sound is for the people at this computer: both in a two-player game.
	_clock->setLowTimeSides(!_robotsGame && (!_wasVsComputer || _config.playerPlaysWhite),
		!_robotsGame && (!_wasVsComputer || !_config.playerPlaysWhite));
	_clock->start(_clockLimitSec * 1000LL, _clockIncSec * 1000LL);
}

void ChessConnector::startNewGameWithComputer(int level)
{
	_wasVsComputer = true;
	beginGame(false);
	resetMoveHistoryCache();
	if (_config.lastLevel != level) {
		_config.lastLevel = level;
		emit lastLevelChanged();
	}
	_config.save();
	_startTiming.step("save");
	stopRobot();
	_startTiming.step("stop engine");
	_robot->beginGame(level);
	_promotionPending = false;
	_player = nullptr;
	_reviewIndex = -1;
	restartGame(newGameStart());
	applyStartFrom();
	_gameOver = false;
	if (!_gameResult.isEmpty()) setResult({}, {});
	startClock();
	EmitMoveCountUpdates();
	emit newGameStarted(true);
	_startTiming.step("setup");
	_engineAutoPlay = true;
	startRobot();
	if (robotToMove()) { // Play from here: the side to move may be either
		askRobot();
	}
	_startTiming.step("start engine");
}

QString ChessConnector::keptEngineId(const RobotSide& robot) const
{
	if (robot.character().plays()) {
		const auto character = _characters ? _characters->find(robot.character().id()) : std::nullopt;
		return character ? _characters->engineFor(*character) : QString();
	}
	const RobotEngine engine = robot.engines().current(); // none: the bundled Stockfish (before BL-06)
	return _engines ? _engines->idOf(engine.name(), engine.author(), engine.bundled()) : QString::fromLatin1(EngineList::BundledId);
}

std::optional<RobotSide> ChessConnector::goneRobot(const GameRecord& rec) const
{
	for (const RobotSide& robot : rec.robotSides())
		if (keptEngineId(robot).isEmpty())
			return robot;
	return std::nullopt;
}

void ChessConnector::askContinueWithoutEngine(const GameRecord& rec, const RobotSide& gone)
{
	const QString bundled = _engines ? _engines->bundledName() : QStringLiteral("Stockfish");
	const QString question = rec.isRobots() ? QStringLiteral("Continue the game with %1 in its place?").arg(bundled)
	                                        : QStringLiteral("Continue the game against %1?").arg(bundled);
	if (gone.character().plays()) {
		qInfo().noquote() << "[Robot] the kept game's character" << gone.character().name() << "can't play: asking to continue with" << bundled;
		emit continueWithoutEngine(rec.id, QStringLiteral("%1 can't play here any more. %2").arg(gone.character().name(), question));
		return;
	}
	const QString engine = gone.engines().current().shownName();
	qInfo().noquote() << "[Robot] the kept game's engine" << engine << "isn't there: asking to continue with" << bundled;
	emit continueWithoutEngine(rec.id, QStringLiteral("%1 isn't there any more. %2").arg(engine, question));
}

// BL-54: its character plays on, or (its engine isn't there any more) leaves, and the level that replaces it goes on;
// an engine that isn't there any more: the bundled one.
void ChessConnector::resumeSeat(RobotSeat* seat, const RobotSide& robot, int ply)
{
	const QString engineId = keptEngineId(robot);
	GameCharacter gameCharacter = robot.character();
	std::optional<RobotCharacter> character = gameCharacter.plays() && _characters
		? _characters->find(gameCharacter.id()) : std::nullopt;
	int level = robot.level() > 0 ? robot.level() : _config.lastLevel;
	if (gameCharacter.plays() && engineId.isEmpty()) {
		level = character ? character->level() : Chess::EngineLevel().Level();
		gameCharacter.leave(ply);
		character.reset();
	}
	seat->resumeGame(character, gameCharacter, level, robot.engines(),
		engineId.isEmpty() ? QString::fromLatin1(EngineList::BundledId) : engineId);
}

QVariantList ChessConnector::levels() const
{
	static const QVariantList list = [] {
		QVariantList res;
		for (int i = 1; i <= Chess::EngineLevel::Count; ++i) {
			Chess::EngineLevel level(i);
			res.append(QVariantMap{
				{ "level",        i },
				{ "name",         QString::fromUtf8(level.Name()) },
				{ "elo",          level.DisplayElo() },
				{ "eloEstimated", !level.UsesEngineElo() },
				{ "rating",       QStringLiteral("%1%2 Elo").arg(level.UsesEngineElo() ? QString() : QStringLiteral("\u2248")).arg(level.DisplayElo()) },
				{ "hint",         QString::fromUtf8(level.Hint()) },
				// BL-06: how an engine without a strength limit (Lc0) plays it.
				{ "hintWithoutElo", QString::fromUtf8(Chess::EngineLevel(i, false).Hint()) },
			});
		}
		return res;
	}();
	return list;
}

void ChessConnector::applyMoves(const QString& movesStr)
{
	if (_robotsGame)
		return;
	playMoves(movesStr.split(' ', Qt::SkipEmptyParts));
	updateRecord(); // typed-in moves (Alt+S) are the game's too: kept like played ones (BL-19)
}

// Plays the moves on the game, up to the first one that can't be played, then updates the move
// list and the counters once. Only a check in the final position is announced. Returns how many
// were played.
int ChessConnector::playMoves(const QStringList& uciMoves, bool announce)
{
	int played = 0;
	for (const auto& move : uciMoves) {
		_resuming = !announce || played < uciMoves.size() - 1;
		try {
			_game->DoMove(Chess::Move::Parse(move.toStdString()));
		}
		catch (const std::exception& ex) {
			qWarning() << "Move" << move << "can't be played:" << ex.what();
			break;
		}
		++played;
	}
	_resuming = false;
	appendMoveToHistory(); // rebuilds the whole list when several moves came at once
	EmitMoveCountUpdates();
	return played;
}

void ChessConnector::setScreenshotScene(const QVariantMap& scene)
{
	_screenshotScene = scene;
	_clock->setClock([] { return qint64(0); }); // time stands still: the same scene gives the same picture
	_claimWin->freeze();
	_firstMove->freeze();
}

void ChessConnector::setScreenshotClock(int whiteMs, int blackMs)
{
	// While a promotion waits the pawn has moved, but its side's clock still runs.
	_clock->setSnapshot(whiteMs, blackMs, _game->IsWhiteMove() != _promotionPending, true);
}

void ChessConnector::setUseFen(bool v)
{
	if (_config.useFen == v) return;
	_config.useFen = v;
	_config.save();
	emit useFenChanged();
}

void ChessConnector::setRematchSwapsColours(bool on)
{
	if (_rematchSwapsColours == on) return;
	_rematchSwapsColours = on;
	emit rematchSwapsColoursChanged();
}

void ChessConnector::setPlayerPlaysWhite(bool v)
{
	if (_config.playerPlaysWhite == v) return;
	applyPlayerSide(v);
	_config.save();
}

void ChessConnector::applyPlayerSide(bool white)
{
	if (_config.playerPlaysWhite == white) return;
	_config.playerPlaysWhite = white;
	emit playerPlaysWhiteChanged();
	updateClaimTurn();
}

void ChessConnector::startRobot()
{
	_robot->start(_game->GetStartPosition(), _game->GetMoveCount(), _config.useFen);
}

void ChessConnector::stopRobot()
{
	_gate->clear(); // an answer waiting for the board belongs to the game being left
	_engineAutoPlay = false;
	stopSeats();
}

void ChessConnector::stopSeats()
{
	_robot->stop();
	_whiteRobot->stop();
}

RobotSeat* ChessConnector::robotToMove() const
{
	if (_robotsGame) {
		RobotSeat* const seat = _game->IsWhiteMove() ? _whiteRobot : _robot;
		return seat->isRunning() ? seat : nullptr;
	}
	return _robot->isRunning() && _game->IsWhiteMove() != _config.playerPlaysWhite ? _robot : nullptr;
}

// The robot's turn. The engine thread gets a copy of the moves and only looks for a move;
// onEngineMoveFound() plays it here, on the GUI thread, which owns _game (BL-09).
void ChessConnector::askRobot()
{
	if (RobotSeat* const seat = robotToMove())
		seat->ask(_game->GetGameRecord(), int(_clock->moveBudgetMs(_game->IsWhiteMove())));
}

void ChessConnector::onEngineMoveFound(const QString& move)
{
	// The player is looking at an earlier move: the gate doesn't show moves while reviewing, but the
	// robot's clock is running. As with a Lichess opponent: back to the live position, then the move.
	// Robot vs robot (BL-52): the clock stands still instead, and the answer waits (updateRobotsHold).
	if (_robotsGame)
		_clock->pause();
	else if (reviewMode() && _clock->enabled())
		reviewLast();
	ENGINE_TRACE("answer" << move << "held until the board is idle");
	_gate->push(move, MoveGate::Source::Robot); // playRobotMove() plays it when the board is idle
}

// The gate released the robot's answer: play it on the GUI thread, which owns _game (BL-09).
// EngineThinking stays true until here, so the player cannot move while the answer waits.
void ChessConnector::playRobotMove(const QString& move)
{
	ENGINE_TRACE("answer" << move << "playing");
	RobotSeat* const seat = _robotsGame && _game->IsWhiteMove() ? _whiteRobot : _robot; // who moves
	try {
		_game->DoMove(Chess::Move::Parse(move.toStdString()));
	}
	catch (const std::exception& ex) {
		cancelPremove(); // no move came to answer
		onEngineMoveError(seat, QStringLiteral("the engine's move %1 can't be played: %2").arg(move, ex.what()),
			QStringLiteral("fen: ") + QString::fromStdString(_game->MakeFen()));
		return;
	}
	seat->answerDone();
	ENGINE_TRACE("answer" << move << "played, the other side's turn");
	if (reviewMode()) {
		_reviewIndex = -1;
		emitBoardState();
	}
	appendMoveToHistory();
	EmitMoveCountUpdates();
	moveOnBoard();
	updateRecord();
	_gate->moveShown(true);
	if (_resignAfterEngineMove) {
		_resignAfterEngineMove = false;
		resignGame(); // no-op if the robot's move ended the game
	}
	opponentMoveShown();
	askNextRobot(); // robot vs robot
}

void ChessConnector::onGateRelease(const QString& uciMove, MoveGate::Source source)
{
	if (source == MoveGate::Source::Robot)
		playRobotMove(uciMove);
	else
		playOnlineMoves({ uciMove });
}

// From the Lichess stream: the opponent's move, or all moves of the game when it is (re)joined.
// Our own moves are not echoed (OnlineClient skips them). They wait in the gate like the robot's
// answer; Lichess's own turn rule keeps the player from moving meanwhile (canPlayerMove()).
void ChessConnector::onOnlineOpponentMoves(const QString& uciMoves)
{
	if (!isOnlineGame())
		return;
	// The player is looking at an earlier move: the gate doesn't show moves while reviewing, but
	// the player's clock is running on Lichess. Back to the live position, then the move.
	if (reviewMode())
		reviewLast();
	_gate->push(uciMoves.split(' ', Qt::SkipEmptyParts), MoveGate::Source::Online);
}

// From the Lichess stream: the game's moves as Lichess has them, when they aren't ours plus new
// moves: an accepted takeback (shorter), our move that Lichess refused, or a disagreement. The game
// goes back to the last move both have, then plays the rest of Lichess's list.
void ChessConnector::onOnlineMoveListReplaced(const QString& uciMoves, bool moveRefused)
{
	if (!isOnlineGame())
		return;
	if (_gameOver) { // e.g. our mating move refused because the clock had run out: the result stands
		qWarning() << "Lichess move list replaced after the game ended; not applied:" << uciMoves;
		return;
	}
	if (_promotionPending) { // the piece is being chosen: applied once it is (pawnPromote)
		_listAfterPromotion = { uciMoves, moveRefused };
		return;
	}
	const QStringList target = uciMoves.split(' ', Qt::SkipEmptyParts);
	// A held opponent move may be one of those taken back; the rest of the list is played below.
	// What came with it (a draw offer) still stands on Lichess: it is shown after the list.
	_gate->clear();
	cancelPremove(); // it was for another position
	const auto after = std::move(_afterHeldMoves);
	_afterHeldMoves.clear();
	if (reviewMode())
		reviewLast();
	if (_pendingOffer == QLatin1String("takeback"))
		setPendingOffer({});

	QStringList ours;
	for (const auto& move : _game->GetGameRecord())
		ours << QString::fromStdString(move.ToUciString());
	int common = 0;
	while (common < ours.size() && common < target.size() && ours[common] == target[common])
		++common;
	for (int i = int(ours.size()); i > common; --i) {
		if (moveRefused) // the increment moveMade() gave it; other lists come with Lichess's exact times
			_clock->moveTakenBack(!_game->IsWhiteMove(), clockPly());
		_game->UndoMove();
	}
	buildFullHistoryCache(); // before playMoves(), which only appends to it
	clearPossibleMoves();

	const QStringList rest = target.mid(common);
	if (ours.size() - common + rest.size() > 2)
		_piecesAnew = true; // more than a takeback of two: show the position anew, without slides
	if (!rest.isEmpty())
		playMoves(rest);
	else
		EmitMoveCountUpdates();
	if (moveRefused) // no state follows
		_clock->setTurn(_game->IsWhiteMove(), clockPly());
	_gate->moveShown(); // the pieces slide back: the next move waits for it

	// A refused move has its own message (OnlineClient's networkError).
	if (!moveRefused && rest.isEmpty() && ours.size() > target.size())
		emit movesTakenBack(int(ours.size() - target.size()));
	for (const auto& action : after)
		action();
}

// The gate released the opponent's move, or a resync (more than two at once: shown anew, one sound).
void ChessConnector::playOnlineMoves(const QStringList& uciMoves)
{
	if (playMoves(uciMoves) > 1)
		_piecesAnew = true; // before the posted Pieces sync runs
	// LI-14: a move the gate held past the game's end (a correspondence game, a review) completes the kept
	// game's record (nothing is written while the game goes on).
	updateRecord();
	_gate->moveShown(true); // not the player's move
	if (_gate->holding())
		return;
	opponentMoveShown();
	// What came with the moves (a draw offer, a takeback request) is shown now.
	const auto after = std::move(_afterHeldMoves);
	_afterHeldMoves.clear();
	for (const auto& action : after)
		action();
}

void ChessConnector::afterHeldMoves(std::function<void()> action)
{
	if (_gate->holding())
		_afterHeldMoves.push_back(std::move(action));
	else
		action();
}

// Entering the review of a game on a clock: the moves still held are played now (the board shows an
// earlier position anyway), so the move list is complete and nothing waits for the review to end
// while a clock runs. A Lichess game always has one, on Lichess.
void ChessConnector::showHeldMoves()
{
	if ((isOnlineGame() || _clock->enabled()) && !reviewMode() && !_robotsGame)
		_gate->releaseAll();
}

void ChessConnector::setBoardSettled(bool settled)
{
	ENGINE_TRACE("board" << (settled ? "settled" : "not settled") << ", gate holding" << _gate->holding());
	_gate->setStageReady(settled);
}

// Continue: the clock waits for the page. Not for the board to settle: a review doesn't stop it.
void ChessConnector::gameShown(QObject* window, bool pageCreated)
{
	_startTiming.shown(qobject_cast<QQuickWindow*>(window), pageCreated);
}

// As GameStartTiming::shown: both signals come from the render thread, queued here in the order they
// were sent; a frame whose synchronization came before this call (drawn without the notice) is skipped.
void ChessConnector::waitForStartFrame(QObject* windowObject)
{
	const int wait = ++_startFrameWait;
	struct Connections { QMetaObject::Connection sync, swap; bool synced = false; };
	auto state = std::make_shared<Connections>();
	auto done = [this, wait, state]() {
		QObject::disconnect(state->sync);
		QObject::disconnect(state->swap);
		if (wait != _startFrameWait)
			return; // a newer wait, or this one is over
		++_startFrameWait;
		_startTiming.step("notice");
		emit startFrameShown();
	};
	auto* window = qobject_cast<QQuickWindow*>(windowObject);
	if (window) {
		state->sync = connect(window, &QQuickWindow::afterSynchronizing, this, [state]() { state->synced = true; }, Qt::QueuedConnection);
		state->swap = connect(window, &QQuickWindow::frameSwapped, this, [state, done]() { if (state->synced) done(); }, Qt::QueuedConnection);
		window->update();
	}
	QTimer::singleShot(window ? 500 : 0, this, done);
}

void ChessConnector::pageOpened()
{
	if (!_gameOver && !_robotsGame) // robots: updateRobotsHold
		_clock->resume();
}

void ChessConnector::setMoveTiming(int slideMs)
{
	auto timing = _gate->timing();
	timing.slideMs = slideMs;
	_gate->setTiming(timing);
}

bool ChessConnector::isBoardIdle() const
{
	return _gate->isIdle();
}

QList<int> ChessConnector::movableSquares() const
{
	QList<int> squares;
	if (!canPlayerMove())
		return squares;
	const auto side = _game->IsWhiteMove() ? Chess::PieceColors::Light : Chess::PieceColors::Dark;
	for (int square = 0; square < 64; ++square)
		if (_game->GetPieceAt(square).Color == side && !moveTargets(square).empty())
			squares.append(square);
	return squares;
}

QString ChessConnector::robotState() const
{
	return QStringLiteral("robot: %1, thinking %2, request %3, auto-play %4; gate: holding %5, board settled %6, idle %7; "
	                      "%8 plies, %9, review %10")
		.arg(_robotsGame ? QStringLiteral("two") : _robot->isRunning() ? QStringLiteral("running") : QStringLiteral("none"))
		.arg(engineThinking()).arg(_robot->request()).arg(_engineAutoPlay)
		.arg(_gate->holding()).arg(_gate->stageReady()).arg(_gate->isIdle())
		.arg(_game->GetMoveCount())
		.arg(_gameResult.isEmpty() ? QStringLiteral("no result") : _gameResult)
		.arg(reviewMode());
}

void ChessConnector::onEngineMoveError(RobotSeat* seat, const QString& message, const QString& details)
{
	seat->answerDone();
	_clock->pause(); // no answer is coming: that's no win on time. Undo goes on with the game
	qDebug() << "[Engine] move error:" << message;

	// One log line per dump line so the board and the move list stay readable in the log file.
	for (const auto& line : details.split('\n', Qt::SkipEmptyParts))
		qDebug().noquote() << "[Engine]" << line;

	if (_robotsGame) { // Go on asks it again
		_failedRobot = seat;
		pauseRobots(true);
		emit gameActionFailed(QStringLiteral("%1 doesn't answer: the game is paused.").arg(sideName(seat == _whiteRobot)));
		return;
	}
	if (_resignAfterEngineMove) {
		_resignAfterEngineMove = false;
		resignGame();
	}
}

void ChessConnector::moveNext()
{
	if (!_player) { reviewNext(); return; }

	if (!_player->CanMove(true)) {
		emit noMoreMovesNotify();
		return;
	}
	_player->MoveNext();
	EmitMoveCountUpdates(false);
}

void ChessConnector::movePrev()
{
	if (!_player) {
		if (_robot->isRunning() && !reviewMode() && !_robotsGame) {
			// The robot's answer may be waiting in the gate or still on its way: the takeback
			// drops it, so stop waiting for it (nothing else would clear the thinking state).
			// A resignation confirmed while it thought is cancelled by the takeback.
			if (_robot->isThinking())
				dropRobotAnswer();
			if (_promotionPending) return;
			cancelPremove(); // it was for the position being taken back
			int count = _game->GetMoveCount() - _forkPly; // Play from here: the game's first moves stay
			if (count == 0) {
				// Nothing to take back. If the answer just dropped was the robot's first move (or
				// its re-asked first move), ask again; otherwise the robot would never move.
				if (robotToMove())
					askRobot();
				emit noMoreMovesNotify();
				return;
			}
			// Take back until it is the player's turn: normally the robot's reply and the
			// player's move; after the player mated the robot, only the player's move.
			int movesToUndo = (robotToMove() || count < 2) ? 1 : 2;
			for (int i = 0; i < movesToUndo; i++) {
				if (i > 0 || !_gameOver) // the move that ended the game got no increment
					_clock->moveTakenBack(!_game->IsWhiteMove(), clockPly());
				_game->UndoMove();
			}
			// Taking back the last moves of a finished game (mate or resign) resumes it.
			if (_gameOver) {
				_gameOver = false;
				setFlaggedKing(-1);
				if (!_gameResult.isEmpty()) setResult({}, {});
			}
			_clock->resume();
			_clock->setTurn(_game->IsWhiteMove(), clockPly());
			buildFullHistoryCache();
			clearPossibleMoves();
			EmitMoveCountUpdates();
			++_undoCount;
			updateRecord();
			_gate->moveShown(); // the undo slides the pieces back: the next answer waits for it
			// E.g. the robot's own first move was taken back: let it play again.
			if (robotToMove()) {
				askRobot();
			}
			return;
		}
		reviewPrev();
		return;
	}

	if (!_player->CanMove(false)) {
		emit noMoreMovesNotify();
		return;
	}
	_player->MoveBack();
	EmitMoveCountUpdates(false);
}

bool ChessConnector::canReviewPrev() const {
	if (_player) return _player->CanMove(false);
	int cur = reviewMode() ? _reviewIndex : (int)_game->GetGameRecord().size();
	return cur > 0;
}

bool ChessConnector::canReviewNext() const {
	if (_player) return _player->CanMove(true);
	return reviewMode() && _reviewIndex < (int)_game->GetGameRecord().size();
}

// _reviewIndex changed: show that position (Pieces follows shownGame()).
void ChessConnector::emitBoardState() {
	schedulePiecesSync();
	clearPossibleMoves();
	emit lastMoveChanged();
}

void ChessConnector::reviewFirst() {
	if (_player) {
		while (_player->CanMove(false)) _player->MoveBack();
		EmitMoveCountUpdates(false);
		return;
	}
	showHeldMoves();
	_reviewIndex = 0;
	emitBoardState();
	emit reviewStateChanged();
}

void ChessConnector::reviewPrev() {
	if (_player) {
		if (!_player->CanMove(false)) { emit noMoreMovesNotify(); return; }
		_player->MoveBack();
		EmitMoveCountUpdates(false);
		return;
	}
	showHeldMoves();
	int cur = reviewMode() ? _reviewIndex : (int)_game->GetGameRecord().size();
	if (cur <= 0) return;
	_reviewIndex = cur - 1;
	emitBoardState();
	emit reviewStateChanged();
}

void ChessConnector::reviewNext() {
	if (_player) {
		if (!_player->CanMove(true)) { emit noMoreMovesNotify(); return; }
		_player->MoveNext();
		EmitMoveCountUpdates(false);
		return;
	}
	if (!reviewMode()) return;
	if (_reviewIndex >= (int)_game->GetGameRecord().size() - 1) { reviewLast(); return; }
	_reviewIndex++;
	emitBoardState();
	emit reviewStateChanged();
}

void ChessConnector::reviewLast() {
	if (_player) {
		while (_player->CanMove(true)) _player->MoveNext();
		EmitMoveCountUpdates();
		return;
	}
	if (!reviewMode()) return;
	_reviewIndex = -1;
	emitBoardState();
	// The jump back to the live position animates the pieces: a held robot answer (the board wasn't
	// settled while reviewing) waits for it, and so does a premove kept during the review.
	_gate->moveShown();
	if (_premoveFrom >= 0)
		_premoveTimer.start(_gate->timing().slideMs);
	emit reviewStateChanged();
}

void ChessConnector::reviewTo(int ply) {
	if (_player) {
		ply = std::clamp(ply, 0, (int)_player->GetHistory().size());
		while (_player->GetPointer() < ply) _player->MoveNext();
		while (_player->GetPointer() > ply) _player->MoveBack();
		EmitMoveCountUpdates(false);
		return;
	}
	if (ply >= (int)_game->GetGameRecord().size()) {
		reviewLast();
		return;
	}
	showHeldMoves();
	_reviewIndex = std::max(0, ply);
	emitBoardState();
	emit reviewStateChanged();
}

int ChessConnector::IsOnPlayerMode()
{
	return _player ? 1 : 0;
}

void ChessConnector::resignAndLeave()
{
	if (!isOnlineGame() || !_gameResult.isEmpty()) {
		endGame();
		return;
	}
	resignGame();
	_leaveAfterResign.start(5000); // without an answer the loss isn't recorded here; Lichess has it
}

// LI-08 ----------------------------------------------------------------------------------------------------
bool ChessConnector::chatAvailable() const
{
	return isOnlineGame() && _onlineClient && _onlineClient->server().traits().chat() && _onlineClient->chatAllowed()
		&& !_lichessOpponent.isAi();
}

// LI-30: Viger Chess takes only the nine phrases when a guest plays (a player without "profile"); Lichess has no
// guests, and sends no "profile".
bool ChessConnector::chatPhrasesOnly() const
{
	return chatAvailable() && _onlineClient->server().traits().guestSignIn()
		&& (!_lichessMe.hasProfile() || !_lichessOpponent.hasProfile());
}

QString ChessConnector::chatGroup() const
{
	return _chatEnded ? QStringLiteral("end") : QStringLiteral("start");
}

// lichess.org's: before the end, then after it; a group is gone once one of its phrases was said. In a game with a
// guest on Viger Chess all nine, all the time: nothing else can be said there (LI-30).
QStringList ChessConnector::chatPhrases() const
{
	static const QStringList start = { QStringLiteral("Hello"), QStringLiteral("Good luck"), QStringLiteral("Have fun!"),
	                                   QStringLiteral("You too!") };
	static const QStringList end = { QStringLiteral("Good game"), QStringLiteral("Well played"), QStringLiteral("Thank you"),
	                                 QStringLiteral("I've got to go"), QStringLiteral("Bye!") };
	if (!chatAvailable() || _chatMuted)
		return {};
	if (chatPhrasesOnly())
		return start + end;
	if (_chatGroupsUsed.contains(chatGroup()))
		return {};
	return _chatEnded ? end : start;
}

void ChessConnector::setChatOpen(bool open)
{
	if (open == _chat->isOpen())
		return;
	_chat->setOpen(open);
	emit chatOpenChanged();
}

void ChessConnector::setChatPollTiming(int fastMs, int slowMs, int quietPolls)
{
	_chatPollFastMs = fastMs;
	_chatPollSlowMs = slowMs;
	_chatQuietPolls = quietPolls;
	_chatPoll.setInterval(fastMs);
}

void ChessConnector::sendChat(const QString& text)
{
	const QString line = OnlineClient::chatText(text); // as the server keeps it: its echo must match our row
	if (!chatAvailable() || _chatMuted || _reconnecting || line.isEmpty())
		return;
	if (chatPhrasesOnly() && !chatPhrases().contains(line))
		return; // the server would refuse it

	_chat->notePending(line);
	_onlineClient->sendChat(_onlineGameId, line);
}

void ChessConnector::setChatMuted(bool muted)
{
	if (muted == _chatMuted)
		return;
	_chatMuted = muted;
	if (!muted && chatAvailable())
		_onlineClient->fetchChat(_onlineGameId); // what was said meanwhile
	updateChatPoll();
	emit chatChanged();
}

void ChessConnector::resetChat()
{
	_chat->clear();
	_chatMuted = false;
	_chatEnded = false;
	_chatGroupsUsed.clear();
	_chatPoll.stop();
	_chatPoll.setInterval(_chatPollFastMs);
	_chatQuiet = 0;
	emit chatChanged();
}

// The stream is closed once the game is over, so what the opponent says after it ("good game") comes by asking: every
// few seconds, every few more once nothing came for a while.
void ChessConnector::updateChatPoll()
{
	if (_chatEnded && chatAvailable() && !_chatMuted) {
		if (!_chatPoll.isActive()) {
			_chatQuiet = 0;
			_chatPoll.setInterval(_chatPollFastMs);
			_chatPoll.start();
		}
	} else {
		_chatPoll.stop();
	}
}

// LI-29: the account's answer came during a game. In kid mode: no chat from now on, and what was said goes; not in
// kid mode: the chat opens, with what was said so far.
void ChessConnector::onChatAllowedChanged()
{
	if (!isOnlineGame())
		return;
	if (!chatAvailable())
		_chat->clearLines();
	else if (!_chatMuted)
		_onlineClient->fetchChat(_onlineGameId);
	updateChatPoll();
	emit chatChanged();
}

void ChessConnector::pollChat()
{
	if (!_onlineClient || _onlineGameId.isEmpty())
		return;
	_onlineClient->fetchChat(_onlineGameId);
	if (++_chatQuiet >= _chatQuietPolls)
		_chatPoll.setInterval(_chatPollSlowMs);
}

void ChessConnector::onOnlineChatLine(const OnlineChatLine& line)
{
	if (_chatMuted)
		return;
	const bool shown = _chat->isOpen();
	const QString kind = _chat->kindOf(line);
	if (!_chat->addReceived(line))
		return; // the echo of a line we sent
	if (!shown && kind != QLatin1String("mine"))
		emit chatLineReceived(line.user(), _chat->titleOf(line), line.text(), kind == QLatin1String("server"));
}

void ChessConnector::onOnlineChatLoaded(const QList<OnlineChatLine>& lines)
{
	if (_chatMuted)
		return;
	const bool shown = _chat->isOpen();
	const QList<OnlineChatLine> added = _chat->replace(lines);
	if (added.isEmpty())
		return;
	_chatQuiet = 0; // something came: the poll is quick again
	_chatPoll.setInterval(_chatPollFastMs);
	if (shown)
		return;
	for (const OnlineChatLine& line : added)
		emit chatLineReceived(line.user(), _chat->titleOf(line), line.text(),
		                      _chat->kindOf(line) == QLatin1String("server"));
}

void ChessConnector::withdrawRematch()
{
	if (_rematchChallengeId.isEmpty())
		return;
	const QString challengeId = std::exchange(_rematchChallengeId, QString());
	if (_onlineClient) _onlineClient->cancelChallenge(challengeId);
}

void ChessConnector::endGame()
{
	// BL-36: our rematch challenge goes with the game it was made from (first: cancelChallenge stops the
	// stream too).
	withdrawRematch();
	_startTiming.cancel(); // e.g. a Lichess game that couldn't be played here, left before its first frame
	_leaveAfterResign.stop(); // also when the game is left another way (Home again, switch user)
	cancelPremove();
	resetMoveHistoryCache();
	setFlaggedKing(-1);
	_resignAfterEngineMove = false;
	setPendingOffer({});
	setOpponentGone(false);
	setReconnecting(false);
	_firstMove->stop();
	keepGameOnLeave(); // an unfinished local game stays in the library as it is: Continue offers it
	_clock->stop();
	if (!_onlineGameId.isEmpty()) {
		if (_onlineClient) _onlineClient->stopStream();
		_onlineGameId.clear();
		resetChat(); // LI-08
		_afterHeldMoves.clear();
		_listAfterPromotion.reset();
		emit isOnlineGameChanged();
	}

	stopRobot();
	_promotionPending = false;
	_player = nullptr;
	restartGame(Chess::StartPosition()); // Home: no game, the standard board
	_gameOver = false;
	_reviewIndex = -1;
	if (!_gameResult.isEmpty()) setResult({}, {});
	EmitMoveCountUpdates();
	emit IsOnPlayerModeChanged();
	clearPossibleMoves();
	_recordId.clear();
	_replayResult.clear();
	_keptOnlineGame = {};
	_unkeptGame.reset();
	resetRobots();
	setGameMode({}, {});
}

void ChessConnector::switchUser()
{
	endGame(); // keeps the game for the user who played it
	// LI-09: a quick pairing seek is this profile's. The profile picker keeps its Lichess token, so a
	// new token wouldn't end it, and a game paired meanwhile would start behind the picker.
	if (_onlineClient)
		_onlineClient->cancelSeek();
	if (_userManager)
		_userManager->logout();
}

// BL-19: the library's record of the game on the board. Made at its first move (a game without one
// isn't kept), then written with every move, takeback, the result and when it is left; a Lichess game
// only once its result came (LI-14); a replay has none.
void ChessConnector::updateRecord()
{
	if (!_library)
		return;
	if (isOnlineGame()) {
		keepOnlineGame();
		return;
	}
	if (_gameMode != QLatin1String("computer") && _gameMode != QLatin1String("local") && _gameMode != QLatin1String("robots"))
		return;
	const auto& record = _game->GetGameRecord();
	if ((int)record.size() <= _forkPly && _recordId.isEmpty())
		return; // no move of its own yet (a fork: past the moves it began with)
	GameRecord r;
	if (!_recordId.isEmpty())
		if (const auto kept = _library->find(_recordId))
			r = *kept;
	r.id = _recordId;
	r.kind = _robotsGame ? QStringLiteral("robots") : _wasVsComputer ? QStringLiteral("computer") : QStringLiteral("local");
	r.finished = !_gameResult.isEmpty();
	r.startedAt = _recordStarted;
	if (!r.finished)
		r.finishedAt = QDateTime();
	else if (!r.finishedAt.isValid())
		r.finishedAt = QDateTime::currentDateTime();
	r.playerPlaysWhite = _config.playerPlaysWhite;
	r.opponentName = _opponentName;
	r.opponentUserId = _opponentUserId;
	r.level = _wasVsComputer && !_robot->character() ? _robot->level() : 0;
	r.character = _wasVsComputer ? _robot->gameCharacter() : GameCharacter();
	r.engines = _wasVsComputer ? _robot->engines() : RobotEngines();
	r.white = _robotsGame ? _whiteRobot->side() : RobotSide();
	r.black = _robotsGame ? _robot->side() : RobotSide();
	if (_avatarProvider) {
		r.playerAvatar = _avatarProvider->playerRawName();
		r.opponentAvatar = _avatarProvider->opponentRawName();
	}
	if (_clock->enabled()) {
		r.clockLimitSec = _clockLimitSec;
		r.clockIncSec = _clockIncSec;
		r.whiteMs = _clock->remainingMs(true);
		r.blackMs = _clock->remainingMs(false);
	} else {
		r.clockLimitSec = r.clockIncSec = 0;
		r.whiteMs = r.blackMs = 0;
	}
	setRecordPosition(r);
	r.result = r.finished ? _gameResult.section(' ', 0, 0) : QString();
	r.resultText = r.finished ? _resultText : QString();
	r.resultRecorded = _resultRecorded;
	r.undoCount = _undoCount;
	r.forkOfId = _forkOfId;
	r.forkPly = _forkPly;
	_recordId = _library->put(r);
}

void ChessConnector::setRecordPosition(GameRecord& r) const
{
	r.setStartPosition(_game->GetStartPosition());
	r.moves.clear();
	for (const auto& m : _game->GetGameRecord())
		r.moves.append(QString::fromStdString(m.ToUciString()));
	r.fen = QString::fromStdString(_game->MakeFen());
}

// LI-14: an online game is kept once its result came here (the owner's decision), never while it goes on, nor
// an aborted one (Lichess doesn't count it either). One record per game, <server>-<id> (lichess-<id>): written
// again (a game joined after it ended) it replaces itself, its analysis kept while its moves are the same.
// LI-18 step 4: with its server's id and name and its page, so it needs no plugin later.
void ChessConnector::keepOnlineGame()
{
	const QString result = _gameResult.section(' ', 0, 0);
	if (result.isEmpty() || result == QLatin1String("*") || _onlineGameId.isEmpty() || plyCount() == 0 || !_onlineClient)
		return;
	const OnlineServer& server = _onlineClient->server();
	GameRecord r;
	r.id = GameRecord::onlineRecordId(server.id(), _onlineGameId);
	if (const auto kept = _library->find(r.id))
		r = *kept;
	r.kind = QStringLiteral("online");
	r.finished = true;
	const qint64 created = _onlineGameFull.value(QStringLiteral("createdAt")).toInteger();
	r.startedAt = created > 0 ? QDateTime::fromMSecsSinceEpoch(created) : _recordStarted;
	if (!r.finishedAt.isValid())
		r.finishedAt = QDateTime::currentDateTime();
	r.playerPlaysWhite = _config.playerPlaysWhite;
	r.opponentName = _opponentName;
	r.opponentUserId.clear();
	r.level = 0;
	if (_avatarProvider)
		r.playerAvatar = _avatarProvider->playerRawName();
	const QJsonObject clock = _onlineGameFull.value(QStringLiteral("clock")).toObject();
	r.clockLimitSec = clock.value(QStringLiteral("initial")).toInt() / 1000;
	r.clockIncSec = clock.value(QStringLiteral("increment")).toInt() / 1000;
	r.whiteMs = r.blackMs = 0; // nothing to go on with
	setRecordPosition(r);
	r.result = result;
	r.resultText = _resultText;
	r.resultRecorded = _resultRecorded;
	const bool white = _config.playerPlaysWhite;
	r.online = OnlineGameInfo(server.id(), server.name(), server.gameUrl(_onlineGameId), _onlineGameId,
		_onlineGameFull.value(QStringLiteral("rated")).toBool(),
		_onlineGameFull.value(QStringLiteral("speed")).toString(),
		_onlineGameFull.value(QStringLiteral("daysPerTurn")).toInt(),
		white ? _lichessMe : _lichessOpponent, white ? _lichessOpponent : _lichessMe);
	_recordId = r.id; // before put(): its gamesChanged refreshes the board's analysis, which looks for it
	_library->put(r);
}

// Leaving (Home, switch user, closing the app): the game as it stands. A pawn still waiting for its
// piece hasn't moved yet.
void ChessConnector::keepGameOnLeave()
{
	if (_promotionPending && _game->GetMoveCount() > 0) {
		_promotionPending = false;
		_game->UndoMove();
	}
	updateRecord();
}

void ChessConnector::replayMoves(const QStringList& uciMoves)
{
	_resuming = true;
	const auto resumed = qScopeGuard([this] { _resuming = false; });
	if (!GameRecord::playOn(*_game, uciMoves))
		qWarning() << "replayMoves: a kept move can't be played; the game stops before it";
}

// An unfinished kept game goes on: vs the robot as its character (BL-54) or at the game's own level (lastLevel
// may have changed since: another profile), or two players with the opponent's profile when it still exists (else as
// Guest, under the name it had). The times as they were left, paused until the page is open (pageOpened).
bool ChessConnector::continueGame(const QString& gameId, bool withoutItsEngine)
{
	const auto rec = _library ? _library->find(gameId) : std::nullopt;
	if (!rec || rec->finished || rec->isOnline() || rec->moves.isEmpty()) // a Lichess game goes on on Lichess (LI-04)
		return false;
	// BL-06 step 3: against its own engine; one that isn't there any more asks first, then the bundled one.
	if (const auto gone = goneRobot(*rec); gone && !withoutItsEngine) {
		askContinueWithoutEngine(*rec, *gone);
		return false;
	}
	// All of its moves, or the game isn't touched: going on from fewer would keep only those (the record
	// is written again with the next move).
	if (!rec->replay()) {
		qWarning() << "continueGame: a kept move of" << gameId << "can't be played";
		emit keptGameFailed(QStringLiteral("Couldn't continue the game: one of its moves can't be played."));
		return false;
	}
	const bool robot = rec->kind == QLatin1String("computer");
	const bool robots = rec->isRobots(); // BL-52
	const bool characterLeaves = robot && rec->character.plays() && goneRobot(*rec);
	_startTiming.begin(robots ? QStringLiteral("continue robot vs robot")
		: robot ? QStringLiteral("continue vs Robot") : QStringLiteral("continue two players"));

	QString opponentName = rec->opponentName.isEmpty() || characterLeaves ? (robot ? QStringLiteral("Robot") : QStringLiteral("Guest")) : rec->opponentName;
	QString opponentId;
	if (!robot && !rec->opponentUserId.isEmpty() && _userManager) {
		const QString profileName = _userManager->nameOf(rec->opponentUserId);
		if (!profileName.isEmpty()) { // still there (perhaps renamed); else the name it had, as a Guest
			opponentName = profileName;
			opponentId = rec->opponentUserId;
		}
	}

	resetMoveHistoryCache();
	_wasVsComputer = robot;
	beginGame(false);
	_recordId = rec->id;
	_recordStarted = rec->startedAt;
	_undoCount = rec->undoCount;
	_forkOfId = rec->forkOfId;
	_forkPly = rec->forkPly;
	_gameDate = rec->startedAt.date();
	_resultRecorded = rec->resultRecorded; // mated, undone and left: the mate counted already
	_robotsGame = robots;
	_robotsPaused = robots; // it goes on with Go on
	if (robots) {
		resumeSeat(_whiteRobot, rec->white, rec->plyCount());
		resumeSeat(_robot, rec->black, rec->plyCount());
		emit robotsPausedChanged();
	} else if (robot) {
		resumeSeat(_robot, RobotSide(rec->level, rec->character, rec->engines), rec->plyCount());
		if (_robot->level() != _config.lastLevel) {
			_config.lastLevel = _robot->level();
			emit lastLevelChanged();
		}
	} else
		_robot->leave();
	_config.playerPlaysWhite = rec->playerPlaysWhite;
	emit playerPlaysWhiteChanged();
	if (robots)
		showRobotAvatars();
	else if (_avatarProvider)
		_avatarProvider->restore(rec->playerAvatar, rec->opponentAvatar, robot && !_robot->character());

	stopRobot();
	_startTiming.step("stop engine");
	_promotionPending = false;
	_player = nullptr;
	_reviewIndex = -1;
	restartGame(rec->startPosition());
	replayMoves(rec->moves);
	_gameOver = false;
	if (!_gameResult.isEmpty()) setResult({}, {});

	_clockLimitSec = rec->clockLimitSec;
	_clockIncSec = rec->clockIncSec;
	startClock();
	if (_clock->enabled()) {
		_clock->pause();
		_clock->setSnapshot(rec->whiteMs, rec->blackMs, _game->IsWhiteMove(), clockPly() >= 2);
	}

	buildFullHistoryCache();
	_startTiming.step("load");
	EmitMoveCountUpdates();
	emit IsOnPlayerModeChanged();

	if (robots) {
		seatRobots();
		_startTiming.step("start engine");
		return true;
	}
	if (robot) {
		_engineAutoPlay = true;
		startRobot();
		if (robotToMove() && !_promotionPending)
			askRobot();
		_startTiming.step("start engine");
	}
	setGameMode(robot ? QStringLiteral("computer") : QStringLiteral("local"), opponentName, opponentId);
	return true;
}

// Play from here (BL-19 step 4): the kept game's first `ply` moves, when they can be played and the
// game isn't over after them.
std::optional<ChessConnector::StartFrom> ChessConnector::startFrom(const QString& gameId, int ply) const
{
	const auto rec = _library ? _library->find(gameId) : std::nullopt;
	if (!rec || rec->isOnline() || ply < 1 || ply > rec->plyCount()) // LI-14: a Lichess game isn't Played from here
		return std::nullopt;
	const QStringList moves = rec->moves.mid(0, ply);
	const auto game = rec->replay(ply);
	if (!game || game->IsCheckMate() || game->FindDraw() != DrawReason::None)
		return std::nullopt;
	return StartFrom{ rec->id, ply, moves, rec->startPosition() };
}

QVariantMap ChessConnector::playFromHere() const
{
	// Only while reviewing (step 4b): a replay, or a robot / two-player game stepped back once it is
	// over; a game still going on isn't forked (the owner, 2026-11-17).
	const bool replay = _gameMode == QLatin1String("replay");
	const bool local = _gameMode == QLatin1String("computer") || _gameMode == QLatin1String("local") || _robotsGame;
	if (isOnlineGame() || !(replay || (local && reviewMode() && !_gameResult.isEmpty())))
		return {};
	const int ply = shownPly();
	const auto from = startFrom(_recordId, ply);
	if (!from)
		return {};
	const auto rec = _library->find(from->gameId);
	return QVariantMap{
		{ QStringLiteral("gameId"),      from->gameId },
		{ QStringLiteral("ply"),         ply },
		{ QStringLiteral("move"),        shownMove() },
		{ QStringLiteral("whiteToMove"), ply % 2 == 0 },
		// BL-06 step 3: the setup dialog offers the game's engine first; BL-54: or its character
		{ QStringLiteral("engineId"),    rec && rec->kind == QLatin1String("computer") ? keptEngineId(rec->robotSides().first()) : QString() },
		{ QStringLiteral("characterId"), rec && rec->character.plays() && _characters && _characters->canPlay(rec->character.id())
		                                     ? rec->character.id() : QString() },
		{ QStringLiteral("chess960"),    from->start.IsChess960() }, // not every character plays it
	};
}

bool ChessConnector::startComputerGameFrom(const QString& gameId, int ply, int level, int side, int limitSec, int incSec,
                                           const QString& engineId)
{
	_startFrom = startFrom(gameId, ply);
	if (!_startFrom)
		return false;
	startComputerGame(level, side, limitSec, incSec, StandardGame, engineId); // the moves go on the board after its restart
	return true;
}

bool ChessConnector::startCharacterGameFrom(const QString& gameId, int ply, const QString& characterId, int side,
                                            int limitSec, int incSec)
{
	_startFrom = startFrom(gameId, ply);
	if (!_startFrom)
		return false;
	return startCharacterGame(characterId, side, limitSec, incSec);
}

bool ChessConnector::startLocalGameFrom(const QString& gameId, int ply, bool playerPlaysWhite, const QString& opponentUserId,
                                        int limitSec, int incSec)
{
	_startFrom = startFrom(gameId, ply);
	if (!_startFrom)
		return false;
	startLocalGame(playerPlaysWhite, opponentUserId, limitSec, incSec);
	return true;
}

void ChessConnector::applyStartFrom()
{
	if (!_startFrom)
		return;
	const StartFrom from = std::move(*_startFrom);
	_startFrom.reset();
	replayMoves(from.moves);
	_forkOfId = from.gameId;
	_forkPly = _game->GetMoveCount();
	buildFullHistoryCache();
}

int ChessConnector::clockPly() const
{
	return std::max(0, _game->GetMoveCount() - _forkPly);
}

// A kept game as a replay: the board at the start position, then its moves one by one (HistoryPlayer).
bool ChessConnector::openGame(const QString& gameId)
{
	const auto rec = _library ? _library->find(gameId) : std::nullopt;
	return rec && openRecord(*rec, true);
}

bool ChessConnector::openRecentGame(const QString& recordId)
{
	if (_library && _library->find(recordId))
		return openGame(recordId); // kept here, perhaps with its analysis
	const auto game = _recentGames ? _recentGames->find(recordId) : std::nullopt;
	if (!game)
		return false;
	auto rec = game->record();
	if (!rec) {
		emit keptGameFailed(QStringLiteral("Couldn't open the game: one of its moves can't be played."));
		return false;
	}
	if (_avatarProvider)
		rec->playerAvatar = _avatarProvider->playerRawName();
	return openRecord(*rec, false);
}

// The record as a replay on the board. kept: it is the library's; else it is only looked at (LI-15).
bool ChessConnector::openRecord(const GameRecord& record, bool kept)
{
	const GameRecord* const rec = &record;
	const QString gameId = rec->id;
	if (rec->moves.isEmpty())
		return false;
	if (!rec->replay()) {
		qWarning() << "openGame: a kept move of" << gameId << "can't be played";
		emit keptGameFailed(QStringLiteral("Couldn't open the game: one of its moves can't be played."));
		return false;
	}
	_startTiming.begin(QStringLiteral("open a kept game"));
	beginGame(false); // nothing of the game before carries over (its fork, takebacks, a Lichess rematch)
	_wasVsComputer = rec->kind == QLatin1String("computer");
	if (rec->isRobots()) {
		_replayRobots = std::pair(rec->white, rec->black);
		_playerAvatarLent = true;
	}
	_clock->stop();
	stopRobot();
	resetMoveHistoryCache();
	_config.playerPlaysWhite = rec->playerPlaysWhite;
	emit playerPlaysWhiteChanged();
	if (_avatarProvider)
		_avatarProvider->restore(rec->playerAvatar, rec->opponentAvatar,
			rec->kind == QLatin1String("computer") && !rec->character.plays());
	if (rec->isOnline()) {
		// LI-14: the cards show the Lichess players as the game did (LI-07), the opponent's flair as their avatar.
		_keptOnlineGame  = rec->online;
		_lichessMe       = rec->online.player(rec->playerPlaysWhite);
		_lichessOpponent = rec->online.player(!rec->playerPlaysWhite);
		if (_avatarProvider)
			_avatarProvider->setOpponentOnline(_lichessOpponent.flairUrl());
	}
	_promotionPending = false;
	_player = nullptr;
	std::vector<std::string> uci;
	for (const auto& m : rec->moves)
		uci.push_back(m.toStdString());
	try {
		_resuming = true;
		_loadingRecord = true;
		const auto done = qScopeGuard([this] { _resuming = false; _loadingRecord = false; });
		restartGame(rec->startPosition()); // LoadMoves plays them from the game's start
		_game->LoadMoves(uci);
	}
	catch (const std::exception& ex) {
		qWarning() << "openGame: the kept moves can't be played:" << ex.what();
		restartGame(Chess::StartPosition());
		return false;
	}
	_player = _game->MakePlayer();
	_gameDate = rec->startedAt.date();
	_replayResult = rec->result;
	_robot->showEngines(rec->engines, rec->kind == QLatin1String("computer") ? keptEngineId(rec->robotSides().first()) : QString());
	if (kept)
		_recordId = rec->id;
	else
		_unkeptGame = record;
	_gameOver = false;
	_reviewIndex = -1;
	setFlaggedKing(-1);
	if (!_gameResult.isEmpty()) setResult({}, {});
	buildFullHistoryCache();
	_startTiming.step("load");
	emit IsOnPlayerModeChanged();
	EmitMoveCountUpdates();
	setGameMode(QStringLiteral("replay"), rec->opponentName, rec->opponentUserId);
	return true;
}

ChessConnector::~ChessConnector()
{
	keepGameOnLeave(); // closing the app during a local game: Continue offers it next time

	stopRobot();
	_robot->waitForStopped();
	_whiteRobot->waitForStopped();
	qDebug() << "Game Exited.";
}

