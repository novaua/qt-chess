#ifndef CHESSCONNECTOR_H
#define CHESSCONNECTOR_H

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include "MovesGen.h"
#include <QTimer>
#include <functional>
#include <map>
#include <optional>
#include <utility>

#include "Game.h"
#include "boardpieces.h"
#include "movelistmodel.h"
#include "movegate.h"
#include "gameclock.h"
#include "frametrace.h"
#include "claimwin.h"
#include "chatmodel.h"
#include "firstmovetimer.h"
#include "robotseat.h"
#include "AppConfig.h"
#include "AvatarProvider.h"
#include "UserManager.h"
#include "OnlineClient.h"
#include "OnlineHub.h"
#include "gamelibrary.h"
#include "gameanalyzer.h"
#include "gameanalysis.h"
#include "gamepgn.h"
#include "robotcharacter.h"

class CharacterList;
class EngineList;
class RecentGames;

class ChessConnector : public QObject
{
	Q_OBJECT
		Q_PROPERTY(int MoveCount READ MoveCount NOTIFY moveCountChanged)
		Q_PROPERTY(QStringList PossibleMoves READ PossibleMoves WRITE setPossibleMoves NOTIFY PossibleMovesChanged)
		// The pieces of the position on the board (the reviewed one while reviewing), one row per
		// piece that keeps its id while it moves: { pieceId, square, piece, taken } (BoardPieces).
		Q_PROPERTY(QAbstractItemModel* Pieces READ pieces CONSTANT)
		Q_PROPERTY(int SelectedSquare READ selectedSquare NOTIFY PossibleMovesChanged) // the piece whose moves show, or -1
		Q_PROPERTY(int MovableColor READ movableColor NOTIFY movableColorChanged) // whose pieces the player can move (or premove) now: 0 none, 1 White, 2 Black
		// LI-05: a move picked during the robot's or the Lichess opponent's turn, played when it comes
		// if it is legal then. Its two squares, or -1. Hidden (-1) while reviewing: it is kept, and played
		// once the board is back at the live position.
		Q_PROPERTY(int PremoveFrom READ premoveFrom NOTIFY premoveChanged)
		Q_PROPERTY(int PremoveTo   READ premoveTo   NOTIFY premoveChanged)
		Q_PROPERTY(bool PremoveDots READ premoveDots NOTIFY PossibleMovesChanged) // the dots are where a premove may go
		// BL-21: per square, whether the move there takes a piece: the other side's piece is there, or en
		// passant (an empty square). The board marks those with corners instead of a dot.
		Q_PROPERTY(QList<bool> CaptureSquares READ captureSquares NOTIFY PossibleMovesChanged)
		Q_PROPERTY(int IsWhiteMove READ IsWhiteMove NOTIFY IsWhiteMoveChanged)
		Q_PROPERTY(int IsOnPlayerMode READ IsOnPlayerMode NOTIFY IsOnPlayerModeChanged)
		Q_PROPERTY(int LastLevel    READ lastLevel    NOTIFY lastLevelChanged)
		Q_PROPERTY(QVariantList Levels READ levels CONSTANT)
		// BL-06: the robot's engine in the game on the board (a replay: the kept game's): "Stockfish 17.1",
		// "Lc0 v0.32.1" (step 3: "Lc0 v0.32.1, then Stockfish 17.1" after a Continue without it);
		// RobotEngineBundled: the bundled one all along, whose levels have their Elo. RobotEngineId: its id in
		// `Engines` ("" when it isn't listed any more): the levels help, Play from here's choice.
		Q_PROPERTY(QString RobotEngineName READ robotEngineName NOTIFY robotEngineChanged)
		Q_PROPERTY(bool RobotEngineBundled READ robotEngineBundled NOTIFY robotEngineChanged)
		Q_PROPERTY(QString RobotEngineId READ robotEngineId NOTIFY robotEngineChanged)
		// BL-54: the character the player plays against now (RobotCharacter::toVariant: name, strength, bio, …);
		// {} vs a level, in a replay and in other games.
		Q_PROPERTY(QVariantMap Character READ character NOTIFY gameInfoChanged)
		Q_PROPERTY(int LastMoveFrom READ lastMoveFrom NOTIFY lastMoveChanged)
		Q_PROPERTY(int LastMoveTo   READ lastMoveTo   NOTIFY lastMoveChanged)
		// Pieces taken in the position on the board, in value order P N B R Q: "P" white, "p" black.
		Q_PROPERTY(QStringList CapturedByDark  READ capturedByDark  NOTIFY capturedChanged)
		Q_PROPERTY(QStringList CapturedByLight READ capturedByLight NOTIFY capturedChanged)
		Q_PROPERTY(int MaterialBalance READ materialBalance NOTIFY capturedChanged) // White minus Black, in pawns
		Q_PROPERTY(bool EngineThinking    READ engineThinking    NOTIFY engineThinkingChanged)
		// BL-52, robot vs robot (GameMode "robots"): nobody plays, White is at the bottom; PlayerName and the player's
		// avatar are White's. Paused: no move until pauseRobots(false); also after Continue and when an engine fails.
		// Robots: the two, White first, on the board or in a replay of such a game ([] in others): { name (a character's,
		// or the engine's), level (0: a character), engineName, engineBundled, engineId (in Engines; "": gone), strength,
		// bio (a character's) }.
		Q_PROPERTY(QVariantList Robots READ robots NOTIFY gameInfoChanged)
		Q_PROPERTY(bool RobotsPaused READ robotsPaused NOTIFY robotsPausedChanged)
		Q_PROPERTY(int  RobotsSpeed  READ robotsSpeed WRITE setRobotsSpeed NOTIFY robotsSpeedChanged) // RobotsPace
		Q_PROPERTY(bool RobotsBullet READ robotsBullet NOTIFY gameInfoChanged) // a robot vs robot game with a Bullet clock
		Q_PROPERTY(bool UseFen            READ useFen            WRITE setUseFen NOTIFY useFenChanged)
		Q_PROPERTY(bool PlayerPlaysWhite  READ playerPlaysWhite  NOTIFY playerPlaysWhiteChanged)
		// One row per move number: { n, wPly, wPiece, wText, bPly, bPiece, bText } (MoveListModel);
		// a move changes one row, not the whole list.
		Q_PROPERTY(QAbstractItemModel* MoveHistory READ moveHistory CONSTANT)
		Q_PROPERTY(int  ShownPly      READ shownPly      NOTIFY reviewStateChanged) // moves on the board now
		Q_PROPERTY(QString ShownMove  READ shownMove     NOTIFY reviewStateChanged) // the move on the board, e.g. "12. Nf3", "12… exd5"; "" at the start
		Q_PROPERTY(int  PlyCount      READ plyCount      NOTIFY moveHistoryChanged) // moves in the list
		Q_PROPERTY(QString      GameResult  READ gameResult  NOTIFY gameResultChanged)
		Q_PROPERTY(bool ReviewMode    READ reviewMode    NOTIFY reviewStateChanged)
		// BL-19 step 4b: the position shown can be played from (playFromHere()): the Play from here button
		Q_PROPERTY(QVariantMap PlayFromHere READ playFromHere NOTIFY playFromHereChanged)
		// LI-01A: the game on the board is Chess960, and its start position's number (0-959; -1 standard)
		Q_PROPERTY(bool Chess960            READ chess960            NOTIFY startPositionChanged)
		Q_PROPERTY(int  StartPositionNumber READ startPositionNumber NOTIFY startPositionChanged)
		Q_PROPERTY(bool CanReviewPrev READ canReviewPrev NOTIFY reviewStateChanged)
		Q_PROPERTY(bool CanReviewNext READ canReviewNext NOTIFY reviewStateChanged)
		Q_PROPERTY(bool IsOnlineGame  READ isOnlineGame  NOTIFY isOnlineGameChanged)
		Q_PROPERTY(bool CanRematch    READ canRematch    NOTIFY canRematchChanged)
		// LI-16: the Lichess game on the board was paired by Quick pairing: newOpponent() seeks again.
		Q_PROPERTY(bool CanSeekAgain  READ canSeekAgain  NOTIFY canRematchChanged)
		// A rematch of a local game (the robot, two players) gives the player the other colour; Settings →
		// Gameplay (AppSettings.rematchSwapsColours binds it), on by default. A Lichess rematch always swaps.
		Q_PROPERTY(bool RematchSwapsColours READ rematchSwapsColours WRITE setRematchSwapsColours NOTIFY rematchSwapsColoursChanged)
		Q_PROPERTY(int  FlaggedKing   READ flaggedKing   NOTIFY flaggedKingChanged) // square of a king that resigned / lost on time, or -1
		Q_PROPERTY(int  CheckedKing   READ checkedKing   NOTIFY lastMoveChanged)    // square of the king in check on the board, or -1
		// The game on screen: "" (none: Home), "computer", "local" (two players), "robots" (BL-52), "replay" (a kept game, BL-19), "online"
		Q_PROPERTY(bool    InGame    READ inGame    NOTIFY gameInfoChanged)
		Q_PROPERTY(QString GameMode  READ gameMode  NOTIFY gameInfoChanged)
		Q_PROPERTY(QString GameTitle READ gameTitle NOTIFY gameInfoChanged) // e.g. "vs Robot · Level 3", "vs Ember", "Alice vs Bob"
		// The bottom player card and the top one. LI-07: in a Lichess game the Lichess players, as
		// lichess.org shows them: the name (the player's Lichess name, not the profile's), the title ("GM",
		// "BOT", "" for none) and the detail line: the opponent's rating ("1523?" when provisional), the
		// player's profile name (when it isn't the Lichess one) and rating, joined by a middle dot ("Ninja", "1523?"). Other games:
		// the profile's name and no title or detail (the robot's detail is its level, in QML).
		Q_PROPERTY(QString PlayerName     READ shownPlayerName NOTIFY gameInfoChanged)
		Q_PROPERTY(QString OpponentName   READ opponentName    NOTIFY gameInfoChanged)
		Q_PROPERTY(QString PlayerTitle    READ playerTitle     NOTIFY gameInfoChanged)
		Q_PROPERTY(QString OpponentTitle  READ opponentTitle   NOTIFY gameInfoChanged)
		Q_PROPERTY(QString PlayerDetail   READ playerDetail    NOTIFY gameInfoChanged)
		Q_PROPERTY(QString OpponentDetail READ opponentDetail  NOTIFY gameInfoChanged)
		// LI-11: the player's Lichess flair (an image URL) in a Lichess game, "" without one; shown small after
		// the name. The opponent's flair is their avatar (AvatarProvider.opponentUrl).
		Q_PROPERTY(QString PlayerFlair    READ playerFlair     NOTIFY gameInfoChanged)
		// LI-20: a rated online game's change of the player's rating, once the server has told it (after the
		// end): { rating: the new one, diff: +8 / -8 / 0 }; {} before, in a casual game and in other games.
		Q_PROPERTY(QVariantMap PlayerRatingChange READ playerRatingChange NOTIFY gameInfoChanged)
		// LI-14: the online game on the board, played or a kept one replayed: its page; "" otherwise.
		Q_PROPERTY(QString OnlineGameUrl READ onlineGameUrl  NOTIFY gameInfoChanged)
		Q_PROPERTY(QString OnlineGameHost READ onlineGameHost NOTIFY gameInfoChanged) // its host: "Open on lichess.org"
		// LI-32: that game's opponent's public page, when the server says they have one (gameFull's "profile":
		// Viger Chess's accounts, not its guests; Lichess never says it) and its plugin is loaded; else "".
		Q_PROPERTY(QString OpponentProfileUrl READ opponentProfileUrl NOTIFY gameInfoChanged)
		// LI-18 step 5: the server of that game (its name, its traits), while its plugin is loaded; else null.
		Q_PROPERTY(OnlineServer* GameServer READ gameServer NOTIFY gameInfoChanged)
		Q_PROPERTY(QString ResultText READ resultText NOTIFY gameResultChanged) // e.g. "Bob wins by checkmate"
		Q_PROPERTY(QString PendingOffer READ pendingOffer NOTIFY pendingOfferChanged) // Lichess opponent offers: "", "draw", "takeback", "rematch"
		Q_PROPERTY(bool CanOfferDraw    READ canOfferDraw    NOTIFY canOfferDrawChanged) // Lichess: from ply 2, then 20 plies after our last offer; not before the server's own limit (LI-33)
		Q_PROPERTY(bool TakebackUsed    READ takebackUsed    NOTIFY takebackUsedChanged) // LI-33: the server would refuse another request before our next move
		Q_PROPERTY(bool OpponentGone    READ opponentGone    NOTIFY opponentGoneChanged)
		Q_PROPERTY(bool Reconnecting    READ reconnecting    NOTIFY reconnectingChanged) // LI-06: the Lichess game's connection is lost
		// BL-10: a challenge can be accepted now: not during a running real-time Lichess game (the
		// player finishes it first); a robot, two-player or correspondence game is left for it.
		Q_PROPERTY(bool CanAcceptChallenge READ canAcceptChallenge NOTIFY canAcceptChallengeChanged)
		// The opponent left: the seconds until Lichess allows claiming the win, counting down; -1 = not said.
		// CanClaimVictory: now, and on the opponent's turn, the only time Lichess takes the claim (ClaimWin).
		Q_PROPERTY(int  ClaimWinSeconds READ claimWinSeconds NOTIFY claimWinSecondsChanged)
		// LI-26: an online game's first move awaited: the seconds the side to move has left before the server
		// aborts the game; -1 none.
		Q_PROPERTY(int  FirstMoveSeconds READ firstMoveSeconds NOTIFY firstMoveSecondsChanged)
		Q_PROPERTY(bool CanClaimVictory READ canClaimVictory NOTIFY canClaimVictoryChanged)
		// LI-08: the online game's chat. Chat: the lines ({ who, title, text, kind }, kind "opponent", "mine" or "server").
		// ChatAvailable: an online game on the board (finished too, until it is left) whose server has chat and whose
		// opponent isn't the AI. ChatMuted: "Chat off" for this game. ChatPhrases: the preset phrases still to offer
		// (lichess.org's: one group while the game goes on, another once it is over, each gone once one of it was sent).
		// ChatPhrasesOnly (LI-30): a game on a server with guests (Viger Chess) where either player is one (no
		// "profile"): only the nine phrases go there, so ChatPhrases is all nine, all the time, and nothing is typed.
		// ChatUnread: lines not ours that came while ChatOpen (the window) was false.
		Q_PROPERTY(QAbstractItemModel* Chat READ chat CONSTANT)
		Q_PROPERTY(bool ChatAvailable READ chatAvailable NOTIFY chatChanged)
		Q_PROPERTY(bool ChatMuted READ chatMuted NOTIFY chatChanged)
		Q_PROPERTY(QStringList ChatPhrases READ chatPhrases NOTIFY chatChanged)
		Q_PROPERTY(bool ChatPhrasesOnly READ chatPhrasesOnly NOTIFY chatChanged)
		Q_PROPERTY(int ChatUnread READ chatUnread NOTIFY chatUnreadChanged)
		Q_PROPERTY(bool ChatOpen READ chatOpen WRITE setChatOpen NOTIFY chatOpenChanged)
		// BL-17: an unfinished Lichess game is being rejoined (continueOnlineGame) until its game
		// starts, it fails (gameStartFailed) or it is dropped (cancelOnlineStart, another profile).
		Q_PROPERTY(bool StartingOnlineGame READ startingOnlineGame NOTIFY startingOnlineGameChanged)
		// BL-16: that game's id, for the one card that shows "Starting…"; empty when none is.
		Q_PROPERTY(QString StartingGameId READ startingGameId NOTIFY startingOnlineGameChanged)
		// BL-16: the Lichess challenge acceptChallenge() is accepting, until its game starts, Lichess refuses
		// it or it is dropped (cancelOnlineStart, another profile); "" when none. One for the bar and the Online page.
		Q_PROPERTY(QString AcceptingChallengeId READ acceptingChallengeId NOTIFY acceptingChallengeChanged)
		Q_PROPERTY(GameClock* Clock READ clock CONSTANT) // the game's clocks; Clock.enabled false: none
		// BL-19 step 6, the engine's analysis of a kept game (GameAnalyzer): one at a time, in the background.
		// AnalysisDepth: Settings → Computer (AppSettings.analysisDepth binds it). AnalysisDone of
		// AnalysisTotal positions searched while Analysing.
		Q_PROPERTY(int     AnalysisDepth  READ analysisDepth  WRITE setAnalysisDepth NOTIFY analysisDepthChanged)
		Q_PROPERTY(bool    Analysing      READ analysing      NOTIFY analysisChanged)
		Q_PROPERTY(QString AnalysisGameId READ analysisGameId NOTIFY analysisChanged)
		Q_PROPERTY(int     AnalysisDone   READ analysisDone   NOTIFY analysisProgressChanged)
		Q_PROPERTY(int     AnalysisTotal  READ analysisTotal  NOTIFY analysisProgressChanged)
		// BL-19 step 7, the analysis of the game on the board. CanAnalyse: a kept game that is over (or a
		// replay) with a move, not being analysed now. AnalysingThisGame: the running analysis is of it.
		// Analysis: {} without one, else { depth, white, black } with each side's { accuracy (-1: no
		// move), inaccuracies, mistakes, blunders }. ShownAnalysis: the position on the board, {} without
		// an analysis, else { evalText ("+0.4", "#3", "1-0"), whitePercent (White's win chance 0-100), and
		// for the move that led there: mark ("?!", "?", "??", ""), judgement ("Blunder"), best (its SAN
		// when the move was judged and the engine's was another), and the board's arrows with best:
		// playedFrom / playedTo (the move played) and bestFrom / bestTo (the engine's), the squares
		// 0 = a1 … 63 = h8, -1 without them }.
		Q_PROPERTY(bool        CanAnalyse        READ canAnalyse        NOTIFY boardAnalysisChanged)
		Q_PROPERTY(bool        AnalysingThisGame READ analysingThisGame NOTIFY boardAnalysisChanged)
		Q_PROPERTY(QVariantMap Analysis          READ boardAnalysis     NOTIFY boardAnalysisChanged)
		Q_PROPERTY(QVariantMap ShownAnalysis     READ shownAnalysis     NOTIFY shownAnalysisChanged)
		// --screenshot mode: { scene, moves, black, dark, width, height }; empty in a normal run
		Q_PROPERTY(QVariantMap ScreenshotScene READ screenshotScene CONSTANT)
public:
	explicit ChessConnector(QObject* parent = nullptr);
	~ChessConnector();

