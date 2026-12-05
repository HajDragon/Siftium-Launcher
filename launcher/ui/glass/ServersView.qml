import QtQuick
import QtQuick.Effects

// Servers screen, liquid glass. Home: grid of server cards; detail: hero
// with the Start/Stop orb and Console / Properties / Share tabs.
// `servers` is the C++ bridge (ui/dialogs/ServersDialog).
Item {
    id: win

    // Siftium palette.
    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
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
    property int tab: 0           // 0 console, 1 properties, 2 resources, 3 share
    property double now: Date.now()
    Timer { interval: 1000; running: true; repeat: true; onTriggered: win.now = Date.now() }

    function info(name) {
        for (const s of servers.list)
            if (s.name === name) return s;
        return { name: "", version: "", port: 0, running: false, shared: false, tailscale: false, address: "", players: 0, maxPlayers: 20, startedAt: 0,
                 resources: { preset: "lite", ramGb: 2, cpus: 2, storageGb: 10 } };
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
    // Rows: key, value, kind (bool, choice, number, text), order (file order).
    ListModel { id: propModel }
    readonly property var choices: ({
        "difficulty": ["peaceful", "easy", "normal", "hard"],
        "gamemode": ["survival", "creative", "adventure", "spectator"],
        "level-type": ["minecraft:normal", "minecraft:flat", "minecraft:large_biomes", "minecraft:amplified", "minecraft:single_biome_surface"],
        "region-file-compression": ["deflate", "lz4", "none"]
    })
    // Fixed at load, so typing "true" into a text value doesn't swap its editor.
    function kindOf(key, value) {
        if (value === "true" || value === "false") return "bool";
        if (choices[key] && choices[key].indexOf(value) >= 0) return "choice";
        if (/^-?\d+$/.test(value)) return "number";
        return "text";
    }
    function loadProperties() {
        propModel.clear();
        const list = servers.properties(current);
        for (let i = 0; i < list.length; ++i)
            propModel.append({ key: list[i].key, value: list[i].value, kind: kindOf(list[i].key, list[i].value), order: i });
        reorder();
    }
    // "max players" finds max-players.
    property string query: ""
    onQueryChanged: reorder()
    function rank(key) {
        return !query ? 0 : key.startsWith(query) ? 0 : key.indexOf(query) >= 0 ? 1 : 2;
    }
    // Matches move to the top (prefix matches first); the rest keep file order below.
    function reorder() {
        const rows = [];
        for (let i = 0; i < propModel.count; ++i)
            rows.push({ key: propModel.get(i).key, rank: rank(propModel.get(i).key), order: propModel.get(i).order });
        rows.sort((a, b) => a.rank - b.rank || a.order - b.order);
        for (let i = 0; i < rows.length; ++i) {
            let j = i;
            while (propModel.get(j).key !== rows[i].key) ++j;
            if (j !== i) propModel.move(j, i, 1);
        }
        propGrid.positionViewAtBeginning();
    }
    function saveProperties() {
        const values = [];
        for (let i = 0; i < propModel.count; ++i)
            values.push({ key: propModel.get(i).key, value: propModel.get(i).value });
        if (servers.saveProperties(current, values))
            savedNote.show();
    }

    // ---------- resources ----------
    property real diskGb: 0

    // - value + for whole numbers; `edited` gets the clamped new value.
    component Stepper: Rectangle {
        id: stepper
        property int value: 0
        property int from: 1
        property int to: 9999
        property int step: 1
        property string unit: ""
        property string label: ""
        signal edited(int value)
        function push(v) { v = Math.max(from, Math.min(to, v)); if (v !== value) edited(v) }
        width: 196; height: 40; radius: 20
        color: Qt.alpha(theme.fg, 0.08)
        border.color: Qt.alpha(theme.fg, valueField.activeFocus ? 0.45 : 0.22)
        Repeater {
            model: [{ t: "\u2212", d: -1 }, { t: "+", d: 1 }]
            delegate: Rectangle {
                required property var modelData
                x: modelData.d < 0 ? 4 : stepper.width - 36; y: 4
                width: 32; height: 32; radius: 16
                color: Qt.alpha(theme.fg, stepHover.hovered ? 0.2 : 0.08)
                opacity: (modelData.d < 0 ? stepper.value > stepper.from : stepper.value < stepper.to) ? 1 : 0.35
                Text { anchors.centerIn: parent; text: modelData.t; color: theme.text; font.family: "Segoe UI Variable Text"; font.pixelSize: 20 }
                HoverHandler { id: stepHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: stepper.push(stepper.value + modelData.d * stepper.step) }
                Accessible.role: Accessible.Button
                Accessible.name: (modelData.d < 0 ? "Less " : "More ") + stepper.label
            }
        }
        TextInput {
            id: valueField
            anchors.centerIn: parent
            width: stepper.width - 80
            horizontalAlignment: TextInput.AlignHCenter
            text: stepper.value + (activeFocus ? "" : stepper.unit)
            validator: RegularExpressionValidator { regularExpression: /-?\d{0,6}( ?[A-Za-z]*)/ }
            color: theme.text; font.family: "Segoe UI Variable Text"; font.pixelSize: 15; font.weight: Font.DemiBold
            selectByMouse: true
            onEditingFinished: {
                const v = parseInt(text);
                text = Qt.binding(() => stepper.value + (activeFocus ? "" : stepper.unit));
                if (!isNaN(v)) stepper.push(v);
            }
            Accessible.name: stepper.label
        }
        WheelHandler { onWheel: event => stepper.push(stepper.value + (event.angleDelta.y > 0 ? 1 : -1) * stepper.step) }
    }

    // On/off switch, the one the Share tab uses.
    component Toggle: Rectangle {
        id: toggle
        property bool on: false
        property string label: ""
        signal toggled()
        width: 64; height: 34; radius: 17
        color: on ? Qt.rgba(0.2, 0.79, 0.75, 0.55) : Qt.alpha(theme.fg, 0.12)
        border.color: Qt.alpha(theme.fg, 0.35)
        Rectangle {
            width: toggle.height - 8; height: width; radius: width / 2
            y: 4
            x: toggle.on ? toggle.width - width - 4 : 4
            color: "white"
            Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
        }
        TapHandler { onTapped: toggle.toggled() }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Accessible.role: Accessible.CheckBox
        Accessible.name: label
        Accessible.checked: on
        Accessible.onToggleAction: toggled()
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
                    color: Qt.alpha(theme.fg, backHover.hovered ? 0.22 : 0.10)
                    border.color: Qt.alpha(theme.fg, 0.3)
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
                                    color: theme.text; font.family: win.pixel; font.pixelSize: 52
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
                            { v: win.sel.resources.ramGb + " GB", l: "MEMORY" }
                        ]
                        delegate: Column {
                            required property var modelData
                            spacing: 2
                            Text { text: modelData.v; color: theme.text; font.family: win.pixel; font.pixelSize: 24 }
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
                        Text { id: addr; text: win.sel.address; color: theme.text; font.family: win.sans; font.pixelSize: 15; font.weight: Font.DemiBold }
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
                width: 4 * 150 + 12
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
                    tint: Qt.alpha(theme.fg, 0.16)
                    Behavior on x { SpringAnimation { spring: 3.2; damping: 0.28; epsilon: 0.2 } }
                }
                Row {
                    x: 6; y: 6
                    Repeater {
                        model: ["CONSOLE", "PROPERTIES", "RESOURCES", "SHARE"]
                        delegate: Item {
                            required property string modelData
                            required property int index
                            width: 150; height: 46
                            Text {
                                anchors.centerIn: parent
                                text: modelData
                                color: win.tab === index ? theme.text : win.dim
                                font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 2
                            }
                            TapHandler {
                                onTapped: {
                                    win.tab = index;
                                    if (index === 1) win.loadProperties();
                                    if (index === 2) win.diskGb = servers.diskUsage(win.current);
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
                                 : line.startsWith(">") ? (theme.mode === "light" ? "#9a6400" : "#ffd27a")
                                 : line.indexOf(" joined the game") >= 0 || line.indexOf("]: <") >= 0 ? win.pink
                                 : line.indexOf("WARN") >= 0 || line.indexOf("ERROR") >= 0 ? (theme.mode === "light" ? "#b2472a" : "#ffb08a")
                                 : win.lav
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
                        color: Qt.alpha(theme.fg, input.activeFocus ? 0.14 : 0.08)
                        border.color: Qt.alpha(theme.fg, input.activeFocus ? 0.45 : 0.22)
                        Text {
                            x: 20; anchors.verticalCenter: parent.verticalCenter
                            text: "›"; color: win.pink; font.pixelSize: 22; font.family: win.sans
                        }
                        TextInput {
                            id: input
                            x: 42
                            width: parent.width - 60
                            anchors.verticalCenter: parent.verticalCenter
                            color: theme.text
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
                        color: Qt.alpha(theme.fg, 0.08)
                        border.color: Qt.alpha(theme.fg, filter.activeFocus ? 0.45 : 0.22)
                        TextInput {
                            id: filter
                            x: 18; width: parent.width - 36
                            anchors.verticalCenter: parent.verticalCenter
                            color: win.lav; font.family: win.sans; font.pixelSize: 14
                            onTextChanged: win.query = text.trim().toLowerCase().replace(/\s+/g, "-")
                            Text { visible: !filter.text; text: "Search properties"; color: win.dim; font: filter.font }
                            Accessible.name: "Search properties"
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
                        id: propGrid
                        anchors.fill: parent
                        anchors.topMargin: 58
                        clip: true
                        cellWidth: width / Math.max(1, Math.floor(width / 420))
                        cellHeight: 54
                        model: propModel
                        move: Transition { NumberAnimation { properties: "x,y"; duration: 240; easing.type: Easing.OutCubic } }
                        moveDisplaced: Transition { NumberAnimation { properties: "x,y"; duration: 240; easing.type: Easing.OutCubic } }
                        delegate: Item {
                            id: prop
                            required property int index
                            required property string key
                            required property string value
                            required property string kind
                            readonly property bool hit: win.query !== "" && win.rank(key) < 2
                            readonly property var options: kind === "choice" ? win.choices[key] : []
                            function set(v) { propModel.setProperty(index, "value", String(v)) }
                            width: GridView.view.cellWidth
                            height: 54
                            opacity: win.query === "" || hit ? 1 : 0.45
                            Behavior on opacity { NumberAnimation { duration: 200 } }
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: 5
                                radius: 14
                                color: prop.hit ? Qt.alpha(win.pink, 0.14) : Qt.alpha(theme.fg, valueInput.activeFocus ? 0.12 : 0.06)
                                border.color: prop.hit ? Qt.alpha(win.pink, 0.6) : Qt.alpha(theme.fg, valueInput.activeFocus ? 0.4 : 0.12)
                                Text {
                                    x: 14; anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - editors.width - 40
                                    elide: Text.ElideRight
                                    text: prop.key; color: prop.hit ? win.lav : win.dim; font.family: win.mono; font.pixelSize: 13
                                }
                                Item {
                                    id: editors
                                    anchors.right: parent.right
                                    anchors.rightMargin: 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: prop.kind === "bool" ? 52 : prop.kind === "number" ? 150 : Math.min(200, prop.width * 0.5)
                                    height: 32

                                    // true / false
                                    Toggle {
                                        visible: prop.kind === "bool"
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.right: parent.right
                                        width: 52; height: 28; radius: 14
                                        on: prop.value === "true"
                                        label: prop.key
                                        onToggled: prop.set(!on)
                                    }

                                    // Fixed options: < value >, a click on the value steps forward.
                                    Rectangle {
                                        id: choiceBox
                                        visible: prop.kind === "choice"
                                        anchors.fill: parent
                                        radius: 16
                                        color: Qt.alpha(theme.fg, 0.08)
                                        border.color: Qt.alpha(theme.fg, 0.2)
                                        function step(d) {
                                            const o = prop.options;
                                            prop.set(o[(o.indexOf(prop.value) + d + o.length) % o.length]);
                                        }
                                        Text {
                                            x: 10; anchors.verticalCenter: parent.verticalCenter
                                            text: "‹"; color: win.pink; font.pixelSize: 20; font.family: win.sans
                                            TapHandler { onTapped: choiceBox.step(-1) }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        }
                                        Text {
                                            anchors.centerIn: parent
                                            width: parent.width - 52
                                            horizontalAlignment: Text.AlignHCenter
                                            elide: Text.ElideRight
                                            text: prop.value.replace("minecraft:", "").replace(/_/g, " ")
                                            color: win.lav; font.family: win.sans; font.pixelSize: 14; font.weight: Font.DemiBold
                                            TapHandler { onTapped: choiceBox.step(1) }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        }
                                        Text {
                                            anchors.right: parent.right; anchors.rightMargin: 10
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "›"; color: win.pink; font.pixelSize: 20; font.family: win.sans
                                            TapHandler { onTapped: choiceBox.step(1) }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        }
                                        Accessible.role: Accessible.ComboBox
                                        Accessible.name: prop.key
                                        Accessible.description: prop.value
                                        Keys.onLeftPressed: step(-1)
                                        Keys.onRightPressed: step(1)
                                        activeFocusOnTab: visible
                                    }

                                    Stepper {
                                        visible: prop.kind === "number"
                                        anchors.fill: parent
                                        radius: 16
                                        value: parseInt(prop.value) || 0
                                        from: -999999; to: 999999
                                        label: prop.key
                                        onEdited: v => prop.set(v)
                                    }

                                    TextInput {
                                        id: valueInput
                                        visible: prop.kind === "text"
                                        anchors.fill: parent
                                        anchors.rightMargin: 6
                                        verticalAlignment: TextInput.AlignVCenter
                                        horizontalAlignment: TextInput.AlignRight
                                        clip: true
                                        text: prop.value
                                        color: win.lav; font.family: win.sans; font.pixelSize: 14
                                        selectByMouse: true
                                        onTextEdited: prop.set(text)
                                        Accessible.name: prop.key
                                    }
                                }
                            }
                        }
                    }
                }

                // Resources: RAM, CPU and storage, by preset or by hand.
                Flickable {
                    anchors.fill: parent
                    anchors.margins: 28
                    visible: win.tab === 2
                    clip: true
                    contentHeight: resColumn.height
                    boundsBehavior: Flickable.StopAtBounds

                    Column {
                        id: resColumn
                        width: Math.min(parent.width, 900)
                        spacing: 18
                        readonly property var res: win.sel.resources
                        readonly property var machine: servers.machine

                        Text { text: "PRESETS"; color: win.dim; font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 3 }

                        Row {
                            spacing: 14
                            Repeater {
                                model: servers.presets
                                delegate: Rectangle {
                                    id: preset
                                    required property var modelData
                                    readonly property bool active: resColumn.res.preset === modelData.preset
                                    readonly property bool tooBig: modelData.ramGb > resColumn.machine.ramGb || modelData.cpus > resColumn.machine.cpus
                                    width: (resColumn.width - 3 * 14) / 4
                                    height: 132
                                    radius: 22
                                    color: active ? Qt.rgba(0.2, 0.79, 0.75, 0.16) : Qt.alpha(theme.fg, presetHover.hovered ? 0.12 : 0.06)
                                    border.width: active ? 2 : 1
                                    border.color: active ? win.teal : Qt.alpha(theme.fg, presetHover.hovered ? 0.4 : 0.16)
                                    Behavior on color { ColorAnimation { duration: 160 } }
                                    Column {
                                        x: 18; y: 16
                                        spacing: 6
                                        Text {
                                            text: preset.modelData.preset.toUpperCase()
                                            color: preset.active ? win.tealLight : win.lav
                                            font.family: win.pixel; font.pixelSize: 17; font.letterSpacing: 2
                                        }
                                        Text { text: preset.modelData.ramGb + " GB memory"; color: win.lav; font.family: win.sans; font.pixelSize: 14 }
                                        Text { text: preset.modelData.cpus + " CPU cores"; color: win.lav; font.family: win.sans; font.pixelSize: 14 }
                                        Text { text: preset.modelData.storageGb + " GB storage"; color: win.lav; font.family: win.sans; font.pixelSize: 14 }
                                    }
                                    Text {
                                        visible: preset.tooBig
                                        anchors.bottom: parent.bottom; anchors.bottomMargin: 10
                                        x: 18
                                        text: "More than this PC has"
                                        color: win.pink; font.family: win.sans; font.pixelSize: 12
                                    }
                                    HoverHandler { id: presetHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: servers.setResources(win.current, preset.modelData.ramGb, preset.modelData.cpus, preset.modelData.storageGb) }
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.name: preset.modelData.preset + " preset"
                                    Accessible.checked: preset.active
                                }
                            }
                        }

                        Text {
                            text: resColumn.res.preset === "custom" ? "CUSTOM" : "FINE TUNE"
                            color: win.dim; font.family: win.pixel; font.pixelSize: 13; font.letterSpacing: 3
                        }

                        Repeater {
                            model: [
                                { label: "Memory", key: "ramGb", unit: " GB", step: 1, to: Math.max(1, resColumn.machine.ramGb),
                                  hint: "This PC has " + resColumn.machine.ramGb + " GB. Keep some free for Windows and your game." },
                                { label: "CPU cores", key: "cpus", unit: "", step: 1, to: Math.max(1, resColumn.machine.cpus),
                                  hint: "Of " + resColumn.machine.cpus + " on this PC. Java sizes its worker threads to this." },
                                { label: "Storage", key: "storageGb", unit: " GB", step: 5, to: 16384,
                                  hint: "A budget for the world, mods and logs. Siftium warns in the console when the server outgrows it." }
                            ]
                            delegate: Row {
                                id: limit
                                required property var modelData
                                spacing: 18
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 130
                                    text: limit.modelData.label
                                    color: win.lav; font.family: win.sans; font.pixelSize: 16; font.weight: Font.DemiBold
                                }
                                Stepper {
                                    anchors.verticalCenter: parent.verticalCenter
                                    value: resColumn.res[limit.modelData.key]
                                    unit: limit.modelData.unit
                                    step: limit.modelData.step
                                    to: limit.modelData.to
                                    label: limit.modelData.label
                                    onEdited: v => {
                                        const r = Object.assign({}, resColumn.res);
                                        r[limit.modelData.key] = v;
                                        servers.setResources(win.current, r.ramGb, r.cpus, r.storageGb);
                                    }
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: resColumn.width - 130 - 196 - 36
                                    wrapMode: Text.Wrap
                                    text: limit.modelData.hint
                                    color: win.dim; font.family: win.sans; font.pixelSize: 13
                                }
                            }
                        }

                        // Disk use against the storage budget.
                        Column {
                            width: parent.width
                            spacing: 8
                            readonly property bool over: win.diskGb > resColumn.res.storageGb
                            Text {
                                text: "USING " + win.diskGb.toFixed(1) + " GB OF " + resColumn.res.storageGb + " GB"
                                color: parent.over ? win.pink : win.dim
                                font.family: win.pixel; font.pixelSize: 12; font.letterSpacing: 2
                            }
                            Rectangle {
                                width: parent.width; height: 8; radius: 4
                                color: Qt.alpha(theme.fg, 0.12)
                                Rectangle {
                                    width: Math.max(8, parent.width * Math.min(1, win.diskGb / Math.max(1, resColumn.res.storageGb)))
                                    height: parent.height; radius: 4
                                    color: parent.parent.over ? win.pink : win.teal
                                    Behavior on width { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
                                }
                            }
                        }

                        Text {
                            visible: win.sel.running
                            text: "Changes apply the next time the server starts."
                            color: win.tealLight; font.family: win.sans; font.pixelSize: 13
                        }
                    }
                }

                // Share (playit.gg, Tailscale).
                Flickable {
                    anchors.fill: parent
                    anchors.margins: 28
                    visible: win.tab === 3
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
                            Toggle {
                                on: win.sel.shared
                                label: "Share online with playit.gg"
                                onToggled: servers.setShared(win.current, !win.sel.shared)
                            }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                Text { text: "SHARE ONLINE"; color: theme.text; font.family: win.pixel; font.pixelSize: 18; font.letterSpacing: 2 }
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
                                    color: theme.text; font.family: win.sans; font.pixelSize: win.sel.address !== "" ? 22 : 16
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
                            Toggle {
                                on: win.sel.tailscale
                                label: "Share on Tailscale"
                                onToggled: servers.setTailscale(win.current, !win.sel.tailscale)
                            }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                Text { text: "TAILSCALE"; color: theme.text; font.family: win.pixel; font.pixelSize: 18; font.letterSpacing: 2 }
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
                                    color: theme.text; font.family: win.sans; font.pixelSize: tsCard.address !== "" ? 22 : 16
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
            color: theme.text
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
