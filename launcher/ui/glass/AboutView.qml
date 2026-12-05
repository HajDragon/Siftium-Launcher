import QtQuick

// About page, liquid glass: who Siftium is, which build this is, the license
// and where to find the code. `about` is ui/AboutBridge.
Item {
    id: win

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    Flickable {
        id: scroller
        anchors.fill: parent
        contentHeight: Math.max(height, content.height + 64)
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: content
            y: 32
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(760, win.width - 64)
            spacing: 18

            // ---------- identity ----------
            Glass {
                backdrop: sky
                width: parent.width
                height: identity.height + 56
                radius: 32
                tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

                Column {
                    id: identity
                    y: 28
                    width: parent.width
                    spacing: 8

                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "assets/siftium-spinner.svg"
                        sourceSize: Qt.size(112, 112)
                        width: 112; height: 112
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: about.name.toUpperCase()
                        color: theme.text; font.family: win.pixel; font.pixelSize: 30; font.letterSpacing: 3
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: about.version
                        color: win.tealLight; font.family: win.sans; font.pixelSize: 15
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width - 96
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: about.description
                        color: win.lav; font.family: win.sans; font.pixelSize: 15
                    }
                    Item { width: 1; height: 6 }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 12
                        PillButton { accent: true; text: "SOURCE CODE"; onClicked: Qt.openUrlExternally(about.url) }
                        PillButton { text: "ABOUT QT"; onClicked: about.aboutQt() }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: about.copyright
                        color: win.dim; font.family: win.sans; font.pixelSize: 12
                    }
                }
            }

            // ---------- build ----------
            Glass {
                backdrop: sky
                width: parent.width
                height: buildInfo.height + 40
                radius: 28
                tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

                Column {
                    id: buildInfo
                    x: 28; y: 20
                    width: parent.width - 56
                    spacing: 6

                    Text {
                        text: "BUILD"
                        color: win.pink; font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 2
                    }
                    Repeater {
                        model: [about.platform,
                                about.commit !== "" ? qsTr("Commit: %1").arg(about.commit) : "",
                                about.buildDate !== "" ? qsTr("Build date: %1").arg(about.buildDate) : "",
                                about.channel !== "" ? qsTr("Channel: %1").arg(about.channel) : ""]
                        delegate: Text {
                            required property string modelData
                            visible: modelData !== ""
                            height: visible ? implicitHeight : 0
                            width: buildInfo.width
                            text: modelData
                            elide: Text.ElideRight
                            color: win.lav; font.family: win.sans; font.pixelSize: 14
                        }
                    }
                }
            }

            // ---------- license ----------
            Glass {
                backdrop: sky
                width: parent.width
                height: licenseText.height + 56
                radius: 28
                tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

                Text {
                    x: 28; y: 20
                    text: "LICENSE"
                    color: win.pink; font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 2
                }
                Text {
                    id: licenseText
                    x: 28; y: 48
                    width: parent.width - 56
                    wrapMode: Text.Wrap
                    textFormat: Text.RichText
                    text: about.license
                    color: win.lav; font.family: win.sans; font.pixelSize: 14
                    linkColor: win.tealLight
                    onLinkActivated: link => Qt.openUrlExternally(link)
                    HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                }
            }
        }
    }
}