	void setAvatarProvider(AvatarProvider* ap) { _avatarProvider = ap; }
	void setUserManager(UserManager* um);
	// LI-18: the online servers. The game is played on the hub's current client (a game that starts on another,
	// e.g. the seek of a server left on the Online page, makes that one current); the others' game signals are
	// ignored (step 5b).
	void setOnlineHub(OnlineHub* hub);
	void setGameLibrary(GameLibrary* library); // BL-19: where the local games are kept
	void setRecentGames(const RecentGames* games) { _recentGames = games; } // LI-15: openRecentGame's
	// BL-06: the engines; a robot game or an analysis takes the engine used now when it starts.
	void setEngines(EngineList* engines) { _engines = engines; _robot->setEngines(engines); _whiteRobot->setEngines(engines); }
	void setCharacters(CharacterList* characters) { _characters = characters; _robot->setCharacters(characters); _whiteRobot->setCharacters(characters); } // BL-54
	QVariantMap character() const;
	QString robotEngineName() const { return _robot->engines().shownName(); }
	bool robotEngineBundled() const { return _robot->engines().bundled(); }
	QString robotEngineId() const { return _robot->engineId(); }
	void setScreenshotScene(const QVariantMap& scene);

	int MoveCount();
	int IsWhiteMove();
	int IsOnPlayerMode();
	int lastLevel()        const { return _config.lastLevel; }
	QVariantList levels()  const; // computer levels 1-5: { level, name, elo, eloEstimated, rating, hint, hintWithoutElo }
	int  lastMoveFrom()   const;
	int  lastMoveTo()     const;
	bool engineThinking()    const { return _robot->isThinking() || _whiteRobot->isThinking(); }
	// startComputerGame / startLocalGame's start (LI-01A): these, or a Chess960 position's number (0-959).
	// QML: ChessConnector.StandardGame, ChessConnector.RandomChess960.
	enum StartChoice { StandardGame = -2, RandomChess960 = -1 };
	Q_ENUM(StartChoice)
	enum RobotsPace { SlowRobots, NormalRobots, FastRobots }; // at least 7 s, 3 s, 1 s from move to move
	Q_ENUM(RobotsPace)
	bool robotsPaused() const { return _robotsPaused; }
	int  robotsSpeed()  const { return _robotsSpeed; }
	bool robotsBullet() const; // lichess.org's Bullet: under 3 minutes for 40 moves
	QVariantList robots() const;
	void setRobotsSpeed(int speed);
	bool chess960() const { return _game->GetStartPosition().IsChess960(); }
	int  startPositionNumber() const { return chess960() ? _game->GetStartPosition().Number() : -1; }
	bool useFen()            const { return _config.useFen; }
	bool playerPlaysWhite()  const { return _config.playerPlaysWhite; }
	QAbstractItemModel* moveHistory() const { return _moveList; }
	QString shownMove() const;
	// BL-22: what BroadcastServer shows of the game on the board: `onBoard`, `white`, `black` (names), `blackBelow`,
	// `fen`, `turn`, `lastMove`, `check`, `moves` (SAN), `uci`, `ply`, `pgn`, `result`, `resultText`, `flaggedKing`, `replay`, `clock`.
	// The live position, also while the player looks back at earlier moves; a replay's shown one. An online game
	// under way is only `hidden`: a viewer could help the player, which the servers forbid.
	QJsonObject broadcastState() const;
	QString      gameResult()  const { return _gameResult; }
	bool reviewMode()    const { return _reviewIndex >= 0; }
	int  shownPly()      const;
	int  plyCount()      const { return (int)_sanCache.size(); }
	bool canReviewPrev() const;
	bool canReviewNext() const;
	bool isOnlineGame()  const { return !_onlineGameId.isEmpty(); }
	// Local games can always be replayed; a Lichess game needs its settings and a token.
	bool canRematch()    const { return !_lastGameOnline || (_onlineClient && _onlineClient->canRematch()); }
	bool canSeekAgain()  const { return _lastGameOnline && _onlineClient && _onlineClient->canSeekAgain(); }
	bool rematchSwapsColours() const { return _rematchSwapsColours; }
	void setRematchSwapsColours(bool on);
	// Hidden while reviewing earlier moves: the king may not be on that square then.
	int  flaggedKing()   const { return reviewMode() ? -1 : _flaggedKing; }
	int  checkedKing()   const;
	bool    inGame()     const { return !_gameMode.isEmpty(); }
	QString gameMode()   const { return _gameMode; }
	QString gameTitle()  const;
	QString playerName() const;      // the active profile's name ("You" without one)
	QString shownPlayerName() const; // the player's card: the Lichess name in a Lichess game (LI-07)
	QString opponentName() const { return _opponentName; }
	QString playerTitle() const;
	QString opponentTitle() const;
	QString playerDetail() const;
	QString opponentDetail() const;
	QString playerFlair() const;
	QVariantMap playerRatingChange() const;
	QString onlineGameUrl() const;
	QString onlineGameHost() const;
	QString opponentProfileUrl() const;
	OnlineServer* gameServer() const;
	// The cards show the Lichess players (LI-07): a Lichess game, or a kept one replayed (LI-14).
	bool    lichessPlayersShown() const { return isOnlineGame() || !_keptOnlineGame.isEmpty(); }
	QString resultText() const { return _resultText; }
	QString pendingOffer() const { return _pendingOffer; }
	bool    canOfferDraw() const;
	bool    takebackUsed() const { return _takebackUsed; }
	bool    opponentGone()    const { return _claimWin->gone(); }
	bool    reconnecting()    const { return _reconnecting; }
	bool    canAcceptChallenge() const { return !(isOnlineGame() && _gameResult.isEmpty() && _onlineRealTime); }
	int     claimWinSeconds() const { return _claimWin->secondsLeft(); }
	// Only while the board is at the ply it waits for: not the opponent's held move, nor our move not yet echoed.
	int     firstMoveSeconds() const { return _firstMove->ply() == plyCount() ? _firstMove->secondsLeft() : -1; }
	bool    canClaimVictory() const { return _claimWin->canClaim(); }
	// LI-08
	QAbstractItemModel* chat() const { return _chat; }
	bool chatAvailable() const;
	bool chatPhrasesOnly() const;
	bool chatMuted() const { return _chatMuted; }
	QStringList chatPhrases() const;
	int  chatUnread() const { return _chat->unread(); }
	bool chatOpen() const { return _chat->isOpen(); }
	void setChatOpen(bool open);
	// The poll for the chat after the game's end (the stream is closed then): every fastMs, every slowMs once
	// quietPolls in a row brought nothing new. The tests make it quick.
	Q_INVOKABLE void setChatPollTiming(int fastMs, int slowMs, int quietPolls);
	bool startingOnlineGame() const { return !startingGameId().isEmpty(); }
	QString startingGameId() const { return _onlineClient ? _onlineClient->rejoiningGameId() : QString(); }
	QString acceptingChallengeId() const { return _onlineClient ? _onlineClient->acceptingChallengeId() : QString(); }
	QStringList capturedByDark()  const;
	QStringList capturedByLight() const;
	int materialBalance() const;
	QVariantMap screenshotScene() const { return _screenshotScene; }
	GameClock* clock() const { return _clock; }
	QAbstractItemModel* pieces() const { return _pieces; }
	int  analysisDepth() const { return _analyzer->depth(); }
	void setAnalysisDepth(int depth);
	bool analysing() const { return _analyzer->running(); }
	QString analysisGameId() const { return _analyzer->running() ? _analyzer->gameId() : QString(); }
	int  analysisDone() const { return _analyzer->running() ? _analyzer->done() : 0; }
	int  analysisTotal() const { return _analyzer->running() ? _analyzer->total() : 0; }
	bool canAnalyse() const { return _canAnalyse; }
	bool analysingThisGame() const { return _analysingThisGame; }
	QVariantMap boardAnalysis() const { return _analysisSummary; }
	QVariantMap shownAnalysis() const;
	int selectedSquare() const { return _selectedSquare; }
	int movableColor() const;
	int premoveFrom() const { return reviewMode() ? -1 : _premoveFrom; }
	int premoveTo()   const { return reviewMode() ? -1 : _premoveTo; }
	bool premoveDots() const { return _premoveDots; }
	QList<bool> captureSquares() const;

