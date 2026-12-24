import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ChessPlusPlus

// Settings → About → Details…: the version, the repository's links and the licences. SettingsPage owns it.
AppDialog {
    id: dialog
    objectName: "aboutDialog"

    readonly property string _repository: "https://github.com/novaua/qt-chess"

    // A text with links in it (opened in the browser).
    component LinkLabel: Label {
        textFormat: Text.StyledText
        linkColor: Theme.accent
        wrapMode: Text.WordWrap
        Layout.fillWidth: true
        onLinkActivated: link => Qt.openUrlExternally(link)
        HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
    }

    title: "About Chess++"
    width: Math.min(560, (parent?.width ?? 560) - 2 * Theme.s5)
    height: Math.min(implicitHeight, (parent?.height ?? 0) - 2 * Theme.s3)
    onAboutToShow: body.contentItem.contentY = 0

    ScrollView {   // scrolls when the window is too low for all of it
        id: body
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: body.availableWidth
            spacing: Theme.s3

            RowLayout {
                spacing: Theme.s3
                Layout.fillWidth: true
                Image {
                    source: "qrc:/app/pics/app-icon.png"
                    mipmap: true
                    Layout.preferredWidth: 48; Layout.preferredHeight: 48
                }
                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Label { text: "Chess++"; font: Theme.subtitle }
                    Label {
                        text: "Version " + AppInfo.version + " · " + AppInfo.buildInfo
                        font: Theme.caption
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
            Flow {
                spacing: Theme.s2
                Layout.fillWidth: true
                Button {
                    text: "Source code on GitHub"
                    icon.source: Theme.icon("link")
                    onClicked: Qt.openUrlExternally(dialog._repository)
                }
                Button {
                    text: "Report a problem"
                    icon.source: Theme.icon("link")
                    onClicked: Qt.openUrlExternally(dialog._repository + "/issues")
                }
            }

            Label { text: "Licences"; font: Theme.bodyStrong }
            LinkLabel {
                text: "Chess++ is free software under the "
                      + "<a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GNU General Public License v3</a>."
            }
            LinkLabel {
                text: "Built with Qt " + AppInfo.qtVersion + " by The Qt Company, used under the "
                      + "<a href=\"https://www.gnu.org/licenses/lgpl-3.0.html\">GNU Lesser General Public License v3</a>. "
                      + "<a href=\"https://download.qt.io/official_releases/qt/\">Qt source code</a>."
            }
            LinkLabel {
                objectName: "aboutEngines"
                text: "The bundled engine is Stockfish by the Stockfish developers, under the "
                      + "<a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GNU General Public License v3</a>. "
                      + "<a href=\"https://github.com/official-stockfish/Stockfish\">Stockfish source code</a>."
                      + (Engines.bundled ? "" : " The robot now plays " + Engines.name
                                                + (_author !== "" ? " by " + _author : "") + ", which you added.")
                // The sentence goes on after it: no author's own full stop ("The LCZero Authors.") before the comma.
                readonly property string _author: Engines.author.trim().replace(/\.+$/, "")
            }
            LinkLabel {   // BL-43: its LICENSE.txt is installed beside the app (licenses\)
                text: "The Chessnut pieces are by Alexis Luengas, under the "
                      + "<a href=\"https://www.apache.org/licenses/LICENSE-2.0\">Apache License 2.0</a>. "
                      + "<a href=\"https://github.com/LexLuengas/chessnut-pieces\">Chessnut source</a>."
            }
        }
    }

    footer: DialogButtonBox {
        defaultButton: doneButton // highlighted (the box sets it, Qt 6.11+)
        Button {
            id: doneButton
            objectName: "aboutDoneButton"
            text: "Done"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
}
