import QtQuick

// Small tag: version, port, ONLINE badge...
Rectangle {
    id: chip
    property alias text: label.text
    property color tone: theme.text
    property bool pixel: true // Minecrafter has no punctuation: use pixel: false for "26.3"
    height: 26
    width: label.implicitWidth + 22
    radius: height / 2
    color: Qt.rgba(tone.r, tone.g, tone.b, 0.16)
    border.color: Qt.rgba(tone.r, tone.g, tone.b, 0.45)

    Text {
        id: label
        anchors.centerIn: parent
        color: chip.tone
        font.family: chip.pixel ? "minecrafter" : "Segoe UI Variable Text"
        font.pixelSize: chip.pixel ? 11 : 13
        font.weight: chip.pixel ? Font.Normal : Font.DemiBold
        font.letterSpacing: chip.pixel ? 1 : 0
    }
}
