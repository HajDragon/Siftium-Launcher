import QtQuick

// Rounded button for use on top of glass. `accent` gives the Siftium
// pink-to-teal gradient for the main action.
Rectangle {
    id: button
    property alias text: label.text
    property bool accent: false
    property bool danger: false // destructive action, e.g. Delete
    property bool pixel: true
    signal clicked()

    height: 40
    width: label.implicitWidth + 40
    radius: height / 2
    color: danger ? Qt.rgba(1, 0.4, 0.5, hover.hovered ? 0.32 : 0.16)
                  : Qt.rgba(1, 1, 1, hover.hovered ? 0.20 : 0.10)
    border.color: Qt.rgba(1, 1, 1, accent ? 0.55 : 0.28)
    gradient: accent ? accentGradient : null
    opacity: enabled ? (press.pressed ? 0.8 : 1) : 0.4
    scale: press.pressed ? 0.97 : 1
    Behavior on scale { NumberAnimation { duration: 90 } }

    Gradient {
        id: accentGradient
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: hover.hovered ? "#ffa3d8" : "#ff8fcf" }
        GradientStop { position: 1; color: hover.hovered ? "#4fd8cf" : "#33c9c0" }
    }

    Text {
        id: label
        anchors.centerIn: parent
        color: button.accent ? "#1a1030" : "#f3e6ff"
        font.family: button.pixel ? "minecrafter" : "Segoe UI Variable Text"
        font.pixelSize: button.pixel ? 14 : 14
        font.letterSpacing: button.pixel ? 1 : 0
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: press; onTapped: button.clicked() }
    Accessible.role: Accessible.Button
    Accessible.name: label.text
}
