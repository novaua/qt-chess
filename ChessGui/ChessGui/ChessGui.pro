TEMPLATE = app

QT += network qml quick widgets multimedia

SOURCES += main.cpp \
    AppConfig.cpp \
    ../../ChessCore/Board.cpp \
    ../../ChessCore/BoardPositionsCache.cpp \
    ../../ChessCore/Check.cpp \
    ../../ChessCore/ChessException.cpp \
    ../../ChessCore/Events.cpp \
    ../../ChessCore/Game.cpp \
    ../../ChessCore/HistoryPlayer.cpp \
    ../../ChessCore/Move.cpp \
    ../../ChessCore/Piece.cpp \
    ../../ChessCore/stdafx.cpp \
    ../../UciConnector/UciConnector.cpp \
    ../../UciConnector/pch.cpp \
    chessconnector.cpp \
    engineworker.cpp \
    robotseat.cpp \
    boardpieces.cpp \
    frametrace.cpp \
    movelistmodel.cpp \
    chatmodel.cpp \
    movegate.cpp \
    claimwin.cpp \
    firstmovetimer.cpp \
    broadcastserver.cpp \
    layoutgate.cpp \
    sceneinput.cpp \
    gameclock.cpp \
    gamelibrary.cpp \
    gamepgn.cpp \
    gamesignature.cpp \
    gameanalysis.cpp \
    gameanalyzer.cpp \
    enginecheck.cpp \
    characterlist.cpp \
    enginelist.cpp \
    enginesearch.cpp \
    enginecatalog.cpp \
    engineinstaller.cpp \
    enginedownloads.cpp \
    recentgames.cpp \
    filedownload.cpp \
    robotcharacter.cpp \
    applog.cpp \
    guiwatchdog.cpp \
    ChessEnginePlayer.cpp \
    AppInfo.cpp \
    appservices.cpp \
    AvatarProvider.cpp \
    UserManager.cpp

RESOURCES += qml.qrc \
    engines.qrc \
    broadcast.qrc

CONFIG += c++11
INCLUDEPATH += ../../ChessCore/ ../../UciConnector/

# Additional import path used to resolve QML modules in Qt Creator's code model
QML_IMPORT_PATH = .

# Default rules for deployment.
include(deployment.pri)

SUBDIRS += \
    ../../QtChessCoreLib/QtChessCoreLib/QtChessCoreLib.pro

HEADERS += \
    AppConfig.h \
    ../../ChessCore/Board.h \
    ../../ChessCore/BoardPositionsCache.h \
    ../../ChessCore/Check.h \
    ../../ChessCore/ChessException.h \
    ../../ChessCore/Events.h \
    ../../ChessCore/Game.h \
    ../../ChessCore/HistoryPlayer.h \
    ../../ChessCore/LruCacheMap.hpp \
    ../../ChessCore/Move.h \
    ../../ChessCore/Piece.h \
    ../../ChessCore/Serializer.h \
    ../../ChessCore/stdafx.h \
    ../../ChessCore/targetver.h \
    ../../UciConnector/UciConnector.h \
    ../../UciConnector/framework.h \
    ../../UciConnector/pch.h \
    chessconnector.h \
    engineworker.h \
    robotseat.h \
    boardpieces.h \
    frametrace.h \
    movelistmodel.h \
    chatmodel.h \
    movegate.h \
    claimwin.h \
    firstmovetimer.h \
    broadcastserver.h \
    layoutgate.h \
    sceneinput.h \
    gameclock.h \
    gamelibrary.h \
    gamepgn.h \
    gamesignature.h \
    gameanalysis.h \
    gameanalyzer.h \
    enginecheck.h \
    characterlist.h \
    enginelist.h \
    enginesearch.h \
    enginecatalog.h \
    engineinstaller.h \
    enginedownloads.h \
    recentgames.h \
    filedownload.h \
    robotcharacter.h \
    applog.h \
    guiwatchdog.h \
    ChessEnginePlayer.h \
    EngineLevel.h \
    MoveTaste.h \
    PlayStyle.h \
    AppInfo.h \
    appservices.h \
    AvatarProvider.h \
    UserManager.h

