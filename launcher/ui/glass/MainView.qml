import QtQuick

// Siftium main window, liquid glass. Rail on the left (pages, account),
// Library page with grouped instance cards and a detail panel, and the
// Servers page. `launcher` is the C++ bridge (ui/LauncherBridge): every
// button triggers one of MainWindow's existing actions.
Item {
    id: root

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property color night: "#1a1030"
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    readonly property int railWidth: 112
    readonly property int panelWidth: 340
    readonly property bool hasSelection: selectedInfo.id !== undefined

    readonly property var selectedInfo: {
        for (const i of launcher.instances)
            if (i.id === launcher.selected) return i;
        return {};
    }
    readonly property var details: { launcher.instances; return hasSelection ? launcher.details(launcher.selected) : {} }

    // Group names in display order; "" (no group) first, like the old view.
    readonly property var groups: {
        const seen = [];
        for (const i of launcher.instances)
            if (seen.indexOf(i.group) < 0) seen.push(i.group);
        return seen.sort((a, b) => a === "" ? -1 : b === "" ? 1 : a.localeCompare(b));
    }
    property string search: ""
    function openEditor(pageId) {
        editor.open(launcher.selected, pageId);
        launcher.page = "instance";
    }
    function matches(i) { return !search || i.name.toLowerCase().indexOf(search.toLowerCase()) >= 0 }

    // ===================================================================
    Item {
        id: scene
        anchors.fill: parent

        Sky {
            id: sky
            objectName: "sky"
            anchors.fill: parent
        }

        // ---------- rail ----------
        Glass {
            id: rail
            backdrop: sky
            x: 16; y: 16
            width: root.railWidth
            height: root.height - 32
            radius: 32
            tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 18
                spacing: 8

                SpinnerLogo {
                    anchors.horizontalCenter: parent.horizontalCenter
                    // Smaller on short windows so six pages and the account fit.
                    width: root.height >= 800 ? 88 : 60; height: root.height >= 800 ? 84 : 57
                }
                Item { width: 1; height: 14 }

                Repeater {
                    model: [
                        { label: "LIBRARY", glyph: "▦", page: "library" },
                        { label: "SERVERS", glyph: "◈", page: "servers" },
                        { label: "FRIENDS", glyph: "♥", page: "friends" },
                        { label: "SETTINGS", glyph: "⚙", page: "settings" },
                        { label: "ACCOUNTS", glyph: "☺", page: "accounts" },
                        { label: "ABOUT", glyph: "ⓘ", page: "about" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool active: modelData.page !== undefined
                            && (launcher.page === modelData.page || (modelData.page === "library" && launcher.page === "instance"))
                        // Six entries: a little shorter on small windows so the account fits.
                        width: 90; height: root.height >= 800 ? 76 : 64
                        radius: 22
                        color: active ? Qt.alpha(theme.fg, 0.16) : Qt.alpha(theme.fg, navHover.hovered ? 0.08 : 0)
                        border.color: active ? Qt.alpha(theme.fg, 0.35) : "transparent"
                        Column {
                            anchors.centerIn: parent
                            spacing: 4
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.glyph
                                color: active ? theme.text : root.lav
                                font.pixelSize: 24
                                font.family: "Segoe UI Symbol"
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: modelData.label
                                color: active ? theme.text : root.dim
                                font.family: root.pixel; font.pixelSize: 9 + theme.menuBoost; font.letterSpacing: 1
                            }
                        }
                        // Pending server invites.
                        Rectangle {
                            visible: modelData.page === "friends" && friends.invites.length > 0
                            width: 12; height: 12; radius: 6
                            x: parent.width - 22; y: 10
                            color: root.pink
                        }
                        HoverHandler { id: navHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                if (modelData.page === undefined) {
                                    launcher.trigger(modelData.action);
                                    return;
                                }
                                if (launcher.page === modelData.page)
                                    return;
                                // Leaving Settings applies it; a page with invalid values keeps you there.
                                root.forceActiveFocus(); // commit a field still being edited
                                if (launcher.page === "settings" && !settingsForm.close())
                                    return;
                                if (launcher.page === "instance")
                                    editor.close(); // saves notes
                                if (modelData.page === "settings")
                                    settingsForm.openGlobal("launcher-settings");
                                launcher.page = modelData.page;
                            }
                        }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.label
                    }
                }
            }

            // Account at the bottom: opens account management.
            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 18
                spacing: 6
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 52; height: 52; radius: 26
                    color: Qt.alpha(theme.fg, accountHover.hovered ? 0.18 : 0.10)
                    border.color: Qt.alpha(theme.fg, 0.35)
                    Text {
                        anchors.centerIn: parent
                        text: launcher.account ? launcher.account.charAt(0).toUpperCase() : "+"
                        color: theme.text
                        font.family: root.sans; font.pixelSize: 22; font.bold: true
                    }
                    HoverHandler { id: accountHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            if (launcher.page === "settings" && !settingsForm.close())
                                return;
                            if (launcher.page === "instance")
                                editor.close();
                            launcher.page = "accounts";
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: launcher.account ? "Account " + launcher.account : "Add an account"
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: root.railWidth - 12
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    // A one-letter name would only repeat the initial above it.
                    visible: launcher.account.length !== 1
                    text: launcher.account || "No account"
                    color: root.dim; font.family: root.sans; font.pixelSize: 11
                }
            }
        }

        // ---------- library ----------
        Item {
            id: library
            x: rail.x + rail.width + 16
            y: 16
            width: root.width - x - 16
            height: root.height - 32
            visible: launcher.page === "library"

            Glass {
                id: header
                backdrop: sky
                x: 0; y: 0
                width: parent.width - (root.hasSelection ? root.panelWidth + 16 : 0)
                height: 76
                radius: 28
                Behavior on width { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }

                Column {
                    x: 24
                    anchors.verticalCenter: parent.verticalCenter
                    Text { text: "LIBRARY"; color: root.lav; font.family: root.pixel; font.pixelSize: 26; font.letterSpacing: 2 }
                    Text {
                        text: launcher.instances.length + (launcher.instances.length === 1 ? " INSTANCE" : " INSTANCES")
                        color: root.teal; font.family: root.pixel; font.pixelSize: 11; font.letterSpacing: 2
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 10

                    Rectangle {
                        width: Math.min(280, header.width - 520)
                        visible: width > 120
                        height: 40; radius: 20
                        color: Qt.alpha(theme.fg, searchInput.activeFocus ? 0.14 : 0.08)
                        border.color: Qt.alpha(theme.fg, searchInput.activeFocus ? 0.45 : 0.22)
                        TextInput {
                            id: searchInput
                            clip: true
                            x: 18; width: parent.width - 36
                            anchors.verticalCenter: parent.verticalCenter
                            color: theme.text; font.family: root.sans; font.pixelSize: 14
                            onTextChanged: root.search = text
                            Text { visible: !searchInput.text; text: searchInput.width < 116 ? "Search" : "Search instances"; color: root.dim; font: searchInput.font }
                            Accessible.name: "Search instances"
                        }
                    }
                    PillButton { text: "IMPORT"; onClicked: { launcher.trigger("actionAddInstance"); newInstance.selectSource("import") } }
                    PillButton { accent: true; text: "+  NEW INSTANCE"; onClicked: launcher.trigger("actionAddInstance") }
                }
            }

            Flickable {
                id: grid
                y: header.height + 16
                width: header.width
                height: parent.height - y
                contentHeight: groupsColumn.y + groupsColumn.height + 24
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: groupsColumn
                    y: 8 // room for a hovered card to lift without being clipped
                    width: parent.width
                    spacing: 18

                    Text {
                        visible: launcher.instances.length === 0
                        width: parent.width
                        topPadding: 80
                        horizontalAlignment: Text.AlignHCenter
                        text: "No instances yet. Press NEW INSTANCE to install Minecraft."
                        color: root.dim; font.family: root.sans; font.pixelSize: 15
                    }

                    Repeater {
                        model: root.groups
                        delegate: Column {
                            id: group
                            required property string modelData
                            readonly property var members: launcher.instances.filter(i => i.group === modelData && root.matches(i))
                            visible: members.length > 0
                            width: groupsColumn.width
                            spacing: 12

                            Text {
                                visible: group.modelData !== ""
                                leftPadding: 8
                                text: group.modelData.toUpperCase()
                                color: root.dim; font.family: root.pixel; font.pixelSize: 12; font.letterSpacing: 3
                            }

                            Flow {
                                width: parent.width
                                spacing: 16
                                Repeater {
                                    model: group.members
                                    delegate: Glass {
                                        id: card
                                        required property var modelData
                                        readonly property bool selected: modelData.id === launcher.selected
                                        backdrop: sky
                                        width: 196; height: 216
                                        radius: 30
                                        strength: cardHover.hovered || selected ? 50 : 34
                                        tint: selected ? Qt.rgba(1, 0.56, 0.81, 0.20)
                                             : modelData.running ? Qt.rgba(0.07, 0.26, 0.30, 0.26)
                                             : Qt.rgba(0.12, 0.07, 0.20, 0.28)
                                        Behavior on strength { NumberAnimation { duration: 200 } }
                                        transform: Translate { y: cardHover.hovered ? -4 : 0; Behavior on y { NumberAnimation { duration: 160 } } }

                                        Image {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            y: 26
                                            width: 88; height: 88
                                            sourceSize: Qt.size(176, 176)
                                            source: "image://instanceicon/" + card.modelData.icon
                                            smooth: true
                                        }
                                        Text {
                                            x: 14; width: parent.width - 28
                                            y: 130
                                            horizontalAlignment: Text.AlignHCenter
                                            wrapMode: Text.Wrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                            text: card.modelData.name
                                            color: theme.text; font.family: root.sans; font.pixelSize: 15; font.weight: Font.DemiBold
                                        }
                                        Chip {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.bottom: parent.bottom
                                            anchors.bottomMargin: 16
                                            visible: card.modelData.running
                                            text: "RUNNING"; tone: root.tealLight
                                        }
                                        Rectangle {
                                            visible: card.selected
                                            anchors.fill: parent
                                            radius: parent.radius
                                            color: "transparent"
                                            border.color: Qt.rgba(1, 0.56, 0.81, 0.75)
                                            border.width: 2
                                        }

                                        HoverHandler { id: cardHover; cursorShape: Qt.PointingHandCursor }
                                        TapHandler {
                                            onTapped: launcher.select(card.modelData.id)
                                            onDoubleTapped: { launcher.select(card.modelData.id); launcher.trigger("actionLaunchInstance") }
                                        }
                                        Accessible.role: Accessible.Button
                                        Accessible.name: card.modelData.name
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ---------- detail panel ----------
            Glass {
                id: panel
                backdrop: sky
                visible: root.hasSelection
                x: parent.width - root.panelWidth
                y: 0
                width: root.panelWidth
                height: parent.height
                radius: 34
                tint: root.selectedInfo.running ? Qt.rgba(0.07, 0.24, 0.28, 0.26) : Qt.rgba(0.12, 0.07, 0.20, 0.30)

                Column {
                    id: panelColumn
                    x: 26; y: 28
                    width: parent.width - 52
                    spacing: 10

                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        // Gives up height on short windows so the buttons below stay inside the panel.
                        height: Math.max(40, Math.min(120, panel.height - panelColumn.y - 24 - 8 - 6 * panelColumn.spacing
                            - nameText.height - descriptionText.height - orbSlot.height - stats.height - actionGrid.height))
                        width: height
                        sourceSize: Qt.size(240, 240)
                        source: root.hasSelection ? "image://instanceicon/" + root.selectedInfo.icon : ""
                    }
                    Text {
                        id: nameText
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        text: root.selectedInfo.name || ""
                        color: theme.text; font.family: root.sans; font.pixelSize: 22; font.weight: Font.Bold
                    }
                    Text {
                        id: descriptionText
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        text: root.details.description || ""
                        color: root.dim; font.family: root.sans; font.pixelSize: 13
                    }
                    // Room for the PLAY orb, which is drawn as an overlay so it
                    // can refract the whole scene. The orb binds to this slot,
                    // so text that wraps to two lines can't slide under it.
                    Item { id: orbSlot; width: 1; height: 150 }

                    Row {
                        id: stats
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 28
                        Repeater {
                            model: [
                                { v: root.details.played || "", l: "PLAYED" },
                                { v: root.details.lastPlayed || "", l: "LAST PLAYED" }
                            ]
                            delegate: Column {
                                required property var modelData
                                spacing: 2
                                Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.v; color: theme.text; font.family: root.sans; font.pixelSize: 15; font.weight: Font.DemiBold }
                                Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.l; color: root.dim; font.family: root.pixel; font.pixelSize: 9; font.letterSpacing: 2 }
                            }
                        }
                    }
                    Item { width: 1; height: 8 }

                    Grid {
                        id: actionGrid
                        anchors.horizontalCenter: parent.horizontalCenter
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 10
                        Repeater {
                            model: [
                                { t: "MODS", p: "mods" },
                                { t: "WORLDS", p: "worlds" },
                                { t: "SCREENSHOTS", p: "screenshots" },
                                { t: "EDIT", p: "version" },
                                { t: "FOLDER", a: "actionViewSelectedInstFolder" },
                                { t: "EXPORT", a: "actionExportInstance" },
                                { t: "COPY", a: "actionCopyInstance" },
                                { t: "DELETE", a: "actionDeleteInstance" }
                            ]
                            delegate: PillButton {
                                required property var modelData
                                width: 136
                                text: modelData.t
                                danger: modelData.t === "DELETE"
                                onClicked: modelData.p ? root.openEditor(modelData.p) : launcher.trigger(modelData.a)
                            }
                        }
                    }
                }
            }
        }

        // ---------- instance editor ----------
        InstanceView {
            x: rail.x + rail.width + 16
            y: 16
            width: root.width - x - 16
            height: root.height - 32
            visible: launcher.page === "instance"
            backdrop: sky
            instance: root.selectedInfo
            pixel: root.pixel
            onBack: {
                editor.close();
                launcher.page = "library";
            }
        }

        // ---------- settings ----------
        SettingsView {
            x: rail.x + rail.width + 16
            y: 16
            width: root.width - x - 16
            height: root.height - 32
            visible: launcher.page === "settings"
            backdrop: sky
            pixel: root.pixel
        }

        // ---------- servers ----------
        Loader {
            x: rail.x + rail.width
            y: 0
            width: root.width - x
            height: root.height
            active: launcher.page === "servers"
            visible: active
            source: "ServersView.qml"
        }

        // ---------- friends ----------
        Loader {
            x: rail.x + rail.width
            y: 0
            width: root.width - x
            height: root.height
            active: launcher.page === "friends"
            visible: active
            source: "FriendsView.qml"
        }

        // ---------- accounts ----------
        Loader {
            x: rail.x + rail.width
            y: 0
            width: root.width - x
            height: root.height
            active: launcher.page === "accounts"
            visible: active
            source: "AccountsView.qml"
        }

        // ---------- about ----------
        Loader {
            x: rail.x + rail.width
            y: 0
            width: root.width - x
            height: root.height
            active: launcher.page === "about"
            visible: active
            source: "AboutView.qml"
        }

        // ---------- new instance ----------
        Loader {
            x: rail.x + rail.width
            y: 0
            width: root.width - x
            height: root.height
            active: launcher.page === "newinstance"
            visible: active
            source: "NewInstanceView.qml"
        }
    }

    // PLAY / STOP orb: overlay glass refracting the scene, over the panel.
    Glass {
        backdrop: scene
        visible: launcher.page === "library" && root.hasSelection
        width: 132; height: 132
        x: library.x + panel.x + (panel.width - width) / 2
        y: library.y + panel.y + panelColumn.y + orbSlot.y
           + (orbSlot.height - height) / 2
        radius: width / 2
        bevel: width / 2
        strength: playHover.hovered ? 64 : 50
        frost: 3
        tint: root.selectedInfo.running ? Qt.rgba(1.0, 0.45, 0.75, 0.32) : Qt.rgba(0.2, 0.79, 0.75, 0.34)
        Behavior on strength { NumberAnimation { duration: 200 } }

        Text {
            anchors.centerIn: parent
            text: root.selectedInfo.running ? "STOP" : "PLAY"
            color: theme.text; font.family: root.pixel; font.pixelSize: 24; font.letterSpacing: 2
        }
        HoverHandler { id: playHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: launcher.trigger(root.selectedInfo.running ? "actionKillInstance" : "actionLaunchInstance") }
        Accessible.role: Accessible.Button
        Accessible.name: root.selectedInfo.running ? "Stop instance" : "Play instance"
    }
}

    // ---------- update banner ----------
    // Shows whenever a newer release exists. The x only hides it for this run,
    // so it is back the next time the launcher starts.
    Glass {
        id: updateBanner
        property bool dismissed: false
        visible: updater.available && !dismissed
        backdrop: sky
        z: 100
        anchors.horizontalCenter: parent.horizontalCenter
        y: 12
        width: Math.min(parent.width - 48, bannerRow.implicitWidth + 40)
        height: 52
        radius: 26
        tint: Qt.rgba(0.30, 0.16, 0.50, 0.55)

        Row {
            id: bannerRow
            anchors.centerIn: parent
            spacing: 14
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "Version " + updater.latest + " is available. Would you like to update now?"
                color: theme.text; font.family: root.sans; font.pixelSize: 14
            }
            PillButton {
                anchors.verticalCenter: parent.verticalCenter
                height: 34; accent: true; pixel: false
                text: updater.inPlace ? "Update now" : "Download"
                onClicked: updater.install()
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "\u2715"
                color: root.dim; font.pixelSize: 16
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: updateBanner.dismissed = true }
                Accessible.role: Accessible.Button
                Accessible.name: "Hide until next launch"
            }
        }
    }
}
