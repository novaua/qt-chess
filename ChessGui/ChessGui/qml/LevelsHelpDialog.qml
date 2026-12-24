import QtQuick
import ChessPlusPlus
import QtQuick.Controls
import QtQuick.Layouts

// Explains the five computer levels. Opened from the start menu's "?" button, the ⚙ menu,
// F1, or by clicking the robot's avatar during a game. BL-06: as the engine used now plays them (the bundled
// Stockfish, another with a strength limit, or one without: Lc0); the ratings are the bundled Stockfish's.
AppDialog {
    id: dialog

    signal levelPicked(int level)

    property int  currentLevel: 0      // highlighted row; 0 = none
    property bool selectable:   false  // rows can be clicked to pick a level (start menu)
    // The engine whose levels are explained (BL-06 step 3): Engines.engineInfo() of the setup's choice or the
    // game's; the engine used now by default.
    property var  engine: (Engines.gameEngines, Engines.engineInfo(""))

    title: "Computer levels"
    width: 420
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)
    onAboutToShow: body.contentItem.contentY = 0

    // Scrolls when the window is too low for all of it (640x560, BL-66).
    ScrollView {
        id: body
        objectName: "levelsHelpBody"
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            id: helpCol
            width: body.availableWidth
            spacing: Theme.s2

            Label {
                Layout.fillWidth: true
                text: dialog.selectable
                    ? "Pick a level to play against the robot."
                    : "How strong each robot level plays."
                      + (dialog.engine.bundled ? "" : " The robot plays " + dialog.engine.name + ".")
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: ChessConnector.Levels

                Rectangle {
                    id: row
                    required property var modelData
                    readonly property bool isCurrent: modelData.level === dialog.currentLevel

                    Layout.fillWidth: true
                    implicitHeight: rowContent.implicitHeight + 2 * Theme.s2
                    radius: Theme.radiusCard
                    color: isCurrent ? Theme.selectedBg
                         : rowMouse.containsMouse && dialog.selectable ? Theme.cardBgHover
                         : Theme.cardBg
                    border.color: isCurrent ? Theme.accent : Theme.cardStroke
                    border.width: 1

                    RowLayout {
                        id: rowContent
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                                  leftMargin: Theme.s3; rightMargin: Theme.s3 }
                        spacing: Theme.s3

                        Rectangle {
                            Layout.preferredWidth: 28; Layout.preferredHeight: 28
                            radius: 14
                            color: Theme.levelColor(row.modelData.level, ChessConnector.Levels.length)
                            Text {
                                anchors.centerIn: parent
                                text: row.modelData.level
                                font: Theme.bodyStrong
                                color: Theme.textOnColor
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: row.modelData.name
                                    font: Theme.bodyStrong
                                    Layout.fillWidth: true
                                }
                                Label {
                                    visible: dialog.engine.bundled   // the ratings are the bundled Stockfish's
                                    text: row.modelData.rating
                                    color: Theme.textSecondary
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: dialog.engine.hasStrengthLimit ? row.modelData.hint : row.modelData.hintWithoutElo
                                font: Theme.caption
                                color: Theme.textSecondary
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: dialog.selectable
                        enabled: dialog.selectable
                        cursorShape: dialog.selectable ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: dialog.levelPicked(row.modelData.level)
                    }
                }
            }

            Label {
                objectName: "levelsHelpNote"
                Layout.fillWidth: true
                Layout.topMargin: Theme.s1
                textFormat: Text.StyledText
                text: dialog.engine.bundled
                    ? "<b>Levels 1–2</b> pick at random among the engine's best moves, so the robot "
                      + "makes human-like mistakes. Their ratings (≈) are rough estimates.<br>"
                      + "<b>Levels 3–5</b> use Stockfish's built-in strength limit. Its Elo is measured "
                      + "against other engines, so it plays stronger than a person with the same rating."
                    : dialog.engine.hasStrengthLimit
                    ? "<b>Levels 1–2</b> pick at random among " + dialog.engine.name + "'s best moves.<br>"
                      + "<b>Levels 3–5</b> use its built-in strength limit, set to Stockfish's ratings for them. "
                      + "Games against it aren't rated: the ratings are the bundled Stockfish's."
                    : "<b>Levels 1–4</b> pick at random among " + dialog.engine.name + "'s best moves, closer to "
                      + "the best at each level. <b>Level 5</b> plays at its full strength. It has no built-in "
                      + "strength limit. Games against it aren't rated: the ratings are the bundled Stockfish's."
                font: Theme.caption
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: primaryButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: primaryButton
            text: "Done"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
}
