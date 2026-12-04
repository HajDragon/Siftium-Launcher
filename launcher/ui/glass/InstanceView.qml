import QtQuick

// Liquid glass instance editor. `editor` (ui/EditorBridge) runs Siftium's
// real instance pages hidden; this view shows their lists, actions and
// text, and sends clicks back to them.
Item {
    id: view
    required property Item backdrop
    required property var instance   // {id, name, icon, running}
    required property string pixel
    signal back()

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"
    readonly property string mono: "Cascadia Mono"

    function selectedRows() {
        const result = [];
        for (let i = 0; i < editor.rows.length; ++i)
            if (editor.rows[i].selected) result.push(i);
        return result;
    }
    function clickRow(row, modifiers) {
        let rows = [row];
        if (modifiers & Qt.ControlModifier) {
            rows = selectedRows();
            const at = rows.indexOf(row);
            at >= 0 ? rows.splice(at, 1) : rows.push(row);
        }
        editor.setSelection(rows);
    }

    // ---------- header ----------
    Glass {
        id: header
        backdrop: view.backdrop
        width: view.width
        height: 96
        radius: 30

        Row {
            x: 18
            anchors.verticalCenter: parent.verticalCenter
            spacing: 16

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 44; height: 44; radius: 22
                color: Qt.alpha(theme.fg, backHover.hovered ? 0.22 : 0.10)
                border.color: Qt.alpha(theme.fg, 0.3)
                Text { anchors.centerIn: parent; text: "‹"; color: view.lav; font.pixelSize: 28; font.family: view.sans }
                HoverHandler { id: backHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: view.back() }
                Accessible.role: Accessible.Button
                Accessible.name: "Back to library"
            }
            Image {
                anchors.verticalCenter: parent.verticalCenter
                width: 64; height: 64
                sourceSize: Qt.size(128, 128)
                source: view.instance.icon ? "image://instanceicon/" + view.instance.icon : ""
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Text { text: view.instance.name || ""; color: theme.text; font.family: view.sans; font.pixelSize: 24; font.weight: Font.Bold }
                Text {
                    text: (launcher.details(view.instance.id || "").description || "")
                    color: view.dim; font.family: view.sans; font.pixelSize: 13
                }
            }
        }

        PillButton {
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            height: 48
            width: 150
            accent: !view.instance.running
            danger: !!view.instance.running
            text: view.instance.running ? "STOP" : "PLAY"
            onClicked: launcher.trigger(view.instance.running ? "actionKillInstance" : "actionLaunchInstance")
        }
    }

    // ---------- page tabs ----------
    Glass {
        id: tabs
        backdrop: view.backdrop
        y: header.height + 16
        width: 220
        height: view.height - y
        radius: 30
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

        ListView {
            id: tabList
            anchors.fill: parent
            anchors.margins: 12
            clip: true
            spacing: 4
            model: editor.pages
            currentIndex: {
                for (let i = 0; i < editor.pages.length; ++i)
                    if (editor.pages[i].id === editor.current) return i;
                return -1;
            }
            highlightMoveDuration: 220
            highlight: Rectangle {
                radius: 18
                color: Qt.alpha(theme.fg, 0.16)
                border.color: Qt.alpha(theme.fg, 0.38)
            }
            delegate: Item {
                id: tab
                required property var modelData
                required property int index
                width: tabList.width
                height: 46
                Row {
                    x: 14
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 12
                    Image {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 22; height: 22
                        sourceSize: Qt.size(44, 44)
                        source: "image://editor/page/" + tab.modelData.id
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: tab.modelData.name.toUpperCase()
                        color: tab.index === tabList.currentIndex ? theme.text : view.dim
                        font.family: view.pixel; font.pixelSize: 12; font.letterSpacing: 1
                    }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: editor.select(tab.modelData.id) }
                Accessible.role: Accessible.PageTab
                Accessible.name: tab.modelData.name
            }
        }
    }

    // ---------- page content ----------
    // Settings and Storage: glass forms over Siftium's pages (SettingsBridge).
    // Moving to another tab, or out of the editor, applies them.
    property string formPage: ""
    Connections {
        target: editor
        function onCurrentChanged() {
            if (view.formPage !== "") {
                view.forceActiveFocus(); // commit a field still being edited
                settingsForm.close();
                view.formPage = "";
            }
            if (editor.kind === "form") {
                settingsForm.openInstance(editor.instanceId, editor.current);
                view.formPage = editor.current;
            }
        }
    }
    // Storage's "Go to Mods" etc.
    Connections {
        target: settingsForm
        enabled: view.formPage !== ""
        function onPageRequested(pageId) { editor.select(pageId) }
    }
    SettingsView {
        visible: editor.kind === "form"
        x: content.x; y: content.y
        width: content.width; height: content.height
        backdrop: view.backdrop
        pixel: view.pixel
        showRail: false
        instanceId: editor.instanceId
    }

    Glass {
        id: content
        visible: editor.kind !== "form"
        backdrop: view.backdrop
        x: tabs.width + 16
        y: tabs.y
        width: view.width - x
        height: view.height - y
        radius: 30
        frost: 12
        tint: Qt.rgba(0.06, 0.04, 0.12, 0.48)

        // List pages: actions, column header, rows.
        Item {
            anchors.fill: parent
            anchors.margins: 18
            visible: editor.kind === "list"

            Flow {
                id: actionBar
                width: parent.width
                spacing: 8
                Repeater {
                    model: editor.actions
                    delegate: PillButton {
                        required property var modelData
                        height: 34
                        pixel: false
                        enabled: modelData.enabled
                        text: modelData.text
                        onClicked: editor.trigger(modelData.name)
                    }
                }
            }

            // Screenshots: a thumbnail grid.
            GridView {
                visible: editor.current === "screenshots"
                anchors.fill: parent
                anchors.topMargin: actionBar.height + 14
                clip: true
                cellWidth: 200; cellHeight: 170
                model: editor.rows
                delegate: Item {
                    id: shot
                    required property var modelData
                    required property int index
                    width: 200; height: 170
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: 16
                        color: shot.modelData.selected ? Qt.rgba(1, 0.56, 0.81, 0.22) : Qt.alpha(theme.fg, 0.06)
                        border.color: shot.modelData.selected ? Qt.rgba(1, 0.56, 0.81, 0.7) : Qt.alpha(theme.fg, 0.12)
                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 8
                            width: parent.width - 16; height: 110
                            fillMode: Image.PreserveAspectFit
                            sourceSize: Qt.size(352, 220)
                            source: "image://editor/row/" + shot.index + "/" + editor.revision
                        }
                        Text {
                            x: 8; width: parent.width - 16
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 10
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideMiddle
                            text: shot.modelData.cells[0] || ""
                            color: "white"; font.family: view.sans; font.pixelSize: 12
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: (mouse) => view.clickRow(shot.index, mouse.modifiers)
                        onDoubleClicked: editor.activate(shot.index)
                    }
                }
            }

            // Everything else: a table.
            Item {
                visible: editor.current !== "screenshots"
                anchors.fill: parent
                anchors.topMargin: actionBar.height + 14

                Row {
                    id: columnHeader
                    x: 52
                    spacing: 12
                    Repeater {
                        model: editor.columns
                        delegate: Text {
                            required property string modelData
                            required property int index
                            width: index === 0 ? table.firstColumn : table.otherColumn
                            elide: Text.ElideRight
                            text: modelData.toUpperCase()
                            color: view.dim; font.family: view.pixel; font.pixelSize: 10; font.letterSpacing: 2
                        }
                    }
                }

                ListView {
                    id: table
                    readonly property int otherColumn: 150
                    readonly property int firstColumn: Math.max(180, width - 64 - Math.max(0, editor.columns.length - 1) * (otherColumn + 12))
                    anchors.fill: parent
                    anchors.topMargin: 24
                    clip: true
                    spacing: 4
                    model: editor.rows
                    delegate: Rectangle {
                        id: row
                        required property var modelData
                        required property int index
                        width: table.width
                        height: 40
                        radius: 12
                        color: row.modelData.selected ? Qt.rgba(1, 0.56, 0.81, 0.22)
                             : rowHover.hovered ? Qt.alpha(theme.fg, 0.08) : Qt.alpha(theme.fg, 0.03)
                        border.color: row.modelData.selected ? Qt.rgba(1, 0.56, 0.81, 0.6) : "transparent"

                        MouseArea {
                            anchors.fill: parent
                            onClicked: (mouse) => view.clickRow(row.index, mouse.modifiers)
                            onDoubleClicked: editor.activate(row.index)
                        }
                        HoverHandler { id: rowHover }

                        // Enable/disable checkbox (mods, packs, components).
                        Rectangle {
                            visible: row.modelData.checked >= 0
                            x: 12
                            anchors.verticalCenter: parent.verticalCenter
                            width: 24; height: 24; radius: 8
                            color: row.modelData.checked === 1 ? Qt.rgba(0.2, 0.79, 0.75, 0.6) : Qt.alpha(theme.fg, 0.08)
                            border.color: Qt.alpha(theme.fg, 0.4)
                            Text {
                                anchors.centerIn: parent
                                visible: row.modelData.checked === 1
                                text: "✓"; color: "white"; font.pixelSize: 15
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: editor.setChecked(row.index, row.modelData.checked !== 1)
                            }
                            Accessible.role: Accessible.CheckBox
                            Accessible.checked: row.modelData.checked === 1
                            Accessible.name: row.modelData.cells[0] || ""
                        }

                        Row {
                            x: 52
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 12
                            Repeater {
                                model: row.modelData.cells
                                delegate: Text {
                                    required property string modelData
                                    required property int index
                                    width: index === 0 ? table.firstColumn : table.otherColumn
                                    elide: Text.ElideRight
                                    text: modelData
                                    color: index === 0 ? theme.text : view.dim
                                    font.family: view.sans; font.pixelSize: 14
                                    font.weight: index === 0 ? Font.DemiBold : Font.Normal
                                }
                            }
                        }
                    }
                    Text {
                        visible: table.count === 0
                        anchors.centerIn: parent
                        text: "Nothing here yet."
                        color: view.dim; font.family: view.sans; font.pixelSize: 14
                    }
                }
            }
        }

        // Logs: live, readable monospace text.
        Flickable {
            id: logFlick
            visible: editor.kind === "text"
            anchors.fill: parent
            anchors.margins: 20
            clip: true
            contentWidth: width
            contentHeight: logText.height
            property bool follow: true
            onMovementEnded: follow = atYEnd
            TextEdit {
                id: logText
                width: logFlick.width
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.WrapAnywhere
                text: editor.kind === "text" ? editor.text : ""
                color: theme.text
                font.family: view.mono; font.pixelSize: 12
                onTextChanged: if (logFlick.follow) Qt.callLater(() => logFlick.contentY = Math.max(0, logFlick.contentHeight - logFlick.height))
            }
            Text {
                visible: logText.text === ""
                anchors.centerIn: parent
                text: "No log yet. Play the instance to see its log here."
                color: view.dim; font.family: view.sans; font.pixelSize: 14
            }
        }

        // Notes: editable, saved when leaving the editor.
        Flickable {
            id: notesFlick
            visible: editor.kind === "notes"
            anchors.fill: parent
            anchors.margins: 24
            clip: true
            contentWidth: width
            contentHeight: notes.height
            TextEdit {
                id: notes
                width: notesFlick.width
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                color: theme.text
                font.family: view.sans; font.pixelSize: 15
                text: editor.kind === "notes" ? editor.text : ""
                onTextChanged: if (activeFocus) editor.setNotes(text)
                Text {
                    visible: !notes.text && !notes.activeFocus
                    text: "Write notes about this instance…"
                    color: view.dim; font: notes.font
                }
                Accessible.name: "Instance notes"
            }
        }

        // Forms: classic window for now.
        Column {
            visible: editor.kind === "classic"
            anchors.centerIn: parent
            spacing: 16
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "This page opens in the classic window for now."
                color: view.dim; font.family: view.sans; font.pixelSize: 15
            }
            PillButton {
                anchors.horizontalCenter: parent.horizontalCenter
                accent: true
                text: "OPEN"
                onClicked: editor.openClassic()
            }
        }
    }
}
