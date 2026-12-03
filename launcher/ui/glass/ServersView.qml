import QtQuick
import QtQuick.Effects

// Servers screen, liquid glass. Home: grid of server cards; detail: hero
// with the Start/Stop orb and Console / Properties / Share tabs.
// `servers` is the C++ bridge (ui/dialogs/ServersDialog).
Item {
    id: win

    // Siftium palette.
    readonly property color pink: "#ff8fcf"
    readonly property color teal: "#33c9c0"
    readonly property color tealLight: "#9ff3e6"
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property color night: "#1a1030"
    // Minecrafter has letters and digits only: text with punctuation uses
    // `sans`, logs use `mono` so they stay readable when small.
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string mono: "Cascadia Mono"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    property string current: ""   // selected server, "" = home grid
    property int tab: 0           // 0 console, 1 properties, 2 share
    property double now: Date.now()
    Timer { interval: 1000; running: true; repeat: true; onTriggered: win.now = Date.now() }

    function info(name) {
        for (const s of servers.list)
            if (s.name === name) return s;
        return { name: "", version: "", port: 0, running: false, shared: false, tailscale: false, address: "", players: 0, maxPlayers: 20, startedAt: 0 };
    }
    readonly property var sel: { servers.list; return info(current) }
    function uptime(startedAt) {
        if (!startedAt) return "OFF";
        const m = Math.max(0, Math.floor((now - startedAt) / 60000));
        return m >= 60 ? Math.floor(m / 60) + "H " + (m % 60) + "M" : m + "M";
    }

    function open(name) {
        current = name;
        tab = 0;
        loadLog();
        loadProperties();
    }

    // ---------- console ----------
    ListModel { id: logModel }
    property string partialLine: ""
    function addText(text) {
        const lines = (partialLine + text).split("\n");
        partialLine = lines.pop();
        for (const line of lines)
            logModel.append({ line: line.replace(/\r$/, "") });
        if (logModel.count > 5000)
            logModel.remove(0, logModel.count - 5000);
    }
    function loadLog() {
        logModel.clear();
        partialLine = "";
        addText(servers.log(current));
    }
    Connections {
        target: servers
        function onLogAppended(name, text) { if (name === win.current) win.addText(text) }
    }

    // ---------- properties ----------
    ListModel { id: propModel }
    function loadProperties() {
        propModel.clear();
        for (const p of servers.properties(current))
            propModel.append(p);
    }
    function saveProperties() {
        const values = [];
        for (let i = 0; i < propModel.count; ++i)
            values.push({ key: propModel.get(i).key, value: propModel.get(i).value });
        if (servers.saveProperties(current, values))
            savedNote.show();
    }

    // ===================================================================
    Item {
        id: scene
        anchors.fill: parent

        // The glass refracts MainView's sky, so the rail and this page share one backdrop.

        // ---------- header ----------
        Glass {
            backdrop: sky
            x: 16; y: 16 // same box as the Library header
            width: win.width - 32
            height: 76
            radius: 28

            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: 18
                spacing: 14

                Rectangle {
                    visible: win.current !== ""
                    anchors.verticalCenter: parent.verticalCenter
                    width: 44; height: 44; radius: 22
                    color: Qt.rgba(1, 1, 1, backHover.hovered ? 0.22 : 0.10)
                    border.color: Qt.rgba(1, 1, 1, 0.3)
                    Text { anchors.centerIn: parent; text: "‹"; color: win.lav; font.pixelSize: 28; font.family: win.sans }
                    HoverHandler { id: backHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: win.current = "" }
                    Accessible.role: Accessible.Button
                    Accessible.name: "Back to all servers"
                }
                Image {
                    source: "assets/siftium-spinner.svg"
                    sourceSize: Qt.size(56, 56)
                    width: 56; height: 56
                    anchors.verticalCenter: parent.verticalCenter
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text { text: "SIFTIUM"; color: win.lav; font.family: win.pixel; font.pixelSize: 28; font.letterSpacing: 2 }
                    Text {
                        text: win.current === "" ? "SERVERS" : "SERVERS   " + win.current.toUpperCase()
                        color: win.teal; font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 3
                    }
                }
            }

            PillButton {
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                accent: true
                text: "+  NEW SERVER"
                onClicked: {
                    const name = servers.createServer();
                    if (name) win.open(name);
                }
            }
        }

        // ---------- home: server cards ----------
        Item {
            id: home
            anchors.fill: parent
            opacity: win.current === "" ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            transform: Translate { y: win.current === "" ? 0 : -24; Behavior on y { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } } }

            Text {
                x: 24; y: 118
                text: "YOUR SERVERS"
                color: win.dim; font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 3
            }

            Flickable {
                x: 16; y: 148
                width: win.width - 32
                height: win.height - y - 20
                contentHeight: grid.height + 20
                clip: false
                interactive: contentHeight > height

                Flow {
                    id: grid
                    width: parent.width
                    spacing: 22

                    Repeater {
                        model: servers.list
                        delegate: Glass {
                            id: card
                            required property var modelData
                            backdrop: sky
                            width: 300; height: 210
                            radius: 32
                            strength: cardHover.hovered ? 52 : 34
                            tint: modelData.running ? Qt.rgba(0.07, 0.26, 0.30, 0.24) : Qt.rgba(0.12, 0.07, 0.20, 0.30)
                            Behavior on strength { NumberAnimation { duration: 220 } }
                            transform: Translate { y: cardHover.hovered ? -5 : 0; Behavior on y { NumberAnimation { duration: 180 } } }

                            HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: win.open(card.modelData.name) }
                            Accessible.role: Accessible.Button
                            Accessible.name: "Open server " + modelData.name

                            Text {
                                x: 24; y: 22
                                width: parent.width - 80
                                elide: Text.ElideRight
                                text: card.modelData.name.toUpperCase()
                                color: win.lav; font.family: win.pixel; font.pixelSize: 21; font.letterSpacing: 1
                            }
                            Item {
                                x: parent.width - 46; y: 24
                                width: 22; height: 22
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 22; height: 22; radius: 11
                                    color: win.teal
                                    visible: card.modelData.running
                                    SequentialAnimation on opacity {
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 0.55; to: 0.05; duration: 1300 }
                                        NumberAnimation { from: 0.05; to: 0.55; duration: 1300 }
                                    }
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 12; height: 12; radius: 6
                                    color: card.modelData.running ? win.tealLight : "#6b5f80"
                                }
                            }

                            Row {
                                x: 24; y: 72
                                spacing: 10
                                Text {
                                    text: card.modelData.players
                                    color: "white"; font.family: win.pixel; font.pixelSize: 52
                                }
                                Text {
                                    anchors.bottom: parent.bottom
                                    anchors.bottomMargin: 10
                                    text: "OF " + card.modelData.maxPlayers + "\nPLAYERS"
                                    color: win.dim; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 1
                                    lineHeight: 1.2
                                }
                            }

                            Row {
                                x: 22
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 22
                                spacing: 8
                                Chip { visible: card.modelData.version !== ""; text: card.modelData.version; pixel: false }
                                Chip { text: card.modelData.running ? "RUNNING" : "STOPPED"; tone: card.modelData.running ? win.tealLight : win.dim }
                                Chip { visible: card.modelData.address !== ""; text: "ONLINE"; tone: win.pink }
                            }
                        }
                    }

                    // New server card.
                    Glass {
                        backdrop: sky
                        width: 300; height: 210
                        radius: 32
                        strength: newHover.hovered ? 52 : 34
                        tint: Qt.rgba(0.20, 0.08, 0.22, 0.18)
                        Behavior on strength { NumberAnimation { duration: 220 } }
                        HoverHandler { id: newHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                const name = servers.createServer();
                                if (name) win.open(name);
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: "New server"

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 14
                            radius: 22
                            color: "transparent"
                            border.color: Qt.rgba(1, 0.56, 0.81, newHover.hovered ? 0.7 : 0.35)
                            border.width: 2
                        }
                        Column {
                            anchors.centerIn: parent
                            spacing: 10
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "+"; color: win.pink; font.pixelSize: 54; font.family: win.sans; font.weight: Font.Light
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "NEW SERVER"; color: win.lav; font.family: win.pixel; font.pixelSize: 16; font.letterSpacing: 2
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "Vanilla, or modded with your mods"
                                color: win.dim; font.family: win.sans; font.pixelSize: 13
                            }
                        }
                    }
                }
            }
        }

        // ---------- detail ----------
        Item {
            id: detail
            anchors.fill: parent
            opacity: win.current !== "" ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            transform: Translate { id: detailShift; y: win.current !== "" ? 0 : 24; Behavior on y { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } } }

            Glass {
                id: hero
                backdrop: sky
                x: 16; y: 108
                width: win.width - 32
                height: 176
                radius: 34
                tint: win.sel.running ? Qt.rgba(0.07, 0.24, 0.28, 0.24) : Qt.rgba(0.12, 0.07, 0.20, 0.30)

                Column {
                    x: 30; y: 24
                    spacing: 8
                    Text {
                        text: win.sel.name.toUpperCase()
                        color: win.lav; font.family: win.pixel; font.pixelSize: 38; font.letterSpacing: 2
                    }
                    Row {
                        spacing: 10
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 10; height: 10; radius: 5
                            color: win.sel.running ? win.tealLight : "#6b5f80"
                        }
                        Text {
                            text: win.sel.running ? "RUNNING" : "STOPPED"
                            color: win.sel.running ? win.tealLight : win.dim
                            font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 2
                        }
                        Text {
                            text: "·  Minecraft " + win.sel.version + "  ·  " + ({fabric: "Fabric", quilt: "Quilt", forge: "Forge", neoforge: "NeoForge"}[win.sel.loader] || "Vanilla") + "  ·  Port " + win.sel.port
                            color: win.dim; font.family: win.sans; font.pixelSize: 14
                        }
                    }
                }

                Row {
                    x: 30
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 22
                    spacing: 34
                    Repeater {
                        model: [
                            { v: String(win.sel.players), l: "OF " + win.sel.maxPlayers + " PLAYERS" },
                            { v: win.uptime(win.sel.startedAt), l: "UPTIME" },
                            { v: "2 GB", l: "MEMORY" }
                        ]
                        delegate: Column {
                            required property var modelData
                            spacing: 2
                            Text { text: modelData.v; color: "white"; font.family: win.pixel; font.pixelSize: 24 }
                            Text { text: modelData.l; color: win.dim; font.family: win.pixel; font.pixelSize: 10; font.letterSpacing: 2 }
                        }
                    }
                }

                Rectangle {
                    visible: win.sel.address !== ""
                    anchors.right: parent.right
                    anchors.rightMargin: 200
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 24
                    height: 46
                    width: addr.implicitWidth + copy.width + 48
                    radius: 23
                    color: Qt.rgba(1, 0.56, 0.81, 0.14)
                    border.color: Qt.rgba(1, 0.56, 0.81, 0.5)
                    Column {
                        x: 18
                        anchors.verticalCenter: parent.verticalCenter
                        Text { text: "PLAYERS JOIN AT"; color: win.pink; font.family: win.pixel; font.pixelSize: 9; font.letterSpacing: 2 }
                        Text { id: addr; text: win.sel.address; color: "white"; font.family: win.sans; font.pixelSize: 15; font.weight: Font.DemiBold }
                    }
                    PillButton {
                        id: copy
                        anchors.right: parent.right
                        anchors.rightMargin: 5
                        anchors.verticalCenter: parent.verticalCenter
                        height: 36
                        property bool copied: false
                        text: copied ? "COPIED" : "COPY"
                        onClicked: { servers.copy(win.sel.address); copied = true; copiedTimer.restart() }
                        Timer { id: copiedTimer; interval: 1600; onTriggered: copy.copied = false }
                    }
                }
            }

            Glass {
                id: tabsBar
                backdrop: sky
                x: 16; y: 304
                width: 3 * 150 + 12
                height: 58
                radius: 29
                tint: Qt.rgba(0.12, 0.07, 0.20, 0.30)

                // Liquid pill under the active tab label; springs between tabs.
                Glass {
                    backdrop: sky
                    x: 6 + win.tab * 150
                    y: 6
                    width: 150; height: 46
                    radius: 23
                    bevel: 23
                    strength: 28
                    frost: 2
                    tint: Qt.rgba(1, 1, 1, 0.16)
                    Behavior on x { SpringAnimation { spring: 3.2; damping: 0.28; epsilon: 0.2 } }
                }
                Row {
                    x: 6; y: 6
                    Repeater {
                        model: ["CONSOLE", "PROPERTIES", "SHARE"]
                        delegate: Item {
                            required property string modelData
                            required property int index
                            width: 150; height: 46
                            Text {
                                anchors.centerIn: parent
                                text: modelData
                                color: win.tab === index ? "white" : win.dim
                                font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 2
                            }
                            TapHandler {
                                onTapped: {
                                    win.tab = index;
                                    if (index === 1) win.loadProperties();
                                }
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            Accessible.role: Accessible.PageTab
                            Accessible.name: modelData
                        }
                    }
                }
            }

            Row {
                anchors.verticalCenter: tabsBar.verticalCenter
                x: tabsBar.x + tabsBar.width + 14
                spacing: 10
                PillButton {
                    text: "OPEN FOLDER"
                    onClicked: servers.openFolder(win.current)
                }
                PillButton {
                    danger: true
                    text: "DELETE"
                    // Back to the grid afterwards: the server is gone.
                    onClicked: if (servers.removeServer(win.current)) win.current = ""
                }
            }

            Glass {
                id: content
                backdrop: sky
                x: 16; y: 382
                width: win.width - 32
                height: win.height - y - 24
                radius: 32
                frost: 12
                tint: Qt.rgba(0.06, 0.04, 0.12, 0.48)

                // Console.
                Item {
                    anchors.fill: parent
                    anchors.margins: 20
                    visible: win.tab === 0

                    ListView {
                        id: logView
                        anchors.fill: parent
                        anchors.bottomMargin: 62
                        clip: true
                        model: logModel
                        spacing: 3
                        // After layout, or the newest line ends up just out of view.
                        onCountChanged: Qt.callLater(positionViewAtEnd)
                        delegate: Text {
                            required property string line
                            width: logView.width
                            wrapMode: Text.WrapAnywhere
                            text: line
                            font.family: win.mono
                            font.pixelSize: 13
                            color: line.startsWith("[Siftium]") ? win.tealLight
                                 : line.startsWith(">") ? "#ffd27a"
                                 : line.indexOf(" joined the game") >= 0 || line.indexOf("]: <") >= 0 ? win.pink
                                 : line.indexOf("WARN") >= 0 || line.indexOf("ERROR") >= 0 ? "#ffb08a"
                                 : "#e9e3f5"
                        }
                        Text {
                            visible: logView.count === 0
                            anchors.centerIn: parent
                            text: "Start the server to see its console here."
                            color: win.dim; font.family: win.sans; font.pixelSize: 14
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 48
                        radius: 24
                        color: Qt.rgba(1, 1, 1, input.activeFocus ? 0.14 : 0.08)
                        border.color: Qt.rgba(1, 1, 1, input.activeFocus ? 0.45 : 0.22)
                        Text {
                            x: 20; anchors.verticalCenter: parent.verticalCenter
                            text: "›"; color: win.pink; font.pixelSize: 22; font.family: win.sans
                        }
                        TextInput {
                            id: input
                            x: 42
                            width: parent.width - 60
                            anchors.verticalCenter: parent.verticalCenter
                            color: "white"
                            font.family: win.mono
                            font.pixelSize: 14
                            enabled: win.sel.running
                            Text {
                                visible: !input.text && !input.activeFocus
                                text: win.sel.running ? "Type a server command, e.g. op <player>" : "Start the server to send commands"
                                color: win.dim; font.family: win.sans; font.pixelSize: 14
                            }
                            onAccepted: {
                                if (!text) return;
                                servers.command(win.current, text);
                                text = "";
                            }
                        }
                    }
                }

                // Properties.
                Item {
                    anchors.fill: parent
                    anchors.margins: 20
                    visible: win.tab === 1

                    Rectangle {
                        id: search
                        width: 320; height: 40; radius: 20
                        visible: propModel.count > 0
                        color: Qt.rgba(1, 1, 1, 0.08)
                        border.color: Qt.rgba(1, 1, 1, 0.22)
                        TextInput {
                            id: filter
                            x: 18; width: parent.width - 36
                            anchors.verticalCenter: parent.verticalCenter
                            color: "white"; font.family: win.sans; font.pixelSize: 14
                            Text { visible: !filter.text; text: "Search properties"; color: win.dim; font: filter.font }
                        }
                    }
                    Text {
                        id: savedNote
                        anchors.right: saveButton.left
                        anchors.rightMargin: 14
                        anchors.verticalCenter: search.verticalCenter
                        text: win.sel.running ? "Saved. Restart the server to apply." : "Saved."
                        color: win.tealLight; font.family: win.sans; font.pixelSize: 13
                        opacity: 0
                        function show() { opacity = 1; savedTimer.restart() }
                        Behavior on opacity { NumberAnimation { duration: 200 } }
                        Timer { id: savedTimer; interval: 2400; onTriggered: savedNote.opacity = 0 }
                    }
                    PillButton {
                        id: saveButton
                        visible: propModel.count > 0
                        anchors.right: parent.right
                        anchors.verticalCenter: search.verticalCenter
                        accent: true
                        text: "SAVE"
                        onClicked: win.saveProperties()
                    }
                    Text {
                        visible: propModel.count === 0
                        anchors.centerIn: parent
                        text: "server.properties is created the first time the server starts.\nStart it once, then edit its options here."
                        horizontalAlignment: Text.AlignHCenter
                        color: win.dim; font.family: win.sans; font.pixelSize: 14
                    }

                    GridView {
                        anchors.fill: parent
                        anchors.topMargin: 58
                        clip: true
                        cellWidth: width / Math.max(1, Math.floor(width / 380))
                        cellHeight: 54
                        model: propModel
                        delegate: Item {
                            id: prop
                            required property int index
                            required property string key
                            required property string value
                            width: GridView.view.cellWidth
                            height: visible ? 54 : 0
                            visible: !filter.text || key.indexOf(filter.text.toLowerCase()) >= 0
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: 5
                                radius: 14
                                color: Qt.rgba(1, 1, 1, valueInput.activeFocus ? 0.12 : 0.06)
                                border.color: Qt.rgba(1, 1, 1, valueInput.activeFocus ? 0.4 : 0.12)
                                Text {
                                    x: 14; anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width * 0.5 - 14
                                    elide: Text.ElideRight
                                    text: prop.key; color: win.dim; font.family: win.mono; font.pixelSize: 13
                                }
                                TextInput {
                                    id: valueInput
                                    anchors.right: parent.right
                                    anchors.rightMargin: 14
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width * 0.45
                                    horizontalAlignment: TextInput.AlignRight
                                    clip: true
                                    text: prop.value
                                    color: "white"; font.family: win.sans; font.pixelSize: 14
                                    onTextEdited: propModel.setProperty(prop.index, "value", text)
                                    Accessible.name: prop.key
                                }
                            }
                        }
                    }
                }

                // Share (playit.gg, Tailscale).
                Flickable {
                    anchors.fill: parent
                    anchors.margins: 28
                    visible: win.tab === 2
                    onVisibleChanged: if (visible) servers.refreshTailscale()
                    clip: true
                    contentHeight: shareColumn.height
                    boundsBehavior: Flickable.StopAtBounds

                    Column {
                        id: shareColumn
                        width: Math.min(parent.width, 680)
                        spacing: 18

                        Row {
                            spacing: 16
                            Rectangle {
                                width: 64; height: 34; radius: 17
                                color: win.sel.shared ? Qt.rgba(0.2, 0.79, 0.75, 0.55) : Qt.rgba(1, 1, 1, 0.12)
                                border.color: Qt.rgba(1, 1, 1, 0.35)
                                Rectangle {
                                    width: 26; height: 26; radius: 13
                                    y: 4
                                    x: win.sel.shared ? parent.width - width - 4 : 4
                                    color: "white"
                                    Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
                                }
                                TapHandler { onTapped: servers.setShared(win.current, !win.sel.shared) }
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                Accessible.role: Accessible.CheckBox
                                Accessible.name: "Share online with playit.gg"
                                Accessible.checked: win.sel.shared
                            }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                Text { text: "SHARE ONLINE"; color: "white"; font.family: win.pixel; font.pixelSize: 18; font.letterSpacing: 2 }
                                Text { text: "Friends join from anywhere through a free playit.gg tunnel. No port forwarding."; color: win.dim; font.family: win.sans; font.pixelSize: 14 }
                            }
                        }

                        Rectangle {
                            width: parent.width
                            height: 96
                            radius: 24
                            color: Qt.rgba(1, 0.56, 0.81, 0.10)
                            border.color: Qt.rgba(1, 0.56, 0.81, 0.40)
                            Column {
                                x: 22; anchors.verticalCenter: parent.verticalCenter
                                spacing: 6
                                Text { text: "PUBLIC ADDRESS"; color: win.pink; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 2 }
                                Text {
                                    text: win.sel.address !== "" ? win.sel.address
                                        : !win.sel.shared ? "Sharing is off. Only players on your network can join (port " + win.sel.port + ")."
                                        : win.sel.running ? "Restart the server to share it online."
                                        : "Gets an address when the server starts."
                                    color: "white"; font.family: win.sans; font.pixelSize: win.sel.address !== "" ? 22 : 16
                                    font.weight: Font.DemiBold
                                }
                            }
                        }

                        Row {
                            spacing: 12
                            PillButton { text: "LINK AGAIN"; onClicked: servers.linkAgain() }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Use this if sharing stopped working or to switch playit.gg accounts."
                                color: win.dim; font.family: win.sans; font.pixelSize: 13
                            }
                        }

                        // Tailscale: only shows the tailnet address; the server already listens on it.
                        Row {
                            spacing: 16
                            Rectangle {
                                width: 64; height: 34; radius: 17
                                color: win.sel.tailscale ? Qt.rgba(0.2, 0.79, 0.75, 0.55) : Qt.rgba(1, 1, 1, 0.12)
                                border.color: Qt.rgba(1, 1, 1, 0.35)
                                Rectangle {
                                    width: 26; height: 26; radius: 13
                                    y: 4
                                    x: win.sel.tailscale ? parent.width - width - 4 : 4
                                    color: "white"
                                    Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
                                }
                                TapHandler { onTapped: servers.setTailscale(win.current, !win.sel.tailscale) }
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                Accessible.role: Accessible.CheckBox
                                Accessible.name: "Share on Tailscale"
                                Accessible.checked: win.sel.tailscale
                            }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                Text { text: "TAILSCALE"; color: "white"; font.family: win.pixel; font.pixelSize: 18; font.letterSpacing: 2 }
                                Text { text: "Trusted friends with Tailscale join on your private tailnet address. Nothing is public."; color: win.dim; font.family: win.sans; font.pixelSize: 14 }
                            }
                        }

                        Rectangle {
                            id: tsCard
                            visible: win.sel.tailscale
                            readonly property string tsState: servers.tailscale.state
                            readonly property string address: tsState === "ready" ? servers.tailscale.ip + ":" + win.sel.port : ""
                            width: parent.width
                            height: 96
                            radius: 24
                            color: Qt.rgba(0.2, 0.79, 0.75, 0.10)
                            border.color: Qt.rgba(0.2, 0.79, 0.75, 0.40)
                            Column {
                                x: 22; anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 44 - tsButton.width
                                spacing: 4
                                Text { text: "TAILNET ADDRESS"; color: win.tealLight; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 2 }
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: tsCard.address !== "" ? tsCard.address
                                        : tsCard.tsState === "missing" ? "Tailscale isn't installed. Install it from tailscale.com and sign in."
                                        : tsCard.tsState === "notRunning" ? "Tailscale isn't running. Start it, then check again."
                                        : tsCard.tsState === "needsLogin" ? "Tailscale isn't signed in. Sign in from the Tailscale app."
                                        : "Checking Tailscale..."
                                    color: "white"; font.family: win.sans; font.pixelSize: tsCard.address !== "" ? 22 : 16
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    visible: tsCard.address !== "" && servers.tailscale.dnsName !== ""
                                    text: servers.tailscale.dnsName + ":" + win.sel.port
                                    color: win.dim; font.family: win.sans; font.pixelSize: 13
                                }
                            }
                            PillButton {
                                id: tsButton
                                anchors.right: parent.right
                                anchors.rightMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                property bool copied: false
                                text: tsCard.address === "" ? "CHECK AGAIN" : copied ? "COPIED" : "COPY"
                                onClicked: {
                                    if (tsCard.address === "") { servers.refreshTailscale(); return }
                                    servers.copy(tsCard.address); copied = true; tsCopiedTimer.restart()
                                }
                                Timer { id: tsCopiedTimer; interval: 1600; onTriggered: tsButton.copied = false }
                            }
                        }

                        Text {
                            visible: win.sel.tailscale
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: "Friends need Tailscale too, and this PC shared with them from the Tailscale admin console."
                            color: win.dim; font.family: win.sans; font.pixelSize: 13
                        }
                    }
                }
            }
        }
    }

    // Start / Stop orb: overlay glass, refracts the whole scene.
    Glass {
        backdrop: scene
        visible: detail.visible
        opacity: detail.opacity
        width: 132; height: 132
        x: win.width - 24 - 34 - width
        y: hero.y + (hero.height - height) / 2 + detailShift.y
        radius: width / 2
        bevel: width / 2
        strength: orbHover.hovered ? 64 : 50
        frost: 3
        tint: win.sel.running ? Qt.rgba(1.0, 0.45, 0.75, 0.30) : Qt.rgba(0.2, 0.79, 0.75, 0.32)
        Behavior on strength { NumberAnimation { duration: 200 } }

        Text {
            anchors.centerIn: parent
            text: win.sel.running ? "STOP" : "START"
            color: "white"
            font.family: win.pixel
            font.pixelSize: 22
            font.letterSpacing: 2
        }
        HoverHandler { id: orbHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: win.sel.running ? servers.stop(win.current) : servers.start(win.current) }
        Accessible.role: Accessible.Button
        Accessible.name: win.sel.running ? "Stop server" : "Start server"
    }
}
