import QtQuick

// Friends screen, liquid glass: your card, the friends list with online
// status, server invites with a Join button, and mod sync. No chat.
// `friends` is the C++ bridge (ui/FriendsBridge), `servers` gives your
// own servers for invites.
Item {
    id: win

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property color online: "#6ee7a8"
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    property string selected: ""       // uuid of the friend shown on the right
    property bool inviting: false
    readonly property var sel: {
        for (const f of friends.list)
            if (f.uuid === selected) return f;
        return null;
    }
    readonly property bool ready: friends.state === "online"
    readonly property var accepted: friends.list.filter(f => f.state === "friend")
    readonly property var pending: friends.list.filter(f => f.state !== "friend")

    // Your own servers with an address friends can reach.
    readonly property var ownServers: {
        const out = [];
        for (const s of servers.list) {
            let address = "";
            if (s.shared && s.address) address = s.address;
            else if (s.tailscale && servers.tailscale.ip) address = servers.tailscale.ip + (s.port !== 25565 ? ":" + s.port : "");
            if (address) out.push({ name: s.name, address: address, version: s.version, loader: s.loader || "" });
        }
        return out;
    }

    function initial(name) { return name ? name.charAt(0).toUpperCase() : "?" }
    function loaderName(l) { return l ? l.charAt(0).toUpperCase() + l.slice(1) : "Vanilla" }

    // ---------- small parts ----------
    component Face: Rectangle {
        property string name: ""
        property bool isOnline: false
        property string source: ""
        width: 44; height: 44; radius: width / 2
        color: Qt.alpha(theme.fg, 0.10)
        border.color: Qt.alpha(theme.fg, 0.35)
        clip: true
        Image {
            anchors.fill: parent
            visible: parent.source !== ""
            source: parent.source
            fillMode: Image.PreserveAspectCrop
            sourceSize: Qt.size(128, 128)
        }
        Text {
            anchors.centerIn: parent
            visible: parent.source === ""
            text: win.initial(parent.name)
            color: theme.text
            font.family: win.sans; font.pixelSize: parent.width * 0.42; font.bold: true
        }
        Rectangle {
            visible: parent.isOnline
            width: parent.width * 0.28; height: width; radius: width / 2
            anchors.right: parent.right; anchors.bottom: parent.bottom
            color: win.online
            border.color: Qt.rgba(0, 0, 0, 0.35)
        }
    }

    component TextBox: Rectangle {
        property alias text: input.text
        property alias input: input
        property string placeholder: ""
        signal accepted()
        height: 40; radius: 20
        color: Qt.alpha(theme.fg, input.activeFocus ? 0.14 : 0.08)
        border.color: Qt.alpha(theme.fg, input.activeFocus ? 0.45 : 0.22)
        TextInput {
            id: input
            x: 18; width: parent.width - 36
            anchors.verticalCenter: parent.verticalCenter
            color: win.lav; font.family: win.sans; font.pixelSize: 14
            clip: true
            onAccepted: parent.accepted()
            Text { visible: !input.text; text: parent.parent.placeholder; color: win.dim; font: input.font }
        }
    }

    component LinkText: Text {
        signal clicked()
        color: win.tealLight
        font.family: win.sans; font.pixelSize: 13; font.underline: linkHover.hovered
        HoverHandler { id: linkHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: parent.clicked() }
        Accessible.role: Accessible.Link
        Accessible.name: text
    }

    // A choice that opens a list under it.
    component Picker: Rectangle {
        id: picker
        property var options: []    // [{value, label}]
        property string value: ""
        property bool open: false
        signal picked(string value)
        readonly property string label: {
            for (const o of options) if (o.value === value) return o.label;
            return options.length ? options[0].label : "";
        }
        height: 40; radius: 20
        color: Qt.alpha(theme.fg, open ? 0.14 : 0.08)
        border.color: Qt.alpha(theme.fg, 0.22)
        z: open ? 10 : 0
        Text {
            x: 18; width: parent.width - 48
            anchors.verticalCenter: parent.verticalCenter
            text: picker.label; elide: Text.ElideRight
            color: win.lav; font.family: win.sans; font.pixelSize: 14
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "▾"; color: win.dim; font.pixelSize: 14
        }
        TapHandler { onTapped: picker.open = !picker.open }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Accessible.role: Accessible.ComboBox
        Accessible.name: label
        Rectangle {
            visible: picker.open
            y: picker.height + 4
            width: picker.width
            height: Math.min(list.contentHeight + 12, 240)
            radius: 16
            color: theme.mode === "light" ? "#f6f1ff" : "#241640"
            border.color: Qt.alpha(theme.fg, 0.25)
            ListView {
                id: list
                anchors.fill: parent; anchors.margins: 6
                clip: true
                model: picker.options
                delegate: Rectangle {
                    required property var modelData
                    width: list.width; height: 34; radius: 12
                    color: optionHover.hovered ? Qt.alpha(theme.fg, 0.12) : "transparent"
                    Text {
                        x: 12; width: parent.width - 24
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label; elide: Text.ElideRight
                        color: win.lav; font.family: win.sans; font.pixelSize: 14
                    }
                    HoverHandler { id: optionHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: { picker.open = false; picker.picked(modelData.value) } }
                }
            }
        }
    }

    function instanceOptions(minecraft, loader, withNew) {
        const out = withNew ? [{ value: "new", label: "New instance (exact copy)" }] : [];
        for (const i of friends.instances(minecraft, loader))
            out.push({ value: i.id, label: i.name + "  ·  " + win.loaderName(i.loader) + " " + i.minecraft + (i.match ? "  ✓" : "") });
        return out;
    }

    // ---------- header ----------
    Text {
        x: 40; y: 32
        text: "FRIENDS"
        color: win.lav
        font.family: win.pixel; font.pixelSize: 28; font.letterSpacing: 2
    }

    Row {
        anchors.right: parent.right; anchors.rightMargin: 40
        y: 24
        spacing: 14
        Face {
            width: 52; height: 52
            name: friends.myName || launcher.account
            isOnline: win.ready
            source: friends.avatar
            TapHandler { onTapped: friends.pickAvatar() }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            Accessible.role: Accessible.Button
            Accessible.name: "Change profile picture"
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text {
                text: friends.myName || launcher.account || "Not signed in"
                color: win.lav; font.family: win.sans; font.pixelSize: 16; font.bold: true
            }
            Row {
                spacing: 12
                LinkText { text: "Change picture"; onClicked: friends.pickAvatar() }
                LinkText { visible: friends.avatar !== ""; text: "Remove"; onClicked: friends.clearAvatar() }
            }
        }
    }

    // Short notices: "Invite sent", errors from the service.
    Rectangle {
        visible: friends.notice !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: 34
        width: noticeText.implicitWidth + 36; height: 36; radius: 18
        color: Qt.alpha(theme.fg, 0.14)
        border.color: Qt.alpha(theme.fg, 0.3)
        z: 20
        Text {
            id: noticeText
            anchors.centerIn: parent
            text: friends.notice
            color: win.lav; font.family: win.sans; font.pixelSize: 14
        }
    }

    // ---------- not connected ----------
    Column {
        visible: !win.ready
        anchors.centerIn: parent
        spacing: 18
        width: 460
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: win.lav; font.family: win.sans; font.pixelSize: 16
            text: ({
                notConfigured: "Friends isn't set up in this build of Siftium yet.",
                needsMicrosoft: friends.errorText || "Friends needs a Microsoft account. Add one in Accounts and make it the default.",
                signingIn: "Signing in to Friends...",
                connecting: "Connecting to Friends...",
                error: friends.errorText || "Can't reach Friends right now."
            })[friends.state] || ""
        }
        PillButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: friends.state === "needsMicrosoft"
            backdrop: sky
            text: "ACCOUNTS"
            onClicked: launcher.page = "accounts"
        }
        PillButton {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: friends.state === "error"
            backdrop: sky
            text: "TRY AGAIN"
            onClicked: friends.reconnect()
        }
    }

    // ---------- connected ----------
    Item {
        visible: win.ready
        x: 40; y: 100
        width: win.width - 80
        height: win.height - 140

        // Left: add + list.
        Glass {
            id: listPanel
            backdrop: sky
            width: 340; height: parent.height
            radius: 28

            TextBox {
                id: addBox
                x: 20; y: 20
                width: parent.width - 40 - addButton.width - 10
                placeholder: "Minecraft name or gamertag"
                onAccepted: addButton.clicked()
            }
            PillButton {
                id: addButton
                anchors.right: parent.right; anchors.rightMargin: 20
                y: 20
                backdrop: sky
                accent: true
                text: "ADD"
                enabled: addBox.text.trim().length >= 1
                onClicked: { friends.addFriend(addBox.text.trim()); addBox.text = ""; }
            }

            Flickable {
                x: 12; y: 76
                width: parent.width - 24
                height: parent.height - 88
                contentHeight: listCol.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: listCol
                    width: parent.width
                    spacing: 6

                    Text {
                        visible: win.pending.length > 0
                        x: 8
                        text: "REQUESTS"
                        color: win.dim; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 1
                    }
                    Repeater {
                        model: win.pending
                        delegate: Rectangle {
                            required property var modelData
                            width: listCol.width; height: 64; radius: 18
                            color: Qt.alpha(theme.fg, 0.06)
                            Face { x: 10; anchors.verticalCenter: parent.verticalCenter; name: modelData.name }
                            Column {
                                x: 66; anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 66 - actions.width - 16
                                Text { text: modelData.name; elide: Text.ElideRight; width: parent.width; color: win.lav; font.family: win.sans; font.pixelSize: 15; font.bold: true }
                                Text { text: modelData.state === "incoming" ? "Wants to be friends" : "Request sent"; color: win.dim; font.family: win.sans; font.pixelSize: 12 }
                            }
                            Row {
                                id: actions
                                anchors.right: parent.right; anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 10
                                LinkText { visible: modelData.state === "incoming"; text: "Accept"; onClicked: friends.accept(modelData.uuid) }
                                LinkText { text: modelData.state === "incoming" ? "Decline" : "Cancel"; color: win.pink; onClicked: friends.remove(modelData.uuid) }
                            }
                        }
                    }

                    Text {
                        x: 8
                        text: "FRIENDS"
                        color: win.dim; font.family: win.pixel; font.pixelSize: 11; font.letterSpacing: 1
                    }
                    Text {
                        visible: win.accepted.length === 0
                        x: 8; width: listCol.width - 16
                        wrapMode: Text.Wrap
                        text: "No friends yet. Add someone by their Minecraft name or Xbox gamertag; they need to open Friends in Siftium once."
                        color: win.dim; font.family: win.sans; font.pixelSize: 13
                    }
                    Repeater {
                        model: win.accepted.slice().sort((a, b) => (b.online - a.online) || a.name.localeCompare(b.name))
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool chosen: win.selected === modelData.uuid
                            width: listCol.width; height: 64; radius: 18
                            color: chosen ? Qt.rgba(1, 0.56, 0.81, 0.18) : Qt.alpha(theme.fg, rowHover.hovered ? 0.10 : 0.04)
                            border.color: chosen ? win.pink : "transparent"
                            Face { x: 10; anchors.verticalCenter: parent.verticalCenter; name: modelData.name; isOnline: modelData.online }
                            Column {
                                x: 66; anchors.verticalCenter: parent.verticalCenter
                                Text { text: modelData.name; color: win.lav; font.family: win.sans; font.pixelSize: 15; font.bold: true }
                                Text { text: modelData.online ? "Online" : "Offline"; color: modelData.online ? win.online : win.dim; font.family: win.sans; font.pixelSize: 12 }
                            }
                            HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: { win.selected = modelData.uuid; win.inviting = false; } }
                            Accessible.role: Accessible.ListItem
                            Accessible.name: modelData.name + (modelData.online ? ", online" : ", offline")
                        }
                    }
                }
            }
        }

        // Right: invites, the chosen friend, mod sync, sharing settings.
        Flickable {
            x: listPanel.width + 24
            width: parent.width - x
            height: parent.height
            contentHeight: rightCol.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: rightCol
                width: parent.width
                spacing: 20

                // Invites.
                Repeater {
                    model: friends.invites
                    delegate: Glass {
                        id: inviteCard
                        required property var modelData
                        property string instanceId: {
                            const list = friends.instances(modelData.mcVersion, modelData.loader);
                            return list.length ? list[0].id : "";
                        }
                        backdrop: sky
                        width: rightCol.width; height: 150
                        radius: 28
                        tint: Qt.rgba(0.2, 0.79, 0.75, 0.16)
                        z: invitePicker.open ? 5 : 0

                        Text {
                            x: 24; y: 20
                            width: parent.width - 48
                            elide: Text.ElideRight
                            text: modelData.fromName + " invited you to " + (modelData.serverName || modelData.address)
                            color: win.lav; font.family: win.sans; font.pixelSize: 17; font.bold: true
                        }
                        Text {
                            x: 24; y: 48
                            text: modelData.address + (modelData.port !== 25565 ? ":" + modelData.port : "")
                                  + (modelData.mcVersion ? "  ·  " + win.loaderName(modelData.loader) + " " + modelData.mcVersion : "")
                            color: win.dim; font.family: win.sans; font.pixelSize: 13
                        }
                        Picker {
                            id: invitePicker
                            x: 24; y: 88
                            width: Math.min(360, parent.width - 300)
                            options: win.instanceOptions(modelData.mcVersion, modelData.loader, false)
                            value: inviteCard.instanceId
                            onPicked: (v) => inviteCard.instanceId = v
                        }
                        PillButton {
                            anchors.right: dismiss.left; anchors.rightMargin: 12
                            y: 88
                            backdrop: sky
                            accent: true
                            text: "JOIN"
                            enabled: inviteCard.instanceId !== ""
                            onClicked: friends.join(modelData.id, inviteCard.instanceId)
                        }
                        PillButton {
                            id: dismiss
                            anchors.right: parent.right; anchors.rightMargin: 24
                            y: 88
                            backdrop: sky
                            text: "DISMISS"
                            onClicked: friends.dismissInvite(modelData.id)
                        }
                    }
                }

                // Mod sync in progress.
                Glass {
                    id: syncCard
                    visible: friends.sync.status !== "idle"
                    backdrop: sky
                    width: rightCol.width
                    height: syncCol.height + 48
                    radius: 28
                    z: syncPicker.open ? 5 : 0
                    readonly property var s: friends.sync

                    Column {
                        id: syncCol
                        x: 24; y: 24
                        width: parent.width - 48
                        spacing: 12

                        Text {
                            text: "MOD SYNC WITH " + (syncCard.s.friendName || "").toUpperCase()
                            color: win.lav; font.family: win.pixel; font.pixelSize: 16; font.letterSpacing: 1
                        }
                        Text {
                            visible: !!syncCard.s.message
                            width: parent.width; wrapMode: Text.Wrap
                            text: syncCard.s.message || ""
                            color: syncCard.s.status === "error" ? win.pink : win.lav
                            font.family: win.sans; font.pixelSize: 14
                        }
                        Text {
                            visible: syncCard.s.status === "preview"
                            width: parent.width; wrapMode: Text.Wrap
                            text: "Their instance \"" + syncCard.s.instance + "\" runs " + win.loaderName(syncCard.s.loader)
                                  + " " + syncCard.s.minecraft + ". Copy its mods into:"
                            color: win.lav; font.family: win.sans; font.pixelSize: 14
                        }
                        Picker {
                            id: syncPicker
                            visible: syncCard.s.status === "preview"
                            width: Math.min(420, parent.width)
                            options: syncCard.s.status === "preview" ? win.instanceOptions(syncCard.s.minecraft, syncCard.s.loader, true) : []
                            value: syncCard.s.target || "new"
                            onPicked: (v) => friends.setSyncTarget(v)
                        }
                        Text {
                            visible: syncCard.s.status === "preview" && !!syncCard.s.warning
                            width: parent.width; wrapMode: Text.Wrap
                            text: syncCard.s.warning || ""
                            color: win.pink; font.family: win.sans; font.pixelSize: 13
                        }
                        Repeater {
                            model: syncCard.s.status === "preview" || syncCard.s.status === "done" ? [
                                { title: "Download", names: syncCard.s.status === "preview" ? syncCard.s.add : [] },
                                { title: "Update", names: syncCard.s.status === "preview" ? syncCard.s.update : [] },
                                { title: "Turn off (they don't use it)", names: syncCard.s.status === "preview" ? syncCard.s.disable : [] },
                                { title: "Can't be downloaded, ask your friend for the file", names: syncCard.s.manual || [] }
                            ] : []
                            delegate: Text {
                                required property var modelData
                                visible: modelData.names && modelData.names.length > 0
                                width: syncCol.width; wrapMode: Text.Wrap
                                textFormat: Text.PlainText
                                text: modelData.title + " (" + (modelData.names ? modelData.names.length : 0) + "): "
                                      + (modelData.names ? modelData.names.join(", ") : "")
                                color: win.lav; font.family: win.sans; font.pixelSize: 13
                            }
                        }
                        Text {
                            visible: syncCard.s.status === "preview"
                            text: syncCard.s.same + " already the same."
                            color: win.dim; font.family: win.sans; font.pixelSize: 13
                        }
                        Row {
                            spacing: 12
                            PillButton {
                                visible: syncCard.s.status === "preview"
                                backdrop: sky
                                accent: true
                                text: syncCard.s.target === "new" ? "CREATE INSTANCE" : "APPLY"
                                onClicked: friends.applySync()
                            }
                            PillButton {
                                backdrop: sky
                                text: syncCard.s.status === "waiting" ? "CANCEL" : "CLOSE"
                                onClicked: friends.closeSync()
                            }
                        }
                    }
                }

                // The chosen friend.
                Glass {
                    visible: win.sel !== null
                    backdrop: sky
                    width: rightCol.width
                    height: friendCol.height + 48
                    radius: 28
                    z: serverPicker.open ? 5 : 0

                    Column {
                        id: friendCol
                        x: 24; y: 24
                        width: parent.width - 48
                        spacing: 16

                        Row {
                            spacing: 16
                            Face { width: 64; height: 64; name: win.sel ? win.sel.name : ""; isOnline: win.sel ? win.sel.online : false }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                Text { text: win.sel ? win.sel.name : ""; color: win.lav; font.family: win.sans; font.pixelSize: 20; font.bold: true }
                                Text {
                                    text: win.sel && win.sel.online ? "Online" : "Offline: invites and mod sync need them online"
                                    color: win.sel && win.sel.online ? win.online : win.dim
                                    font.family: win.sans; font.pixelSize: 13
                                }
                            }
                        }
                        Row {
                            spacing: 12
                            PillButton {
                                backdrop: sky
                                accent: true
                                text: "INVITE TO SERVER"
                                enabled: win.sel !== null && win.sel.online
                                onClicked: { win.inviting = !win.inviting; addressBox.text = win.ownServers.length ? win.ownServers[0].address : ""; }
                            }
                            PillButton {
                                backdrop: sky
                                text: "SYNC MODS"
                                enabled: win.sel !== null && win.sel.online && (friends.sync.status === "idle" || friends.sync.status === "done" || friends.sync.status === "error")
                                onClicked: friends.requestSync(win.sel.uuid)
                            }
                            PillButton {
                                backdrop: sky
                                danger: true
                                text: "REMOVE"
                                onClicked: { friends.remove(win.sel.uuid); win.selected = ""; }
                            }
                        }

                        // Invite form.
                        Column {
                            visible: win.inviting
                            width: parent.width
                            spacing: 10
                            Text {
                                text: win.ownServers.length ? "Pick one of your shared servers, or type any address:" : "Server address (host or host:port):"
                                color: win.lav; font.family: win.sans; font.pixelSize: 14
                            }
                            Picker {
                                id: serverPicker
                                visible: win.ownServers.length > 0
                                width: Math.min(420, parent.width)
                                options: win.ownServers.map(s => ({ value: s.address, label: s.name + "  ·  " + s.address }))
                                value: addressBox.text
                                onPicked: (v) => addressBox.text = v
                            }
                            Row {
                                spacing: 10
                                TextBox {
                                    id: addressBox
                                    width: Math.min(420, friendCol.width - sendInvite.width - 10)
                                    placeholder: "play.example.net:25565"
                                    onAccepted: sendInvite.clicked()
                                }
                                PillButton {
                                    id: sendInvite
                                    backdrop: sky
                                    accent: true
                                    text: "SEND"
                                    enabled: addressBox.text.trim() !== ""
                                    onClicked: {
                                        const own = win.ownServers.find(s => s.address === addressBox.text.trim());
                                        if (friends.invite(win.sel.uuid, addressBox.text, own ? own.name : "",
                                                           own ? own.version : "", own ? own.loader : ""))
                                            win.inviting = false;
                                    }
                                }
                            }
                        }
                    }
                }

                Text {
                    visible: win.sel === null && friends.invites.length === 0 && friends.sync.status === "idle"
                    width: rightCol.width
                    wrapMode: Text.Wrap
                    text: "Pick a friend to invite them to a server or copy their mods."
                    color: win.dim; font.family: win.sans; font.pixelSize: 14
                }

                // What friends get when they sync with you.
                Glass {
                    backdrop: sky
                    width: rightCol.width
                    height: 150
                    radius: 28
                    z: sharePicker.open ? 5 : 0

                    Text {
                        x: 24; y: 22
                        text: "LET FRIENDS COPY MY MODS"
                        color: win.lav; font.family: win.pixel; font.pixelSize: 14; font.letterSpacing: 1
                    }
                    Rectangle {
                        id: shareToggle
                        anchors.right: parent.right; anchors.rightMargin: 24
                        y: 16
                        width: 64; height: 34; radius: 17
                        color: friends.shareMods ? Qt.rgba(0.2, 0.79, 0.75, 0.55) : Qt.alpha(theme.fg, 0.12)
                        border.color: Qt.alpha(theme.fg, 0.35)
                        Rectangle {
                            width: 26; height: 26; radius: 13
                            y: 4
                            x: friends.shareMods ? shareToggle.width - width - 4 : 4
                            color: "white"
                            Behavior on x { SpringAnimation { spring: 4; damping: 0.35 } }
                        }
                        TapHandler { onTapped: friends.shareMods = !friends.shareMods }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        Accessible.role: Accessible.CheckBox
                        Accessible.name: "Let friends copy my mods"
                        Accessible.checked: friends.shareMods
                    }
                    Text {
                        x: 24; y: 62
                        text: "Friends get the mods of:"
                        color: win.dim; font.family: win.sans; font.pixelSize: 13
                    }
                    Picker {
                        id: sharePicker
                        x: 24; y: 88
                        width: Math.min(420, parent.width - 48)
                        enabled: friends.shareMods
                        opacity: enabled ? 1 : 0.4
                        options: {
                            const out = [{ value: "", label: "The instance I played last" }];
                            for (const i of friends.instances())
                                out.push({ value: i.id, label: i.name });
                            return out;
                        }
                        value: friends.sharedInstance
                        onPicked: (v) => friends.sharedInstance = v
                    }
                }
            }
        }
    }
}
