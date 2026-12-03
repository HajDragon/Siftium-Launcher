import QtQuick

// A liquid-glass slab. It can sit anywhere in the scene (inside layouts,
// moving, animating): every frame it finds where it is over `backdrop`,
// samples what is behind it there, and runs glass.frag over it.
// `backdrop` must not contain this item (render loop).
Item {
    id: glass
    required property Item backdrop
    property real radius: 24
    property real bevel: 24
    property real strength: 34
    property real frost: 9
    property color tint: Qt.rgba(0.10, 0.06, 0.18, 0.22)
    property rect area: Qt.rect(0, 0, width, height)

    function track() {
        if (!backdrop || !visible)
            return;
        const p = glass.mapToItem(backdrop, 0, 0);
        if (p.x !== area.x || p.y !== area.y || width !== area.width || height !== area.height)
            area = Qt.rect(p.x, p.y, width, height);
    }

    Connections {
        target: glass.Window.window
        function onAfterAnimating() { glass.track() }
    }
    Component.onCompleted: track()

    ShaderEffectSource {
        id: behind
        sourceItem: glass.backdrop
        sourceRect: glass.area
        visible: false
    }

    ShaderEffect {
        anchors.fill: parent
        property var source: behind
        property size size: Qt.size(glass.width, glass.height)
        property real radius: glass.radius
        property real bevel: glass.bevel
        property real strength: glass.strength
        property real frost: glass.frost
        property color tint: glass.tint
        fragmentShader: "glass.frag.qsb"
    }
}
