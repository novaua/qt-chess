import QtQuick

// The snow of the Christmas look (BL-69), as on the website: 32 flakes behind the page (Theme.pageBg lets it show
// through), never over a card, a button or the board. There are flakes only while Theme.snowing. The Animators run on the
// render thread; a flake comes back to the GUI thread once per fall, for its next one.
Item {
    id: snow

    property bool falling: true   // the window hides them when it is minimised: they stop where they are

    Repeater {
        model: Theme.snowing ? 32 : 0

        Item {   // falls; the flake in it goes sideways
            id: flake

            readonly property real size: 3 + 5 * Math.random()
            readonly property real near: (size - 3) / 5   // 0 far: small, faint, slow; 1 near
            readonly property real fallMs: (26 - 10 * near + 6 * Math.random() - 3) * 1000
            property real place: Math.random()            // across the window, another for each fall

            property bool placed: false
            property bool stopping: false

            x: place * snow.width
            visible: placed
            Component.onCompleted: later.start()          // the window's height is 0 until it is complete

            // On from where it is, at its own speed.
            function go() {
                stopping = true   // stop() tells `finished` too
                fall.stop()       // `y` is then where the flake was
                stopping = false
                if (!snow.falling || snow.height <= 0)
                    return
                if (!placed) {   // it is snowing already when the window opens
                    placed = true
                    y = Math.random() * snow.height
                }
                fall.from = y
                fall.to = snow.height
                fall.duration = Math.max(1, fallMs * (snow.height - y) / (snow.height + size))
                fall.start()
            }
            Timer { id: later; interval: 0; onTriggered: flake.go() }   // not Qt.callLater: it calls a flake that is gone
            Connections {
                target: snow
                function onFallingChanged() { flake.go() }
                function onHeightChanged()  { later.restart() }
            }
            YAnimator {
                id: fall
                target: flake
                onFinished: {
                    if (flake.stopping)
                        return
                    flake.place = Math.random()
                    flake.y = -flake.size
                    flake.go()
                }
            }

            Rectangle {
                id: dot
                width: flake.size
                height: flake.size
                radius: flake.size / 2
                color: Theme.snow
                opacity: 0.35 + 0.45 * flake.near

                readonly property real drift: 120 * Math.random() - 60   // out by the middle of the fall, then back
                SequentialAnimation {
                    running: snow.falling
                    loops: Animation.Infinite
                    XAnimator { target: dot; from: 0; to: dot.drift; duration: flake.fallMs / 2; easing.type: Easing.InOutSine }
                    XAnimator { target: dot; from: dot.drift; to: 0; duration: flake.fallMs / 2; easing.type: Easing.InOutSine }
                }
            }
        }
    }
}