	QStringList& PossibleMoves();
	void setPossibleMoves(const QStringList& moves);

signals:
	void PossibleMovesChanged();
	void movableColorChanged();
	void premoveChanged();

	void moveCountChanged();
	void IsWhiteMoveChanged();
	void IsOnPlayerModeChanged();
	void startingOnlineGameChanged();
	void gameStartFailed(QString message); // continueOnlineGame(): Lichess didn't give the game
	void keptGameFailed(QString message);  // continueGame() / openGame(): the kept record can't be played (BL-19)
	// BL-06 step 3: continueGame() of a robot game whose engine isn't there any more (or failed its check): the
	// window asks "Lc0 v0.32.1 isn't there any more. Continue against Stockfish 17.1?", and Yes calls
	// continueGame(gameId, true). BL-54: also of a character that can't play here any more ("Ember can't play…").
	void continueWithoutEngine(QString gameId, QString message);
	void gameActionFailed(QString message); // LI-13: Lichess refused or didn't answer a resign, abort, draw, takeback
	void resignAndLeaveStopped();           // LI-13: resignAndLeave()'s resign failed: the game stays on the board
	void lastLevelChanged();
	void robotEngineChanged();
	void robotsPausedChanged();
	void robotsSpeedChanged();

	void checkNotify();
	void checkMateNotify();
	void checkMateResult(QString winner);
	void engineThinkingChanged();
	void useFenChanged();
	void playerPlaysWhiteChanged();
	void lastMoveChanged();
	void capturedChanged();
	void newGameStarted(bool isComputerGame);

