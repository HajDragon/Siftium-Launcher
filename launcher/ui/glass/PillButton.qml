import QtQuick

// Liquid-glass button for use on top of glass. The pill bends the scene behind
// it at the rim, lights its top and bottom edge and glows where the pointer is.
// It leans toward the pointer, grows when pressed and springs back.
// `accent` gives a darker glass for the main action.
Item {
    id: button
    property alias text: label.text
    property bool accent: false
    property bool danger: false // destructive action; looks like any other button
    property bool pixel: true
    signal clicked()

    // The scene the glass refracts: the item named "sky", found once.
    property Item backdrop: null
    property rect area: Qt.rect(0, 0, width, height)

    height: 40
    width: label.implicitWidth + 40
    opacity: enabled ? 1 : 0.4

    property real glowAmount: press.pressed ? 1 : (hover.hovered ? 0.35 : 0)
    Behavior on glowAmount { NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
    property real px: width / 2
    property real py: height / 2
    property real lean: 0
    property real leanY: 0

    scale: press.pressed ? 1 + Math.min(0.12, 7 / Math.max(width, height)) : 1
    Behavior on scale {
        NumberAnimation {
            duration: press.pressed ? 160 : 460
            easing.type: press.pressed ? Easing.OutCubic : Easing.OutBack
            easing.overshoot: 2.2
        }
    }
    transform: Translate { x: button.lean; y: button.leanY }

    function findSky(item) {
        if (!item)
            return null;
        if (item.objectName === "sky")
            return item;
        const kids = item.children;
        for (let i = 0; i < kids.length; ++i) {
            const hit = findSky(kids[i]);
            if (hit)
                return hit;
        }
        return null;
    }

    function track() {
        if (!backdrop && button.Window.window)
            backdrop = findSky(button.Window.window.contentItem);
        if (!backdrop || !visible)
            return;
        const p = button.mapToItem(backdrop, 0, 0);
        if (p.x !== area.x || p.y !== area.y || width !== area.width || height !== area.height)
            area = Qt.rect(p.x, p.y, width, height);
    }

    Connections {
        target: button.Window.window
        function onAfterAnimating() { button.track() }
    }
    Component.onCompleted: track()
    Window.onWindowChanged: track()

    ShaderEffectSource {
        id: behind
        sourceItem: button.backdrop
        sourceRect: button.area
        visible: false
    }

    ShaderEffect {
        anchors.fill: parent
        property var source: behind
        property size size: Qt.size(button.width, button.height)
        property real radius: button.height / 2
        property real bevel: Math.min(button.height / 2, 16)
        property real strength: 11
        property real glow: button.glowAmount
        property point glowPos: Qt.point(button.px, button.py)
        property real hasSource: button.backdrop ? 1 : 0
        // Light mode: the main action is a brighter glass, not a dark one.
        property color tintA: !button.accent ? Qt.alpha(theme.fg, 0.06) : theme.mode === "light" ? Qt.rgba(1, 1, 1, 0.6) : Qt.rgba(0.04, 0.03, 0.09, 0.45)
        property color tintB: tintA
        fragmentShader: "button.frag.qsb"
    }

    Text {
        id: label
        anchors.horizontalCenter: parent.horizontalCenter
        // The pixel font's line box is taller above than below, so centre its visible letters.
        y: Math.round(button.pixel
            ? button.height / 2 - baselineOffset - ink.tightBoundingRect.y - ink.tightBoundingRect.height / 2
            : (button.height - height) / 2)
        color: theme.text
        font.family: button.pixel ? "minecrafter" : "Segoe UI Variable Text"
        font.pixelSize: 14
        font.letterSpacing: button.pixel ? 1 : 0
    }

    TextMetrics { id: ink; font: label.font; text: label.text }

    // The glow and the lean chase the pointer on springs.
    SpringAnimation on px { spring: 3.2; damping: 0.4; to: hover.hovered ? hover.point.position.x : button.width / 2 }
    SpringAnimation on py { spring: 3.2; damping: 0.4; to: hover.hovered ? hover.point.position.y : button.height / 2 }
    SpringAnimation on lean { spring: 3.0; damping: 0.35; to: hover.hovered ? Math.max(-5, Math.min(5, (hover.point.position.x - button.width / 2) * 0.08)) : 0 }
    SpringAnimation on leanY { spring: 3.0; damping: 0.35; to: hover.hovered ? Math.max(-3, Math.min(3, (hover.point.position.y - button.height / 2) * 0.1)) : 0 }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: press; onTapped: button.clicked() }
    Accessible.role: Accessible.Button
    Accessible.name: label.text
}
