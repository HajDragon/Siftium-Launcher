import QtQuick

// Accounts screen, liquid glass: one card per account (skin head, status,
// DEFAULT), an action bar for the selected one and cards for adding an
// account (Microsoft / Offline / Authlib). `accounts` is ui/AccountsBridge.
Item {
    id: win

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string pixel: pixelLoader.status === FontLoader.Ready ? pixelLoader.font.family : sans
    FontLoader { id: pixelLoader; source: servers.pixelFont }

    property string selectedId: ""
    property string dialog: ""      // "", choose, offline, authlib, microsoft
    property bool confirmRemove: false
    readonly property var sel: {
        for (const a of accounts.list)
            if (a.id === selectedId) return a;
        return null;
    }
    // Keep a valid selection: the default account, else the first one.
    function ensureSelection() {
        for (const a of accounts.list)
            if (a.id === selectedId) return;
        let pick = accounts.list.length > 0 ? accounts.list[0] : null;
        for (const a of accounts.list) if (a.isDefault) pick = a;
        selectedId = pick ? pick.id : "";
    }
    Component.onCompleted: ensureSelection()

    function tone(status) {
        return ({ ready: "#6ee7a8", working: "#ffc86b", unknown: "#ffc86b", offline: "#b9adcf",
                  expired: "#ff7a8a", error: "#ff7a8a", disabled: "#ff7a8a" })[status] || "#b9adcf";
    }
    function closeDialog() {
        accounts.cancelLogin();
        dialog = "";
    }
    function openDialog(name) {
        accounts.cancelLogin();
        offlineName.text = "";
        ignoreGuide.checked = false;
        dialog = name;
        if (name === "microsoft") accounts.startMicrosoft();
    }

    Connections {
        target: accounts
        function onListChanged() { win.ensureSelection(); }
        function onLoginSucceeded() { win.dialog = ""; }
        function onLoginChanged() { if (accounts.loginState === "code") codeStarted.value = Date.now(); }
    }
    QtObject { id: codeStarted; property double value: Date.now() }
    property double now: Date.now()
    Timer { interval: 500; running: win.dialog === "microsoft"; repeat: true; onTriggered: win.now = Date.now() }

    Text {
        x: 40; y: 32
        text: "ACCOUNTS"
        color: win.lav
        font.family: win.pixel; font.pixelSize: 28; font.letterSpacing: 2
    }

    // ---------- grid ----------
    Flickable {
        id: scroll
        x: 40; y: 90
        width: win.width - 80
        height: win.height - 90 - (win.sel ? actionBar.height + 48 : 40)
        contentHeight: grid.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Flow {
            id: grid
            width: scroll.width
            spacing: 20

            Repeater {
                model: accounts.list
                delegate: Glass {
                    id: card
                    required property var modelData
                    readonly property bool selected: win.selectedId === modelData.id
                    backdrop: sky
                    width: 220; height: 250
                    radius: 28
                    tint: selected ? Qt.rgba(1, 0.56, 0.81, 0.18) : Qt.rgba(0.10, 0.06, 0.18, 0.22)

                    Rectangle {
                        anchors.fill: parent; radius: parent.radius
                        color: "transparent"
                        border.width: card.selected ? 2 : 0
                        border.color: win.pink
                    }
                    Chip {
                        visible: card.modelData.isDefault
                        text: "DEFAULT"; tone: win.teal
                        x: 14; y: 14
                    }
                    Item {
                        id: head
                        width: 96; height: 96
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 44
                        Image {
                            anchors.fill: parent
                            visible: card.modelData.hasFace
                            source: card.modelData.hasFace ? "image://accountface/" + card.modelData.id + "/" + card.modelData.rev : ""
                            smooth: false
                            sourceSize: Qt.size(96, 96)
                        }
                        Rectangle {
                            anchors.fill: parent
                            visible: !card.modelData.hasFace
                            radius: 18
                            color: Qt.alpha(theme.fg, 0.10)
                            border.color: Qt.alpha(theme.fg, 0.25)
                            Text {
                                anchors.centerIn: parent
                                text: card.modelData.profileName.charAt(0).toUpperCase()
                                color: win.lav; font.family: win.sans; font.pixelSize: 40; font.weight: Font.DemiBold
                            }
                        }
                    }
                    Text {
                        x: 12; y: 152; width: parent.width - 24
                        horizontalAlignment: Text.AlignHCenter
                        text: card.modelData.profileName
                        elide: Text.ElideRight
                        color: theme.text; font.family: win.sans; font.pixelSize: 17; font.weight: Font.DemiBold
                    }
                    Text {
                        x: 12; y: 178; width: parent.width - 24
                        horizontalAlignment: Text.AlignHCenter
                        text: card.modelData.type
                        elide: Text.ElideRight
                        color: win.dim; font.family: win.sans; font.pixelSize: 13
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: 210
                        spacing: 8
                        Rectangle {
                            width: 10; height: 10; radius: 5
                            anchors.verticalCenter: parent.verticalCenter
                            color: win.tone(card.modelData.status)
                        }
                        Text {
                            text: card.modelData.statusText
                            color: win.tone(card.modelData.status)
                            font.family: win.sans; font.pixelSize: 14
                        }
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: if (win.dialog === "") { win.selectedId = card.modelData.id; win.confirmRemove = false; } }
                    Accessible.role: Accessible.Button
                    Accessible.name: card.modelData.profileName + ", " + card.modelData.statusText
                }
            }

            Glass {
                id: addCard
                backdrop: sky
                width: 220; height: 250
                radius: 28
                Column {
                    anchors.centerIn: parent
                    spacing: 10
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "+"
                        color: win.pink; font.family: win.sans; font.pixelSize: 56; font.weight: Font.Light
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Add account"
                        color: win.lav; font.family: win.sans; font.pixelSize: 15
                    }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                // Pointer handlers under the popup still see its taps, hence the guard.
                TapHandler { onTapped: if (win.dialog === "") win.openDialog("choose") }
                Accessible.role: Accessible.Button
                Accessible.name: "Add account"
            }
        }
    }

    // ---------- action bar ----------
    Glass {
        id: actionBar
        visible: win.sel !== null
        backdrop: sky
        x: 40; y: win.height - height - 24
        width: win.width - 80; height: bar.height + 36
        radius: 28
        Flow {
            id: bar
            x: 22; y: 18
            width: parent.width - 44
            spacing: 12
            PillButton {
                text: "MAKE DEFAULT"; accent: true
                enabled: win.sel !== null && !win.sel.isDefault && !win.sel.busy
                onClicked: accounts.setDefault(win.sel.id)
            }
            PillButton {
                text: "REFRESH"
                enabled: win.sel !== null && win.sel.canRefresh
                onClicked: accounts.refresh(win.sel.id)
            }
            PillButton {
                text: "UPLOAD SKIN"
                enabled: win.sel !== null && win.sel.canSkin
                onClicked: accounts.uploadSkin(win.sel.id)
            }
            PillButton {
                text: "DELETE SKIN"
                enabled: win.sel !== null && win.sel.canSkin
                onClicked: accounts.deleteSkin(win.sel.id)
            }
            PillButton {
                text: "NO DEFAULT"
                enabled: accounts.hasDefault
                onClicked: accounts.clearDefault()
            }
            PillButton {
                text: win.confirmRemove ? "SURE?" : "REMOVE"; danger: true
                enabled: win.sel !== null && !win.sel.busy
                onClicked: {
                    if (!win.confirmRemove) { win.confirmRemove = true; return; }
                    win.confirmRemove = false;
                    accounts.remove(win.sel.id);
                }
            }
        }
    }

    // ---------- add / login cards ----------
    Rectangle {
        anchors.fill: parent
        visible: win.dialog !== ""
        color: Qt.rgba(0.06, 0.03, 0.12, 0.55)
        MouseArea { anchors.fill: parent; onClicked: win.closeDialog() }
        Keys.onEscapePressed: win.closeDialog()
        focus: visible
    }

    Glass {
        id: popup
        visible: win.dialog !== ""
        backdrop: sky
        anchors.centerIn: parent
        width: 460
        height: popupColumn.height + 64
        radius: 32
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.55)
        MouseArea { anchors.fill: parent }   // swallow taps so the scrim stays put

        Column {
            id: popupColumn
            x: 32; y: 32
            width: parent.width - 64
            spacing: 16

            // choose
            Column {
                visible: win.dialog === "choose"
                width: parent.width; spacing: 12
                Text { text: "Add account"; color: win.lav; font.family: win.sans; font.pixelSize: 20; font.weight: Font.DemiBold }
                PillButton {
                    visible: accounts.supportsMicrosoft
                    width: parent.width; pixel: false; accent: true
                    text: "Microsoft account"
                    onClicked: win.openDialog("microsoft")
                }
                PillButton { width: parent.width; pixel: false; text: "Offline account"; onClicked: win.openDialog("offline") }
                PillButton { width: parent.width; pixel: false; text: "Authlib Injector account"; onClicked: win.openDialog("authlib") }
                PillButton { width: parent.width; pixel: false; text: "Cancel"; onClicked: win.closeDialog() }
            }

            // microsoft
            Column {
                visible: win.dialog === "microsoft"
                width: parent.width; spacing: 14
                Text { text: "Microsoft account"; color: win.lav; font.family: win.sans; font.pixelSize: 20; font.weight: Font.DemiBold }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: accounts.loginMessage
                    color: accounts.loginState === "error" ? "#ff7a8a" : win.dim
                    font.family: win.sans; font.pixelSize: 14
                }
                Column {
                    visible: accounts.loginState === "code"
                    width: parent.width; spacing: 10
                    Text {
                        text: accounts.loginUri; color: win.teal
                        font.family: win.sans; font.pixelSize: 14
                        width: parent.width; elide: Text.ElideMiddle
                    }
                    Text {
                        text: accounts.loginCode; color: theme.text
                        font.family: "Cascadia Mono"; font.pixelSize: 34; font.letterSpacing: 4
                    }
                    Rectangle {
                        width: parent.width; height: 6; radius: 3; color: Qt.alpha(theme.fg, 0.12)
                        Rectangle {
                            height: parent.height; radius: 3; color: win.pink
                            width: parent.width * Math.max(0, 1 - (win.now - codeStarted.value) / (accounts.loginExpires * 1000 || 1))
                        }
                    }
                    PillButton { width: parent.width; pixel: false; accent: true; text: "Open link and copy code"; onClicked: accounts.openLoginUri() }
                }
                PillButton {
                    width: parent.width; pixel: false
                    text: accounts.loginState === "error" ? "Try again" : "Cancel"
                    onClicked: accounts.loginState === "error" ? win.openDialog("microsoft") : win.closeDialog()
                }
                PillButton { visible: accounts.loginState === "error"; width: parent.width; pixel: false; text: "Close"; onClicked: win.closeDialog() }
            }

            // offline
            Column {
                visible: win.dialog === "offline"
                width: parent.width; spacing: 14
                Text { text: "Offline account"; color: win.lav; font.family: win.sans; font.pixelSize: 20; font.weight: Font.DemiBold }
                Text {
                    width: parent.width; wrapMode: Text.Wrap
                    text: "Pick the username to play with. Offline accounts can't join online servers."
                    color: win.dim; font.family: win.sans; font.pixelSize: 14
                }
                Rectangle {
                    width: parent.width; height: 40; radius: 14
                    color: Qt.alpha(theme.fg, offlineName.activeFocus ? 0.14 : 0.07)
                    border.color: Qt.alpha(theme.fg, offlineName.activeFocus ? 0.45 : 0.18)
                    TextInput {
                        id: offlineName
                        x: 14; width: parent.width - 28; anchors.verticalCenter: parent.verticalCenter
                        color: theme.text; font.family: win.sans; font.pixelSize: 14
                        selectByMouse: true; clip: true
                        onAccepted: if (addOfflineBtn.enabled) addOfflineBtn.clicked()
                        Text {
                            visible: !parent.text && !parent.activeFocus
                            text: "Username"; color: win.dim; font: parent.font
                        }
                    }
                }
                Row {
                    spacing: 10
                    Rectangle {
                        width: 22; height: 22; radius: 7
                        color: ignoreGuide.checked ? win.teal : Qt.alpha(theme.fg, 0.08)
                        border.color: Qt.alpha(theme.fg, 0.3)
                        property bool checked: false
                        id: ignoreGuide
                        Text { anchors.centerIn: parent; visible: parent.checked; text: "✓"; color: "#1a1030"; font.pixelSize: 15 }
                        TapHandler { onTapped: ignoreGuide.checked = !ignoreGuide.checked }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                    Text { text: "Ignore username guidelines"; color: win.lav; font.family: win.sans; font.pixelSize: 14 }
                }
                Text {
                    visible: accounts.loginState === "error"
                    width: parent.width; wrapMode: Text.Wrap
                    text: accounts.loginMessage; color: "#ff7a8a"; font.family: win.sans; font.pixelSize: 14
                }
                Row {
                    spacing: 12
                    PillButton { text: "Cancel"; pixel: false; onClicked: win.closeDialog() }
                    PillButton {
                        id: addOfflineBtn
                        text: accounts.loginState === "working" ? "Adding…" : "Add"; pixel: false; accent: true
                        enabled: accounts.loginState !== "working" && accounts.validOfflineName(offlineName.text, ignoreGuide.checked)
                        onClicked: accounts.addOffline(offlineName.text, ignoreGuide.checked)
                    }
                }
            }

            // authlib
            Column {
                visible: win.dialog === "authlib"
                width: parent.width; spacing: 14
                Text { text: "Authlib Injector account"; color: win.lav; font.family: win.sans; font.pixelSize: 20; font.weight: Font.DemiBold }
                Repeater {
                    model: [{ ph: "Base URL", id: "url" }, { ph: "Email", id: "email" }, { ph: "Password", id: "pass" }]
                    delegate: Rectangle {
                        required property var modelData
                        width: popupColumn.width; height: 40; radius: 14
                        color: Qt.alpha(theme.fg, input.activeFocus ? 0.14 : 0.07)
                        border.color: Qt.alpha(theme.fg, input.activeFocus ? 0.45 : 0.18)
                        TextInput {
                            id: input
                            objectName: modelData.id
                            x: 14; width: parent.width - 28; anchors.verticalCenter: parent.verticalCenter
                            color: theme.text; font.family: win.sans; font.pixelSize: 14
                            echoMode: modelData.id === "pass" ? TextInput.Password : TextInput.Normal
                            selectByMouse: true; clip: true
                            onTextChanged: authlibValues[modelData.id] = text
                            Text {
                                visible: !parent.text && !parent.activeFocus
                                text: modelData.ph; color: win.dim; font: parent.font
                            }
                        }
                    }
                }
                Text {
                    visible: accounts.loginState === "error"
                    width: parent.width; wrapMode: Text.Wrap
                    text: accounts.loginMessage; color: "#ff7a8a"; font.family: win.sans; font.pixelSize: 14
                }
                Row {
                    spacing: 12
                    PillButton { text: "Cancel"; pixel: false; onClicked: win.closeDialog() }
                    PillButton {
                        text: accounts.loginState === "working" ? "Signing in…" : "Add"; pixel: false; accent: true
                        enabled: accounts.loginState !== "working"
                        onClicked: accounts.addAuthlib(authlibValues.url, authlibValues.email, authlibValues.pass)
                    }
                }
            }
        }
    }
    property var authlibValues: ({ url: "", email: "", pass: "" })
}