	void moveHistoryChanged();
	void gameResultChanged();
	void reviewStateChanged();
	void isOnlineGameChanged();
	void canRematchChanged();
	void rematchSwapsColoursChanged();
	void flaggedKingChanged();
	void gameInfoChanged();
	void pendingOfferChanged();
	void canOfferDrawChanged();
	void takebackUsedChanged();
	void opponentGoneChanged();
	void claimWinSecondsChanged();
	void firstMoveSecondsChanged();
	void canClaimVictoryChanged();
	// LI-08: ChatAvailable, ChatMuted or ChatPhrases changed; the unread count; the window opened or closed.
	void chatChanged();
	void chatUnreadChanged();
	void chatOpenChanged();
	// A line of the opponent's (or the server's own) came while the chat window was closed: the window plays its
	// sound and adds it to Recent messages. title: the opponent's ("GM"), else "".
	void chatLineReceived(QString who, QString title, QString text, bool server);
	// A line didn't go: "Chat failed: <reason>" (the chat window shows it under its input).
	void chatFailed(QString message);
	void reconnectingChanged();
	void canAcceptChallengeChanged();
	void reconnected(); // the Lichess game's connection is back, the board up to date
	// The opponent can no longer play (OnlineClient::opponentLeft): the game ends for the player at
	// forfeitAt (local time) unless it ends sooner; an invalid time: the notice is taken back.
	void opponentLeft(QDateTime forfeitAt);

