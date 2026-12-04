import QtQuick
import QtQuick.Effects

// The backdrop behind the liquid glass. By theme.mode: the Siftium night sky
// (gradient, drifting brand glows, twinkling sparkles, floating mascot), or the
// calmer dark and light scenes (glows and rising sparkles). When the user
// picked one in Settings, a wallpaper image (`wallpaper` bridge) with dim/blur
// replaces the painted scene.
Item {
    id: sky
    readonly property bool painted: wallpaper.source === ""
    readonly property bool siftium: painted && theme.mode === "siftium"
    readonly property bool calm: painted && theme.mode !== "siftium"
    readonly property bool light: theme.mode === "light"

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: theme.skyTop; Behavior on color { ColorAnimation { duration: 500 } } }
            GradientStop { position: 0.6; color: theme.skyMid; Behavior on color { ColorAnimation { duration: 500 } } }
            GradientStop { position: 1.0; color: theme.skyBottom; Behavior on color { ColorAnimation { duration: 500 } } }
        }
    }

    Image {
        id: photo
        visible: !sky.painted
        anchors.fill: parent
        source: wallpaper.source
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        sourceSize.width: Math.max(1, Math.round(sky.width))
        layer.enabled: wallpaper.blur > 0
        layer.effect: MultiEffect { blurEnabled: true; blur: wallpaper.blur; blurMax: 48; autoPaddingEnabled: false }
    }
    Rectangle {
        visible: !sky.painted
        anchors.fill: parent
        color: "black"
        opacity: wallpaper.dim
    }

    // Drifting glows: bright brand colours at night, softer in dark and light.
    Item {
        visible: sky.painted
        anchors.fill: parent
        layer.enabled: sky.painted
        layer.effect: MultiEffect { blurEnabled: true; blur: 1.0; blurMax: 64 }
        Repeater {
            model: [
                { c: "#ff8fcf", s: 0.55, x0: -0.10, y0: 0.05, dx: 0.06, dy: 0.05, t: 19000 },
                { c: "#c9529b", s: 0.40, x0: 0.10, y0: 0.55, dx: 0.05, dy: -0.06, t: 23000 },
                { c: "#33c9c0", s: 0.55, x0: 0.70, y0: 0.10, dx: -0.05, dy: 0.06, t: 21000 },
                { c: "#1b8f9c", s: 0.45, x0: 0.62, y0: 0.62, dx: -0.06, dy: -0.04, t: 25000 },
                { c: "#7b5bd6", s: 0.35, x0: 0.38, y0: 0.30, dx: 0.04, dy: 0.05, t: 17000 }
            ]
            delegate: Rectangle {
                required property var modelData
                property real phase: 0
                width: modelData.s * sky.width
                height: width
                radius: width / 2
                color: modelData.c
                opacity: sky.siftium ? 0.55 : sky.light ? 0.30 : 0.16
                Behavior on opacity { NumberAnimation { duration: 500 } }
                x: (modelData.x0 + modelData.dx * Math.sin(phase)) * sky.width
                y: (modelData.y0 + modelData.dy * Math.cos(phase)) * sky.height
                NumberAnimation on phase {
                    from: 0; to: Math.PI * 2
                    duration: modelData.t
                    loops: Animation.Infinite
                }
            }
        }
    }

    // Night sky: twinkling sparkles in place.
    Repeater {
        model: sky.siftium ? 26 : 0
        delegate: Text {
            required property int index
            readonly property real seed: Math.abs(Math.sin(index * 12.9898) * 43758.5453) % 1
            readonly property real seed2: Math.abs(Math.sin(index * 78.233) * 12345.678) % 1
            x: seed * sky.width
            y: seed2 * sky.height
            text: "✦"
            color: index % 3 === 0 ? "#9ff3e6" : "#f3e6ff"
            font.pixelSize: 8 + Math.round(seed * 14)
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                PauseAnimation { duration: 400 + seed * 2600 }
                NumberAnimation { from: 0.15; to: 0.95; duration: 1200 + seed2 * 900; easing.type: Easing.InOutSine }
                NumberAnimation { from: 0.95; to: 0.15; duration: 1400 + seed * 900; easing.type: Easing.InOutSine }
            }
        }
    }

    // Dark and light: sparkles rise slowly and fade, like dust in light.
    Repeater {
        model: sky.calm ? 18 : 0
        delegate: Text {
            id: mote
            required property int index
            readonly property real seed: Math.abs(Math.sin(index * 12.9898) * 43758.5453) % 1
            readonly property real seed2: Math.abs(Math.sin(index * 78.233) * 12345.678) % 1
            property real rise: 0
            x: seed * sky.width + 18 * Math.sin(rise * Math.PI * 2 + seed * 6)
            y: sky.height * (1.05 - ((seed2 + rise) % 1) * 1.1)
            text: "✦"
            color: sky.light ? (index % 2 ? "#e07ab8" : "#2fb3aa") : (index % 3 === 0 ? "#9ff3e6" : "#ffffff")
            font.pixelSize: 7 + Math.round(seed * 11)
            opacity: (sky.light ? 0.55 : 0.4) * Math.sin(((seed2 + rise) % 1) * Math.PI)
            NumberAnimation on rise {
                from: 0; to: 1
                duration: 26000 + mote.seed * 22000
                loops: Animation.Infinite
            }
        }
    }

    // Night sky: the mascot bobs bottom right.
    Image {
        visible: sky.siftium
        source: "assets/siftium-spinner.svg"
        sourceSize: Qt.size(560, 560)
        width: 560; height: 560
        x: sky.width - 470
        y: sky.height - 520 + bob
        opacity: 0.95
        property real bob: 0
        SequentialAnimation on bob {
            loops: Animation.Infinite
            NumberAnimation { from: 0; to: -22; duration: 3200; easing.type: Easing.InOutSine }
            NumberAnimation { from: -22; to: 0; duration: 3200; easing.type: Easing.InOutSine }
        }
    }
}
