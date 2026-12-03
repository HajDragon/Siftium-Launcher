import QtQuick

// The animated Siftium mascot: frames of a sprite sheet (8 x 5, transparent
// background), advanced by a timer.
Item {
    id: root
    readonly property int frames: 40
    readonly property int cols: 8
    property int frame: 0
    implicitWidth: 150; implicitHeight: 130

    Item {
        anchors.fill: parent
        clip: true
        Image {
            source: "assets/siftium-logo-sheet.png"
            smooth: true; mipmap: true
            width: root.cols * root.width
            height: Math.ceil(root.frames / root.cols) * root.height
            x: -(root.frame % root.cols) * root.width
            y: -Math.floor(root.frame / root.cols) * root.height
        }
    }
    Timer {
        interval: 100; repeat: true; running: root.visible
        onTriggered: root.frame = (root.frame + 1) % root.frames
    }
}