	void castlingNotify();
	void pawnPromotionNotify(int index, int side);
	void pawnPromotionCancelled(); // the time ran out while the piece was being chosen

	void noMoreMovesNotify();
	void pgnCopied();
	void pgnExported(bool ok, const QString& path);
	void movesTakenBack(int plies); // a Lichess takeback was accepted (by either side)

	void screenshotSceneReady(); // QML has set up the --screenshot scene: grab the window
	void startFrameShown(); // waitForStartFrame(): the notice is on the screen
	void acceptingChallengeChanged();
	void screenshotSceneSetUp(); // the takeback scene: QML is done, C++ plays the rest (main.cpp)
	void screenshotSceneTimedOut(); // main.cpp gives up on the scene: it logs what it waited for (BL-28)
	void boardIdle();            // the page has settled and no move waits to be shown (BL-14)
	void analysisDepthChanged();
	void analysisChanged();
	void analysisProgressChanged();
	void boardAnalysisChanged();
	void shownAnalysisChanged();
	void playFromHereChanged();
	void startPositionChanged();
	void analysisFinished(const QString& gameId);                       // kept on the game's record
	void analysisFailed(const QString& gameId, const QString& message); // the engine failed: a sentence to show
	void analysisInterrupted(const QString& gameId);                    // another game's analysis stopped it (one at a time)

public slots:
	// One call per user action (CLAUDE.md "Key Conventions"). A Lichess game starts and ends
	// through OnlineClient::gameStarted / gameEnded, handled below.
	// limitSec, incSec: the time control; 0 and 0: no clock. chess960 (LI-01A): StandardGame, RandomChess960
	// (one of the 960 at random: the setup dialogs) or a position's number 0-959 (the tests, the scenes).
	// Rematch keeps the game's start position. engineId (BL-06 step 3): the robot's engine, an id of `Engines`
	// ("", or one that can't be used: the engine used now); Rematch keeps it.
	Q_INVOKABLE void startComputerGame(int level, int side, int limitSec = 0, int incSec = 0, int chess960 = StandardGame,
	                                   const QString& engineId = QString()); // side: 0 White, 1 Black, 2 Random
	// BL-54: against a character, an id of `Characters`, on its own engine; never rated; Rematch keeps it. False
	// (no game) for one that can't play now.
	Q_INVOKABLE bool startCharacterGame(const QString& characterId, int side, int limitSec = 0, int incSec = 0,
	                                    int chess960 = StandardGame);
	Q_INVOKABLE void startLocalGame(bool playerPlaysWhite, const QString& opponentUserId, int limitSec = 0, int incSec = 0,
	                                int chess960 = StandardGame); // "" = Guest
	// BL-52: two robots, each { characterId } or { level, engineId } (as above). Watched only: no moves, takeback or
	// resignation; kept as "robots", never rated or in the statistics. False (no game) when one can't play now, or
	// not that Chess960 start. Rematch swaps their colours (RematchSwapsColours); Continue goes on paused.
	Q_INVOKABLE bool startRobotsGame(const QVariantMap& white, const QVariantMap& black, int limitSec = 0, int incSec = 0,
	                                 int chess960 = StandardGame);
	Q_INVOKABLE void pauseRobots(bool on); // false: go on; one that failed is started again
	// BL-19: a kept game (GameLibrary). continueGame: an unfinished one goes on, vs the robot at its
	// level or between two players (the opponent's profile, or Guest when it is gone), with its clock
	// as it was left. openGame: any kept game as a replay ("replay" mode: ‹ › step through its moves).
	// False when there is no such game. A robot game goes on against its own engine (BL-06 step 3); when that
	// isn't there any more, false and continueWithoutEngine, unless withoutItsEngine: the bundled engine then
	// goes on, a stretch of its own in the record. BL-54: a character that can't play any more the same way; the
	// bundled engine then goes on at the level that replaces it.
	Q_INVOKABLE bool continueGame(const QString& gameId, bool withoutItsEngine = false);
	Q_INVOKABLE bool openGame(const QString& gameId);
	// LI-15: a finished game of the player's on the server (RecentGames.games' id), as a replay. It isn't kept here by
	// that (Analyse keeps it); one that is kept opens as openGame does.
	Q_INVOKABLE bool openRecentGame(const QString& recordId);
	// BL-19 step 4, Play from here: a new game from the position shown while reviewing a kept game (a
	// replay, or the local game on the board stepped back once it is over; step 4b). playFromHere() (the
	// PlayFromHere property): { gameId, ply, move ("12. Nf3"), whiteToMove, engineId (BL-06 step 3: the game's
	// engine in `Engines`, "" when it isn't listed or it was two players), characterId (BL-54: the game's
	// character, "" for none or one that can't play now) } for the position shown, or {}
	// when there is none (not reviewing, a game still going on, a Lichess game, no move yet, the game over
	// there). The …From starts: that
	// game's first `ply` moves, then the new game goes on from there (vs the robot or two players, the
	// dialogs' choices); its record is a fork (forkOfId, forkPly), and those moves can't be taken back.
	// false: no such game or position.
	QVariantMap playFromHere() const;
	Q_INVOKABLE bool startComputerGameFrom(const QString& gameId, int ply, int level, int side, int limitSec = 0, int incSec = 0,
	                                       const QString& engineId = QString());
	Q_INVOKABLE bool startCharacterGameFrom(const QString& gameId, int ply, const QString& characterId, int side,
	                                        int limitSec = 0, int incSec = 0);
	Q_INVOKABLE bool startLocalGameFrom(const QString& gameId, int ply, bool playerPlaysWhite, const QString& opponentUserId,
	                                    int limitSec = 0, int incSec = 0);
	// BL-17: Home's Continue. The only unfinished game starts: the one kept local game, or the one
	// online game of any server (LI-21; when it can be played here). False with none, two or more, or while
	// a server's list hasn't come yet: the Continue list shows them then.
	Q_INVOKABLE bool continueOnlyGame();
	// Rejoin an unfinished online game (the Continue list, the Online page): StartingOnlineGame, then
	// the game page, or gameStartFailed. serverId: its server ("" the current), made current first (LI-21).
	// False without a linked account there, or for another server while an online game is on the board.
	Q_INVOKABLE bool continueOnlineGame(const QString& gameId, const QString& serverId = QString());
	Q_INVOKABLE void cancelOnlineStart(); // drop a rejoin under way (Back from its page)
	// BL-19 step 6: the engine analyses a kept game ("": the game on the board, once kept) in the
	// background; a running analysis stops first. analysisFinished when it is on the record, else
	// analysisFailed. False (nothing started) without such a game or a move.
	Q_INVOKABLE bool analyseGame(const QString& gameId = QString());
	Q_INVOKABLE void cancelAnalysis();
	void setUseFen(bool v);
	Q_INVOKABLE void applyMoves(const QString& movesStr);
	Q_INVOKABLE void setScreenshotClock(int whiteMs, int blackMs); // --screenshot: the times to show; the side to move runs
	// The game page has settled (open for a second, the board not turning): a held move may show.
	Q_INVOKABLE void setBoardSettled(bool settled);
	Q_INVOKABLE void pageOpened(); // the game page has been open for a second: a continued game's clock starts
	// BL-11: the game page is up (pageCreated), or a new game started on it: the start's timing line
	// is written at the window's next frame (GameStartTiming).
	Q_INVOKABLE void gameShown(QObject* window, bool pageCreated);
	// BL-16: route() shows "Starting the game…" before it builds the game page, which keeps the GUI
	// thread (150 ms here in Release, 1.5 s in a Debug build, more on a slow PC or a phone): once a frame
	// drawn after this call is on the screen, startFrameShown() (after 500 ms anyway: a hidden window).
	Q_INVOKABLE void waitForStartFrame(QObject* window);
	// Theme.slow, or 0 with Reduce animations: how long a piece slides.
	Q_INVOKABLE void setMoveTiming(int slideMs);
	// The gate: the page has settled, it shows the live position, and no move waits to be shown.
	Q_INVOKABLE bool isBoardIdle() const;
	// The squares of the side to move whose piece has a move the player can play now; empty when the player
	// can't move (LI-28: the pieces that wiggle when the first move doesn't come).
	Q_INVOKABLE QList<int> movableSquares() const;
	// One line on the robot and the gate for the log (a scene that timed out, BL-28): thinking, the
	// request waited for, whether a move is held and why.
	QString robotState() const;
	// Leave the game for Home (an unfinished local game is kept as it is: Continue offers it); a rematch
	// challenge still waiting for the opponent is withdrawn (BL-36).
	void endGame();
	// The leave warning's Resign: resign the Lichess game, then endGame() once Lichess has ended it
	// (so the loss counts), or after a few seconds without an answer. A finished game: endGame(). Lichess
	// refuses the resign: the game stays (resignAndLeaveStopped, gameActionFailed; LI-13).
	Q_INVOKABLE void resignAndLeave();
	Q_INVOKABLE void switchUser(); // endGame(), then log out