DISTFILES += \
    qml/AboutDialog.qml \
    qml/ShortcutsDialog.qml \
    qml/AppDialog.qml \
    qml/PopupTint.qml \
    qml/Ribbon.qml \
    qml/AppComboBox.qml \
    qml/AppMenu.qml \
    qml/ApplyMovesDialog.qml \
    qml/CapturedStrip.qml \
    qml/ChallengeDialog.qml \
    qml/ChessBoard.qml \
    qml/ChessBoxes.qml \
    qml/ChessFigures.qml \
    qml/ChessGame.qml \
    qml/CharacterPicker.qml \
    qml/ChoiceRow.qml \
    qml/TimeControlPicker.qml \
    qml/VariantPicker.qml \
    qml/GameRules.qml \
    qml/RobotPicker.qml \
    qml/RobotsGameDialog.qml \
    qml/OpponentTiles.qml \
    qml/CommandBar.qml \
    qml/ComputerGameDialog.qml \
    qml/ConfirmDialog.qml \
    qml/LeaveOnlineDialog.qml \
    qml/CreateUserDialog.qml \
    qml/GamePage.qml \
    qml/HomeCard.qml \
    qml/FocusRing.qml \
    qml/HomePage.qml \
    qml/IconButton.qml \
    qml/InfoBar.qml \
    qml/CommandBarMessage.qml \
    qml/MessagesFlyout.qml \
    qml/NewMessagesDot.qml \
    qml/RecentMessagesMenuItem.qml \
    qml/LevelsHelpDialog.qml \
    qml/EnginesDialog.qml \
    qml/BoardPreview.qml \
    qml/OnlinePage.qml \
    qml/BusyButton.qml \
    qml/BusyRing.qml \
    qml/EvalBar.qml \
    qml/AnalysisSummary.qml \
    qml/GameCard.qml \
    qml/OngoingGameCard.qml \
    qml/OngoingGamesRefresh.qml \
    qml/BotsCard.qml \
    qml/NearSeeks.qml \
    qml/RecentGameCard.qml \
    qml/ContinueGamesPage.qml \
    qml/lichess.js \
    qml/timecontrols.js \
    qml/QuickPairingGrid.qml \
    qml/SeekIndicator.qml \
    qml/SeekDialog.qml \
    qml/MarkerColumn.qml \
    qml/MarkerRow.qml \
    qml/MoveArrows.qml \
    qml/MoveList.qml \
    qml/MovesPanel.qml \
    qml/NavigationLayer.qml \
    qml/PawnPromotionOptions.qml \
    qml/PlayerCard.qml \
    qml/ResultCard.qml \
    qml/ChatButton.qml \
    qml/ChatPopup.qml \
    qml/GameSounds.qml \
    qml/BroadcastCard.qml \
    broadcast/viewer.html \
    broadcast/viewer.css \
    broadcast/viewer.js \
    qml/StartNotice.qml \
    qml/MessageCenter.qml \
    qml/LichessChallenges.qml \
    qml/ProfileFiles.qml \
    qml/LeaveFlow.qml \
    qml/DataCheckNotices.qml \
    qml/AppSettings.qml \
    qml/RestoreBackupDialog.qml \
    qml/SettingRow.qml \
    qml/SettingsPage.qml \
    qml/Snow.qml \
    qml/Theme.qml \
    qml/TwoPlayerDialog.qml \
    qml/WelcomePage.qml \
    qml/ProfilePickerPage.qml \
    qml/ProfilePage.qml \
    qml/OnlineAccount.qml \
    qml/AvatarPicker.qml \
    qml/PieceSetPicker.qml \
    qml/ScreenshotScene.qml \
    qml/SectionCard.qml \
    qml/ImportConflictDialog.qml \
    qml/qmldir
