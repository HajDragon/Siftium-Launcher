import QtQuick
import QtQuick.Effects

// Settings > Backdrop: pick what rests behind the glass (the Siftium night sky,
// a bundled wallpaper or the user's own image) and set its dim and blur.
// Everything applies at once through the `wallpaper` bridge.
Flickable {
    id: view
    required property string sans
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color dimText: theme.textDim

    contentHeight: column.height + 8
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    Column {
        id: column
        width: view.width
        spacing: 14

        // ---------- mode: colours of the whole UI ----------
        Rectangle {
            width: parent.width
            height: 118
            radius: 20
            color: Qt.alpha(theme.fg, 0.07)
            border.color: Qt.alpha(theme.fg, 0.12)

            Text {
                x: 18; y: 16
                text: "Mode"
                color: theme.text; font.family: view.sans; font.pixelSize: 14; font.weight: Font.DemiBold
            }
            Row {
                x: 18; y: 46
                spacing: 12
                Repeater {
                    model: [
                        { id: "siftium", name: "Siftium", top: "#2a1747", bottom: "#10233a", dot: "#ff8fcf" },
                        { id: "dark", name: "Dark", top: "#16171d", bottom: "#0f1519", dot: "#9ff3e6" },
                        { id: "light", name: "Light", top: "#fbf8ff", bottom: "#e3f4f2", dot: "#c9529b" }
                    ]
                    delegate: Rectangle {
                        id: modeTile
                        required property var modelData
                        readonly property bool active: theme.mode === modelData.id
                        width: 150; height: 52; radius: 16
                        color: Qt.alpha(theme.fg, modeHover.hovered ? 0.12 : 0.05)
                        border.width: active ? 2 : 1
                        border.color: active ? view.teal : Qt.alpha(theme.fg, 0.2)
                        Rectangle {
                            x: 10; anchors.verticalCenter: parent.verticalCenter
                            width: 32; height: 32; radius: 10
                            border.color: Qt.rgba(0.5, 0.5, 0.5, 0.4)
                            gradient: Gradient {
                                GradientStop { position: 0; color: modeTile.modelData.top }
                                GradientStop { position: 1; color: modeTile.modelData.bottom }
                            }
                            Rectangle { anchors.centerIn: parent; width: 10; height: 10; radius: 5; color: modeTile.modelData.dot }
                        }
                        Text {
                            x: 54; anchors.verticalCenter: parent.verticalCenter
                            text: modeTile.modelData.name
                            color: modeTile.active ? theme.text : view.dimText
                            font.family: view.sans; font.pixelSize: 14; font.weight: Font.DemiBold
                        }
                        HoverHandler { id: modeHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: theme.mode = modeTile.modelData.id }
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modeTile.modelData.name + " mode"
                        Accessible.checked: modeTile.active
                    }
                }
            }
        }

        // ---------- pictures ----------
        Rectangle {
            width: parent.width
            height: grid.height + 36
            radius: 20
            color: Qt.alpha(theme.fg, 0.07)
            border.color: Qt.alpha(theme.fg, 0.12)

            Flow {
                id: grid
                x: 18; y: 18
                width: parent.width - 36
                spacing: 14

                Repeater {
                    model: wallpaper.list
                    delegate: Item {
                        id: tile
                        required property var modelData
                        readonly property bool active: wallpaper.current === modelData.id
                        width: 188; height: 118 + 26

                        Item {
                            id: mask
                            width: 188; height: 118
                            layer.enabled: true
                            visible: false
                            Rectangle { anchors.fill: parent; radius: 16 }
                        }
                        Rectangle {
                            visible: tile.modelData.thumb === ""
                            width: 188; height: 118; radius: 16
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: theme.skyTop }
                                GradientStop { position: 0.6; color: theme.skyMid }
                                GradientStop { position: 1.0; color: theme.skyBottom }
                            }
                            Text {
                                anchors.centerIn: parent
                                text: "✦"; color: view.tealLight; font.pixelSize: 30
                            }
                        }
                        Image {
                            visible: tile.modelData.thumb !== ""
                            width: 188; height: 118
                            source: tile.modelData.thumb
                            asynchronous: true
                            fillMode: Image.PreserveAspectCrop
                            sourceSize.width: 376
                            layer.enabled: true
                            layer.effect: MultiEffect { maskEnabled: true; maskSource: mask }
                        }
                        Rectangle {
                            width: 188; height: 118; radius: 16
                            color: "transparent"
                            border.width: tile.active ? 3 : 1
                            border.color: tile.active ? view.teal : Qt.alpha(theme.fg, tileHover.hovered ? 0.4 : 0.18)
                        }
                        Text {
                            y: 122; width: 188
                            text: tile.modelData.name
                            elide: Text.ElideRight
                            color: tile.active ? theme.text : view.dimText
                            font.family: view.sans; font.pixelSize: 12
                        }
                        HoverHandler { id: tileHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: wallpaper.setCurrent(tile.modelData.id) }
                        // Only the user's own image can be removed.
                        Rectangle {
                            visible: tile.modelData.id === "custom"
                            x: 188 - 34; y: 8; width: 26; height: 26; radius: 13
                            color: Qt.rgba(0, 0, 0, removeHover.hovered ? 0.75 : 0.55)
                            border.color: Qt.alpha(theme.fg, 0.5)
                            Text { anchors.centerIn: parent; text: "✕"; color: "white"; font.pixelSize: 12 }
                            HoverHandler { id: removeHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: wallpaper.removeCustom() }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Remove your image"
                        }
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: tile.modelData.name
                        Accessible.checked: tile.active
                    }
                }

                Item {
                    width: 188; height: 118 + 26
                    Rectangle {
                        width: 188; height: 118; radius: 16
                        color: Qt.alpha(theme.fg, addHover.hovered ? 0.12 : 0.06)
                        border.color: Qt.alpha(theme.fg, 0.3)
                        Text {
                            anchors.centerIn: parent
                            horizontalAlignment: Text.AlignHCenter
                            text: "+\nAdd your own image"
                            color: theme.text; font.family: view.sans; font.pixelSize: 14
                        }
                    }
                    HoverHandler { id: addHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: wallpaper.pickCustom() }
                    Accessible.role: Accessible.Button
                    Accessible.name: "Add your own image"
                }
            }
        }

        Text {
            visible: wallpaper.lastError !== ""
            width: parent.width
            wrapMode: Text.Wrap
            text: wallpaper.lastError
            color: "#ff9a9a"; font.family: view.sans; font.pixelSize: 13
        }

        // ---------- dim and blur ----------
        Rectangle {
            visible: wallpaper.current !== "sky"
            width: parent.width
            height: sliders.height + 36
            radius: 20
            color: Qt.alpha(theme.fg, 0.07)
            border.color: Qt.alpha(theme.fg, 0.12)

            Column {
                id: sliders
                x: 18; y: 18
                width: parent.width - 36
                spacing: 18

                Repeater {
                    model: [
                        { label: "Dim", max: 0.8, get: () => wallpaper.dim, set: v => wallpaper.setDim(v) },
                        { label: "Blur", max: 1.0, get: () => wallpaper.blur, set: v => wallpaper.setBlur(v) }
                    ]
                    delegate: Item {
                        id: slider
                        required property var modelData
                        width: sliders.width; height: 40
                        readonly property real value: { wallpaper.dim; wallpaper.blur; return modelData.get() }
                        Text {
                            text: slider.modelData.label
                            color: theme.text; font.family: view.sans; font.pixelSize: 14
                        }
                        Text {
                            anchors.right: parent.right
                            text: Math.round(slider.value / slider.modelData.max * 100) + "%"
                            color: view.dimText; font.family: view.sans; font.pixelSize: 13
                        }
                        Rectangle {
                            id: track
                            y: 28; width: parent.width; height: 6; radius: 3
                            color: Qt.alpha(theme.fg, 0.18)
                            Rectangle {
                                width: handle.x + handle.width / 2; height: parent.height; radius: 3
                                color: view.teal
                            }
                            Rectangle {
                                id: handle
                                width: 18; height: 18; radius: 9
                                anchors.verticalCenter: parent.verticalCenter
                                x: slider.value / slider.modelData.max * (track.width - width)
                                color: "white"
                            }
                            MouseArea {
                                anchors.fill: parent
                                anchors.topMargin: -10; anchors.bottomMargin: -10
                                cursorShape: Qt.PointingHandCursor
                                function setFrom(mouseX) {
                                    const f = Math.max(0, Math.min(1, (mouseX - handle.width / 2) / (track.width - handle.width)));
                                    slider.modelData.set(f * slider.modelData.max);
                                }
                                onPressed: mouse => setFrom(mouse.x)
                                onPositionChanged: mouse => { if (pressed) setFrom(mouse.x) }
                            }
                        }
                        Accessible.role: Accessible.Slider
                        Accessible.name: slider.modelData.label
                    }
                }
            }
        }

        Text {
            width: parent.width
            wrapMode: Text.Wrap
            text: "Photos are credited in the About page."
            color: view.dimText; font.family: view.sans; font.pixelSize: 12
        }
    }
}