	void figureSelected(int index); // a click: show the piece's moves, or play the move to that square
	Q_INVOKABLE bool movePiece(int from, int to); // a drop: plays it if legal, else false (the piece goes back)
	Q_INVOKABLE void cancelPremove(); // a right click or Esc: no premove, no premove dots
	void pawnPromote(int index, const QString& piece);

	void moveNext();
	void movePrev();

	void reviewFirst();
	void reviewPrev();
	void reviewNext();
	void reviewLast();
	Q_INVOKABLE void reviewTo(int ply); // show the position after that many moves; the last = live

	// The game on the board (gameId ""), also while reviewing, or a kept game (BL-19: a Games card's
	// Export PGN): the whole game with its tags (GamePgn). "" for a game id that isn't kept.
	Q_INVOKABLE QString pgn(const QString& gameId = QString()) const;
	Q_INVOKABLE QString pgnFileName(const QString& gameId = QString()) const; // e.g. "Alice vs Bob 2026-10-29.pgn"
	Q_INVOKABLE void copyPgn();
	Q_INVOKABLE void exportPgn(const QUrl& file, const QString& gameId = QString());

	// LI-08: say it in the game's chat (cut to 140 characters; nothing for empty text, when chat is muted or the game
	// isn't one with chat; in a ChatPhrasesOnly game, anything but one of the phrases). A line that went appears in
	// Chat; one that didn't: chatFailed. A preset phrase of ChatPhrases that went takes its group away (not in a
	// ChatPhrasesOnly game).
	Q_INVOKABLE void sendChat(const QString& text);
	// "Chat off" for the game on the board: its lines are dropped (and not counted or told); on again, the chat so
	// far is read from the server. Not kept for the next game.
	Q_INVOKABLE void setChatMuted(bool muted);

