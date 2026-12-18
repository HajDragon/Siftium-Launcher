import QtQuick

// Glass Settings (layout A): a rail of pages on the left, the current
// page's sections as cards on the right. `settingsForm` (ui/SettingsBridge)
// runs Siftium's real settings pages hidden; every control here edits them.
// Leaving the view must call settingsForm.close() (applies, like the old
// dialog's Close).
Item {
    id: view
    required property Item backdrop
    required property string pixel
    property bool showRail: true
    // The glass-only Backdrop page (not one of settingsForm.pages).
    property bool backdropOpen: false

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color tealLight: theme.tealLight
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"

    readonly property string pageName: {
        for (const p of settingsForm.pages)
            if (p.id === settingsForm.current) return p.name;
        return "";
    }
    // Minecrafter has letters and digits only.
    function pixelSafe(text) { return /^[A-Za-z0-9 ]*$/.test(text) }

    // Fields of a section grouped into visual rows (same `row` id).
    function rowsOf(fields) {
        const rows = [];
        for (const field of fields) {
            const last = rows[rows.length - 1];
            if (last && last[0].row === field.row) last.push(field);
            else rows.push([field]);
        }
        return rows;
    }

    function save() {
        view.forceActiveFocus(); // commit the field being edited
        const page = settingsForm.current;
        const instance = !view.showRail;
        const instanceId = view.instanceId;
        if (!settingsForm.close())
            return; // a page refused: it's shown with its own message
        if (instance) settingsForm.openInstance(instanceId, page);
        else settingsForm.openGlobal(page);
        savedNote.show();
    }
    property string instanceId: ""

    // ---------- page rail ----------
    Glass {
        id: rail
        visible: view.showRail
        backdrop: view.backdrop
        width: view.showRail ? 250 : 0
        height: view.height
        radius: 30
        tint: Qt.rgba(0.10, 0.06, 0.18, 0.30)

        Text {
            x: 24; y: 26
            text: "SETTINGS"
            color: theme.text; font.family: view.pixel; font.pixelSize: 20; font.letterSpacing: 2
        }
        ListView {
            id: pageList
            x: 12; y: 76
            width: parent.width - 24
            height: parent.height - y - 12
            clip: true
            spacing: 4
            model: settingsForm.pages
            footer: Rectangle {
                width: ListView.view.width
                height: 46 + 4
                color: "transparent"
                Rectangle {
                    y: 4; width: parent.width; height: 46; radius: 16
                    color: view.backdropOpen ? Qt.alpha(theme.fg, 0.16) : Qt.alpha(theme.fg, backdropHover.hovered ? 0.07 : 0)
                    border.color: view.backdropOpen ? Qt.alpha(theme.fg, 0.32) : "transparent"
                    Text {
                        x: 16; anchors.verticalCenter: parent.verticalCenter
                        text: "BACKDROP"
                        color: view.backdropOpen ? theme.text : view.dim
                        font.family: view.pixel; font.pixelSize: 12 + theme.menuBoost; font.letterSpacing: 1
                    }
                    HoverHandler { id: backdropHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: { view.forceActiveFocus(); view.backdropOpen = true } }
                    Accessible.role: Accessible.PageTab
                    Accessible.name: "Backdrop"
                }
            }
            delegate: Rectangle {
                id: entry
                required property var modelData
                readonly property bool active: modelData.id === settingsForm.current && !view.backdropOpen
                width: ListView.view.width
                height: 46
                radius: 16
                color: active ? Qt.alpha(theme.fg, 0.16) : Qt.alpha(theme.fg, entryHover.hovered ? 0.07 : 0)
                border.color: active ? Qt.alpha(theme.fg, 0.32) : "transparent"
                Text {
                    x: 16; anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 32; elide: Text.ElideRight
                    text: view.pixelSafe(entry.modelData.name) ? entry.modelData.name.toUpperCase() : entry.modelData.name
                    color: entry.active ? theme.text : view.dim
                    font.family: view.pixelSafe(entry.modelData.name) ? view.pixel : view.sans
                    font.pixelSize: view.pixelSafe(entry.modelData.name) ? 12 + theme.menuBoost : 14 + theme.menuBoost
                    font.letterSpacing: view.pixelSafe(entry.modelData.name) ? 1 : 0
                }
                HoverHandler { id: entryHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: { view.forceActiveFocus(); view.backdropOpen = false; settingsForm.select(entry.modelData.id) } }
                Accessible.role: Accessible.PageTab
                Accessible.name: entry.modelData.name
            }
        }
    }

    // ---------- current page ----------
    Glass {
        id: content
        backdrop: view.backdrop
        x: view.showRail ? rail.width + 16 : 0
        width: view.width - x
        height: view.height
        radius: 30
        frost: 12
        tint: Qt.rgba(0.06, 0.04, 0.12, 0.48)

        Item {
            id: header
            x: 24; y: 18
            width: parent.width - 48
            height: 44
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: view.backdropOpen ? "BACKDROP" : view.pixelSafe(view.pageName) ? view.pageName.toUpperCase() : view.pageName
                color: theme.text
                font.family: view.backdropOpen || view.pixelSafe(view.pageName) ? view.pixel : view.sans
                font.pixelSize: 20; font.letterSpacing: view.backdropOpen || view.pixelSafe(view.pageName) ? 2 : 0
            }
            Text {
                id: savedNote
                visible: !view.backdropOpen
                anchors.right: saveButton.left
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                text: "Saved."
                color: view.tealLight; font.family: view.sans; font.pixelSize: 13
                opacity: 0
                function show() { opacity = 1; savedTimer.restart() }
                Behavior on opacity { NumberAnimation { duration: 200 } }
                Timer { id: savedTimer; interval: 2400; onTriggered: savedNote.opacity = 0 }
            }
            PillButton {
                id: saveButton
                visible: !view.backdropOpen
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                accent: true
                text: "SAVE"
                onClicked: view.save()
            }
        }

        BackdropView {
            visible: view.backdropOpen
            x: 18
            y: header.y + header.height + 14
            width: parent.width - 36
            height: parent.height - y - 18
            sans: view.sans
        }

        Flickable {
            id: scroller
            visible: !view.backdropOpen
            x: 18
            y: header.y + header.height + 14
            width: parent.width - 36
            height: parent.height - y - 18
            clip: true
            contentHeight: sections.height + 8
            boundsBehavior: Flickable.StopAtBounds
            // Back to the top when the page changes, not when it re-walks.
            Connections {
                target: settingsForm
                function onCurrentChanged() { scroller.contentY = 0 }
            }

            Column {
                id: sections
                width: scroller.width
                spacing: 14

                // Updates: always shows the version and whether a newer release exists.
                Rectangle {
                    visible: view.showRail && settingsForm.current === "launcher-settings"
                    width: parent.width
                    height: updateCol.height + 32
                    radius: 22
                    color: Qt.alpha(theme.fg, 0.06)
                    border.color: Qt.alpha(theme.fg, 0.14)
                    Column {
                        id: updateCol
                        x: 20; y: 16
                        width: parent.width - 40
                        spacing: 10
                        Text {
                            text: "Updates"
                            color: theme.text; font.family: view.sans; font.pixelSize: 16; font.weight: Font.DemiBold
                        }
                        Text {
                            width: parent.width; wrapMode: Text.Wrap
                            text: updater.status
                            color: view.dim; font.family: view.sans; font.pixelSize: 14
                        }
                        PillButton {
                            pixel: false
                            enabled: !updater.busy
                            text: updater.available ? (updater.inPlace ? "Update now" : "Open download page") : "Check for updates"
                            onClicked: updater.available ? updater.install() : updater.check()
                        }
                    }
                }

                Repeater {
                    model: settingsForm.form
                    delegate: Column {
                        id: section
                        required property var modelData
                        required property int index
                        readonly property bool newTab: modelData.tab !== ""
                            && (index === 0 || settingsForm.form[index - 1].tab !== modelData.tab)
                        width: sections.width
                        spacing: 10

                        Text {
                            visible: section.newTab
                            topPadding: section.index === 0 ? 0 : 10
                            text: view.pixelSafe(section.modelData.tab) ? section.modelData.tab.toUpperCase() : section.modelData.tab
                            color: view.pink
                            font.family: view.pixelSafe(section.modelData.tab) ? view.pixel : view.sans
                            font.pixelSize: 13; font.letterSpacing: view.pixelSafe(section.modelData.tab) ? 2 : 0
                        }

                        Rectangle {
                            width: parent.width
                            height: card.height + 32
                            radius: 22
                            color: Qt.alpha(theme.fg, 0.06)
                            border.color: Qt.alpha(theme.fg, 0.14)
                            opacity: section.modelData.enabled ? 1 : 0.5

                            Column {
                                id: card
                                x: 20; y: 16
                                width: parent.width - 40
                                spacing: 10

                                Item {
                                    visible: section.modelData.title !== ""
                                    width: parent.width
                                    height: 30
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: section.modelData.title
                                        color: theme.text; font.family: view.sans; font.pixelSize: 16; font.weight: Font.DemiBold
                                    }
                                    // Checkable group box: the switch turns the whole card on/off.
                                    Rectangle {
                                        visible: section.modelData.checkable
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 50; height: 28; radius: 14
                                        color: section.modelData.checked ? view.teal : Qt.alpha(theme.fg, 0.12)
                                        border.color: Qt.alpha(theme.fg, 0.3)
                                        Rectangle {
                                            width: 22; height: 22; radius: 11; y: 3
                                            x: section.modelData.checked ? parent.width - width - 3 : 3
                                            color: "white"
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        TapHandler { onTapped: { view.forceActiveFocus(); settingsForm.set(section.modelData.id, !section.modelData.checked) } }
                                        Accessible.role: Accessible.CheckBox
                                        Accessible.name: section.modelData.title
                                        Accessible.checked: section.modelData.checked
                                    }
                                }

                                Repeater {
                                    model: view.rowsOf(section.modelData.fields)
                                    delegate: Row {
                                        id: fieldRow
                                        required property var modelData
                                        width: card.width
                                        spacing: 10
                                        // Buttons and notes keep their width; the rest share what's left.
                                        readonly property var natural: modelData.map(x => x.type === "button" || x.type === "note")
                                        readonly property int flexible: natural.filter(n => !n).length

                                        Repeater {
                                            id: rowFields
                                            model: fieldRow.modelData
                                            delegate: Field {
                                                required property var modelData
                                                required property int index
                                                field: modelData
                                                compact: index > 0
                                                width: fieldRow.modelData.length === 1 ? fieldRow.width
                                                       : fieldRow.natural[index] || fieldRow.flexible === 0
                                                       ? implicitWidth
                                                       : (fieldRow.width - fieldRow.fixedWidth - fieldRow.spacing * (fieldRow.modelData.length - 1)) / fieldRow.flexible
                                            }
                                        }
                                        readonly property real fixedWidth: {
                                            let w = 0;
                                            for (let i = 0; i < rowFields.count; ++i)
                                                if (natural[i] && rowFields.itemAt(i)) w += rowFields.itemAt(i).implicitWidth;
                                            return w;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Text {
            visible: !view.backdropOpen && settingsForm.open && settingsForm.form.length === 0
            anchors.centerIn: parent
            text: "Nothing to change on this page."
            color: view.dim; font.family: view.sans; font.pixelSize: 15
        }
    }
}