	Q_INVOKABLE void resignGame();
	Q_INVOKABLE void offerDraw();
	Q_INVOKABLE void claimVictory(); // Lichess: after the opponent left the game
	Q_INVOKABLE void respondDraw(bool accept);
	Q_INVOKABLE void requestTakeback();
	Q_INVOKABLE void respondTakeback(bool accept);
	Q_INVOKABLE void respondRematch(bool accept);
	Q_INVOKABLE void rematch();
	// LI-16: the finished Lichess game's New opponent (CanSeekAgain): our rematch challenge still waiting is
	// withdrawn, then the same seek again (OnlineClient::seekAgain). The game stays on the board until the
	// seek's game replaces it, as a rematch's does.
	Q_INVOKABLE void newOpponent();
	// BL-10: accept a Lichess challenge to the player. The game on the board stays until Lichess has
	// started the new one (then a robot game is autosaved, a correspondence game goes on at Lichess),
	// so a refused Accept (OnlineClient::challengeAcceptFailed) loses nothing. The game starts
	// through OnlineClient::gameStarted, as for a link. False (nothing sent) while
	// CanAcceptChallenge is false. serverId: the challenge's server ("" the current), made current first
	// (LI-21); not while an online game is on the board (its server stays current until it is left).
	Q_INVOKABLE bool acceptChallenge(const QString& challengeId, const QString& serverId = QString());

private slots:
	void onEngineMoveFound(const QString& move);
	void onEngineMoveError(RobotSeat* seat, const QString& message, const QString& details);
	void onOnlinePlayersChanged(); // LI-11: the players' flairs came
	void onOnlineGameStarted(const QString& gameId, bool playingAsWhite, const QString& opponentName,
		const QString& opponentAvatar, const QStringList& moves, const QString& variant, const QString& startFen);
	void onOnlineGameEnded(const QString& status, const QString& winner);
	void onOnlineRatingChanged(const QString& gameId, int whiteDiff, int blackDiff); // LI-20
	void onOnlineOpponentGone(bool gone, int claimWinInSeconds);
	void onOnlineClockStarted(qint64 limitMs, qint64 incrementMs, bool correspondence);
	void onOnlineConnectionChanged(bool connected);
	void onOnlineChatLine(const OnlineChatLine& line);            // LI-08: from the game stream
	void onOnlineChatLoaded(const QList<OnlineChatLine>& lines);  // LI-08: the chat as the server has it
	void onOnlineCurrentChanged(); // the hub's current client: _onlineClient
	void onClockFlagged(bool white); // a local game: that side's time is up

private:
	void startNewGame();
	void startNewGameWithComputer(int level);
	// LI-01A: the start position of a new game (`_nextStart`, or a fork's), and the board restarted from one
	Chess::StartPosition _nextStart;
	Chess::StartPosition newGameStart() const { return _startFrom ? _startFrom->start : _nextStart; }
	void restartGame(const Chess::StartPosition& start);
	// The square a click or drop on `to` plays to with the piece on `from`: `to` when a legal move goes
	// there; in Chess960 the king's castling square, when no move of its own goes there, is its castling
	// (the king onto its rook). -1: no move.
	int  moveTarget(int from, int to) const;
	std::map<int, int> moveTargets(int from) const; // every square moveTarget() plays to from `from`: square → the move's target
	bool isChess960Castling(int from, int to) const; // the king on `from` onto its own rook on `to`, in a Chess960 game
	// joinedMoves (BL-18): the moves of a game joined in progress, on the board before its page opens.
	// False when one of them can't be played here. start: the game's set-up (LI-01A: standard or Chess960).
	bool startOnlineGame(const QString& gameId, bool playingAsWhite, const Chess::StartPosition& start,
		const QStringList& joinedMoves);
	void setPlayerPlaysWhite(bool v);
	void applyPlayerSide(bool white); // the side of the game on the board, not written to config.json (a rematch)
	// opponentUserId: the opponent's profile in a two-player game ("" = Guest, or not a local game).
	void setGameMode(const QString& mode, const QString& opponentName, const QString& opponentUserId = {});
	void recordResult(int whiteScore); // statistics; 1 White won, 0 draw, -1 Black won
	void setResult(const QString& result, const QString& text); // non-empty: the game is over
	void setPendingOffer(const QString& offer);
	void setOpponentGone(bool gone, int claimWinInSeconds = -1);
	void updateClaimTurn(); // tells _claimWin whose turn it is
	void setReconnecting(bool reconnecting);
	void flagKing(bool white); // mark that side's king as the loser (resign / time)
	void endGameWithLoser(bool white, const QString& result, const QString& text); // mate, resignation, time
	void dropRobotAnswer();    // on its way or waiting in the gate: nothing waits for it any more
	QString sideName(bool white) const; // who plays that colour
	QStringList capturedPieces(Chess::PieceColors capturedColor) const;
	const Chess::MovesHistory& shownHistory() const; // the kept game in replay, else the game record
	void makeMove(int from, int to, Chess::PieceTypes promoteTo = Chess::EMPTY); // EMPTY: the player picks the piece
	bool canPlayerMove() const; // the player may move a piece now (not the robot's turn, not reviewing, ...)
	bool canPremove() const;    // the player may pick a premove now: the robot's or the Lichess opponent's turn
	bool isPlayerPiece(int square) const; // vs the robot or on Lichess: the player's own piece stands there
	void setPremove(int from, int to);
	void opponentMoveShown(); // the robot's or the Lichess opponent's move is on the board: a premove follows
	void playPremove();       // right after the opponent's move: the premove, if it is legal now
	void refreshSelection();  // the turn changed under a selected piece: its dots follow
	void clearPossibleMoves();  // no piece selected, no move dots
	// MovableColor may have changed: one signal for all that change it in one go (BL-11: each of the 32
	// pieces reads it, and seven signals of a move were passed on as seven of its own).
	void scheduleMovableColorChanged();
	std::shared_ptr<Chess::Game> shownGame() const; // the position on the board: a replay while reviewing
	void schedulePiecesSync();  // update Pieces once, after the current change is complete
	void onHumanMoveDone();
	void moveOnBoard(); // the player's or the robot's move is on the board: a stalemate, or the other clock runs
	void startClock();        // a new or continued local game: _clockLimitSec and _clockIncSec
	void playRobotMove(const QString& uciMove); // the gate released it: play it on the GUI thread
	void onGateRelease(const QString& uciMove, MoveGate::Source source);
	void onOnlineOpponentMoves(const QString& uciMoves); // one move, or the whole game on a resync
	void connectOnlineClient(OnlineClient* client); // its signals, heard while it is _onlineClient
	void setOfferLimits(int drawFromPly, bool takebackUsed); // LI-33
	void onOnlineMoveListReplaced(const QString& uciMoves, bool moveRefused); // a takeback, a refused move, a disagreement
	void playOnlineMoves(const QStringList& uciMoves); // the gate released them: play them
	// On the game, then history and counters; how many were played. announce: a check (or mate) by the
	// last one is told; false: none is (moves already played elsewhere).
	int  playMoves(const QStringList& uciMoves, bool announce = true);
	void afterHeldMoves(std::function<void()> action); // now, or once the opponent's held moves are shown
	void showHeldMoves(); // entering the review of a game on a clock: play the held moves now
	void emitBoardState(); // after _reviewIndex changed
	void EmitMoveCountUpdates(bool emitHistoryChanged = true);
	void buildFullHistoryCache();
	void appendMoveToHistory();
	void resetMoveHistoryCache();
	// A new game against a character, or (none) that level; its engine is `engineId`.
	void startRobotGame(const std::optional<RobotCharacter>& character, int level, const QString& engineId, int side,
	                    int limitSec, int incSec, int chess960);
	void startRobot(); // the engine of who sits at `_robot`, for the game on the board
	void stopRobot();  // without waiting for it (BL-16); also its answer the gate holds
	RobotSeat* robotToMove() const; // the robot whose turn it is; none: a person's, or no robot plays
	void stopSeats();  // the engines alone: what the gate holds stays
	// BL-52, robot vs robot
	struct RobotChoice { std::optional<RobotCharacter> character; int level = 0; QString engineId; };
	std::optional<RobotChoice> robotChoice(const QVariantMap& robot, bool chess960) const; // none: it can't play
	void startRobots(int whiteLevel, int blackLevel);
	void seatRobots();
	void showRobotAvatars();
	void resetRobots();      // no robot vs robot game any more: the pace, the pause, the player's own avatar
	int  robotPaceMs() const;
	void updateRobotsHold(); // after a pause, a review, or their end
	void askNextRobot();     // the next question, unless paused, reviewing or already asked
	bool replaceGoneCharacter(RobotSeat* seat); // rematch: a character that can't play any more; true: a level sits there now
	void askRobot(); // the robot's turn: it looks for a move on a copy of the moves
	void beginGame(bool online); // resets per-game end state; online: rematch goes to Lichess
	void setFlaggedKing(int square);
	// BL-19: the game on the board into its record in the library (made at its first move, updated
	// with every move, the result and when it is left); a Lichess game only once its result came
	// (keepOnlineGame); never a replay.
	void updateRecord();
	void keepOnlineGame(); // LI-14: a finished online game (not an aborted one) into its record, <server>-<id>
	void setRecordPosition(GameRecord& r) const; // the board's game into a record: start, moves, the position after them
	void keepGameOnLeave(); // updateRecord() for a game being left: a promotion still being chosen doesn't stand
	void replayMoves(const QStringList& uciMoves); // on the game, quietly (no check sounds), up to the first that can't be played
	GamePgn boardPgn() const;                              // the game on the board
	std::optional<GamePgn> pgnOf(const QString& gameId) const; // a kept game, or ("") the game on the board

private:
	QStringList _possibleMoves;
	int _selectedSquare = -1;
	bool _movableColorPosted = false; // scheduleMovableColorChanged: its signal is on its way
	bool _premoveDots = false;
	int _premoveFrom = -1;
	int _premoveTo = -1;
	QTimer _premoveTimer; // back from a review: the jump to the live position slides, then the premove is played
	BoardPieces* _pieces = nullptr;
	bool _piecesSyncPosted = false;

	Chess::GameAptr _game;
	Chess::HistoryPlayerAptr _player;
	Chess::PawnPromotedCallback _onPawnPromotedCallback;

	AvatarProvider* _avatarProvider = nullptr;
	UserManager*    _userManager    = nullptr;
	OnlineHub*     _onlineHub     = nullptr;
	OnlineClient*  _onlineClient  = nullptr; // the hub's current: the game's, and what QML calls through us
	QString         _onlineGameId;
	// LI-08: the chat of that game (cleared when it is left, or another starts).
	ChatModel* _chat = nullptr;
	bool _chatMuted = false;
	bool _chatEnded = false;          // the game is over: the stream is closed, so the chat is polled
	QStringList _chatGroupsUsed;      // "start" / "end": a phrase of that group was sent
	QTimer _chatPoll;
	int _chatPollFastMs = 5000, _chatPollSlowMs = 20000, _chatQuietPolls = 24;
	int _chatQuiet = 0;               // polls in a row that brought nothing new
	void resetChat();                 // a new game, or the game left
	void updateChatPoll();            // runs while the game is over and chat is on
	void pollChat();
	void onChatAllowedChanged();      // LI-29: the account is in kid mode, or is known not to be
	QString chatGroup() const;        // "start" while the game goes on, "end" once it is over
	RobotSeat* _whiteRobot = nullptr; // BL-52: White in a robot vs robot game (_robot is Black then); else unused
	bool _robotsGame = false;         // a robot vs robot game is on the board
	bool _robotsPaused = false;
	int  _robotsSpeed = NormalRobots;
	RobotSeat* _failedRobot = nullptr; // its engine failed: started again with the next question
	std::optional<std::pair<RobotSide, RobotSide>> _replayRobots; // a replayed one's White and Black
	bool _playerAvatarLent = false;   // the player's avatar shows White's robot: given back with resetRobots()
	RobotSeat* _robot = nullptr; // the robot of a game vs the computer: who it is, its engine, its thread (BL-52)
	MoveGate* _gate = nullptr; // holds the robot's and the Lichess opponent's moves until the board is idle (BL-14)
	GameClock* _clock = nullptr;
	GameStartTiming _startTiming; // BL-11: from the action that starts a game to its first frame
	int _startFrameWait = 0; // waitForStartFrame(): a frame or timeout of an earlier wait doesn't count
	int _clockLimitSec = 0; // the local game's time control, kept for a rematch
	int _clockIncSec = 0;
	bool _piecesAnew = false;  // the next Pieces sync shows the position anew, without slides (a resync)
	std::vector<std::function<void()>> _afterHeldMoves; // e.g. a draw offer that came with the opponent's held move
	bool _engineAutoPlay = false;
	bool _promotionPending = false; // a pawn is on the last rank, waiting for pawnPromote()
	std::optional<std::pair<QString, bool>> _listAfterPromotion; // Lichess's moves that came meanwhile (and moveRefused)
	bool _gameOver = false;
	GameLibrary* _library = nullptr;
	EngineList* _engines = nullptr;    // BL-06
	CharacterList* _characters = nullptr;     // BL-54
	// The engine a kept robot game goes on with, in `Engines`: its character's while one plays, else its own; ""
	// when it can't go on as it was (the engine or the character isn't there any more), and the question then.
	QString keptEngineId(const RobotSide& robot) const;
	std::optional<RobotSide> goneRobot(const GameRecord& rec) const; // the first of its robots that can't go on; none: all can
	void askContinueWithoutEngine(const GameRecord& rec, const RobotSide& gone);
	void resumeSeat(RobotSeat* seat, const RobotSide& robot, int ply); // a kept game's robot, or what replaces it
	GameAnalyzer* _analyzer = nullptr; // a child: made in the constructor
	GameAnalysis _boardAnalysis;       // of the game on the board, for its moves now (refreshBoardAnalysis)
	QStringList  _analysisMoves;       // the moves it is of
	QVariantMap  _analysisSummary;     // boardAnalysis(): worked out once per analysis
	QStringList  _bestSan;             // per ply: the engine's best in SAN where the move was judged and another
	bool         _canAnalyse = false;
	bool         _analysingThisGame = false; // the running analysis is of the game on the board
	void refreshBoardAnalysis();
	static QVariantMap summaryOf(const GameAnalysis& analysis); // boardAnalysis()'s map
	QString sanOf(int position, const QString& uciMove) const; // a move in the position after `position` of _analysisMoves
	QString   _recordId;      // the library record of the game on the board; "" until its first move (or in a replay: the game shown)
	QDateTime _recordStarted; // when that game began (the record's startedAt)
	int       _undoCount = 0; // takebacks in this game (the record's; such a game isn't rated)
	QString   _forkOfId;      // Play from here: the game this one continues from (step 4)
	int       _forkPly = 0;   // ... after its first _forkPly moves, which stay (no takeback, no clock)
	struct StartFrom { QString gameId; int ply = 0; QStringList moves; Chess::StartPosition start; }; // a fork keeps the game's start
	std::optional<StartFrom> _startFrom; // the …From starts: what the next new game begins with
	std::optional<StartFrom> startFrom(const QString& gameId, int ply) const; // nothing: no such position
	void applyStartFrom();    // a new game just restarted: the fork's first moves on the board
	int  clockPly() const;    // the moves of this game the clock counts (a fork's first ones aren't)
	QString   _replayResult;  // the kept game's result while it is replayed (the PGN's Result tag)
	OnlineGameInfo _keptOnlineGame; // LI-14: a kept online game being replayed (or an unkept one); empty otherwise
	bool openRecord(const GameRecord& record, bool kept);
	bool keepOpenedGame();
	std::optional<GameRecord> _unkeptGame; // LI-15: the server's game being replayed, not in the library (_recordId is "")
	const RecentGames* _recentGames = nullptr;
	bool      _loadingRecord = false; // openGame replays the moves: the mate at their end isn't a game end now
	bool _wasVsComputer = false;
	bool _resuming = false; // Continue replays the saved moves: their checks were heard already
	bool _lastGameOnline = false; // the current/last game is a Lichess game: rematch goes online
	// Our challenge made with a game on the board (rematch()), waiting for the opponent: endGame() withdraws it.
	QString _rematchChallengeId;
	void withdrawRematch(); // cancels _rematchChallengeId's challenge, if one waits
	bool _rematchSwapsColours = true; // Settings → Gameplay (AppSettings.rematchSwapsColours binds it)
	int  _flaggedKing    = -1;
	bool _resultRecorded = false; // stats recorded for this game (mate can recur after undo)
	bool _resignAfterEngineMove = false; // resign pressed while the robot was thinking
	QTimer _leaveAfterResign; // resignAndLeave(): runs until Lichess ends the game, then endGame()
	QString _gameResult;
	QString _resultText;
	QString _gameMode;
	QString _opponentName;
	QString _opponentUserId;
	OnlinePlayer _lichessMe, _lichessOpponent; // LI-07: a Lichess game's players, from its gameFull
	QJsonObject _onlineGameFull; // LI-14: the Lichess game's gameFull (rated, speed, clock, created) for its record
	QString _pendingOffer;
	int  _drawOfferPly = -1; // ply of our last Lichess draw offer; -1 = none in this game
	int  _drawFromPly = -1;  // LI-33: the server takes our next offer from this ply; -1 = it told no limit
	bool _takebackUsed = false;
	ClaimWin* _claimWin = nullptr; // the opponent left: the countdown and when the win can be claimed
	FirstMoveTimer* _firstMove = nullptr; // LI-26: the time left for the first move
	bool _reconnecting = false;
	bool _onlineRealTime = false; // the Lichess game on the board has a real-time clock
	AppConfig _config;
	int _reviewIndex = -1;

	MoveListModel* _moveList = nullptr;
	std::vector<std::string> _sanCache; // SAN of shownHistory(), for the PGN
	QDate _gameDate;                    // when the game started (a kept game: its record's day)
	QVariantMap  _screenshotScene;
	QString _onlineStartUserId; // the profile that started continueOnlineGame(): another one drops it
	void checkOnlineStart();    // the profile or its online account changed: a rejoin of the other's is dropped
	// The active profile has a working account on the online client's server (LI-18 step 4).
	bool onlineAccountConnected() const;
	// LI-21: the server of a challenge or game the player chose ("" the current) becomes current: false when it
	// isn't loaded or not signed in, or is another while an online game is on the board (finished too) or a start
	// is under way (their signals come from the current one). Not saved: AppSettings.onlineServer is the Online page's.
	bool useOnlineServer(const QString& serverId);
};

#endif // CHESSCONNECTOR_H
