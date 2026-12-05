import QtQuick

// One control of a glass Settings form. `field` comes from FormWalker
// (ui/FormWalker.h): {id, type, label, value, enabled, ...}. Every edit
// goes to the real Siftium widget through `settingsForm`; text and numbers
// are sent when editing finishes, since each change rebuilds the form.
Item {
    id: f
    required property var field
    property bool compact: false // shares its row: no label column

    readonly property color pink: theme.pink
    readonly property color teal: theme.teal
    readonly property color lav: theme.text
    readonly property color dim: theme.textDim
    readonly property string sans: "Segoe UI Variable Text"
    readonly property bool labelled: !compact && field.label !== "" && field.type !== "toggle"
        && field.type !== "note" && field.type !== "button"
    readonly property real labelWidth: labelled ? Math.min(260, width * 0.4) : 0

    // Buttons and notes take their natural width when they share a row.
    implicitWidth: (field.type === "button" || field.type === "note") && control.item
        ? Math.min(control.item.implicitWidth, 320) : 200
    implicitHeight: Math.max(40, control.height)
    opacity: field.enabled ? 1 : 0.4

    Text {
        visible: f.labelled
        width: f.labelWidth - 16
        anchors.verticalCenter: parent.verticalCenter
        text: f.field.label
        color: f.lav; font.family: f.sans; font.pixelSize: 14
        wrapMode: Text.Wrap
    }

    Loader {
        id: control
        x: f.labelWidth
        width: f.width - f.labelWidth
        anchors.verticalCenter: parent.verticalCenter
        enabled: f.field.enabled
        sourceComponent: ({
            toggle: toggleC, number: numberC, choice: choiceC, text: textC,
            multiline: multilineC, button: buttonC, list: listC, note: noteC
        })[f.field.type] || noteC
    }

    // Taking focus first commits a field still being edited elsewhere
    // (it sends on editingFinished, which fires when it loses focus).
    function send(value) { f.forceActiveFocus(); settingsForm.set(f.field.id, value) }
    function press() { f.forceActiveFocus(); settingsForm.click(f.field.id) }

    component Box: Rectangle {
        property bool focused: false
        height: 40
        radius: 14
        color: Qt.alpha(theme.fg, focused ? 0.14 : 0.07)
        border.color: Qt.alpha(theme.fg, focused ? 0.45 : 0.18)
    }

    Component {
        id: toggleC
        Item {
            implicitHeight: Math.max(40, toggleText.implicitHeight + 8)
            Text {
                id: toggleText
                // Radios read "(o) Option"; switches sit at the far right.
                x: f.field.radio ? 36 : 0
                width: parent.width - (f.field.radio ? 36 : 70)
                anchors.verticalCenter: parent.verticalCenter
                text: f.field.label
                color: f.lav; font.family: f.sans; font.pixelSize: 14
                wrapMode: Text.Wrap
            }
            // Radio: a dot that picks this option (it can't be turned off).
            Rectangle {
                visible: !!f.field.radio
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 26; height: 26; radius: 13
                color: Qt.alpha(theme.fg, 0.10)
                border.color: f.field.value ? f.teal : Qt.alpha(theme.fg, 0.35)
                border.width: 2
                Rectangle {
                    anchors.centerIn: parent
                    visible: f.field.value
                    width: 12; height: 12; radius: 6
                    color: f.teal
                }
            }
            Rectangle {
                id: track
                visible: !f.field.radio
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 50; height: 28; radius: 14
                color: f.field.value ? f.teal : Qt.alpha(theme.fg, 0.12)
                border.color: Qt.alpha(theme.fg, 0.3)
                Rectangle {
                    width: 22; height: 22; radius: 11
                    y: 3; x: f.field.value ? parent.width - width - 3 : 3
                    color: "white"
                    Behavior on x { NumberAnimation { duration: 120 } }
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: f.send(f.field.radio ? true : !f.field.value) }
            Accessible.role: f.field.radio ? Accessible.RadioButton : Accessible.CheckBox
            Accessible.name: f.field.label
            Accessible.checked: f.field.value
        }
    }

    Component {
        id: numberC
        Row {
            spacing: 6
            Box {
                width: Math.min(parent.width - 2 * 46, 220)
                focused: numberInput.activeFocus
                TextInput {
                    id: numberInput
                    x: 14; width: parent.width - 28
                    anchors.verticalCenter: parent.verticalCenter
                    text: Number(f.field.value).toFixed(f.field.decimals)
                    color: theme.text; font.family: f.sans; font.pixelSize: 14
                    // No range here: an out-of-range value must reach the spin box, which clamps it.
                    validator: DoubleValidator { decimals: f.field.decimals }
                    selectByMouse: true
                    onEditingFinished: if (!isNaN(Number(text)) && Number(text) !== f.field.value) f.send(Number(text))
                    Accessible.name: f.field.label
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    text: f.field.suffix.trim()
                    color: f.dim; font.family: f.sans; font.pixelSize: 13
                }
            }
            Repeater {
                model: [{ glyph: "−", step: -1 }, { glyph: "+", step: 1 }]
                delegate: Box {
                    required property var modelData
                    width: 40
                    Text { anchors.centerIn: parent; text: modelData.glyph; color: f.lav; font.pixelSize: 18; font.family: f.sans }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: f.send(f.field.value + modelData.step * f.field.step) }
                    Accessible.role: Accessible.Button
                    Accessible.name: (modelData.step < 0 ? "Decrease " : "Increase ") + f.field.label
                }
            }
        }
    }

    Component {
        id: choiceC
        Column {
            id: choice
            property bool expanded: false
            spacing: 6
            Box {
                width: parent.width
                focused: choice.expanded || choiceInput.activeFocus
                TextInput {
                    id: choiceInput
                    x: 14; width: parent.width - 56
                    anchors.verticalCenter: parent.verticalCenter
                    text: f.field.value
                    readOnly: !f.field.editable
                    clip: true
                    color: theme.text; font.family: f.sans; font.pixelSize: 14
                    selectByMouse: f.field.editable
                    onEditingFinished: if (text !== f.field.value) f.send(text)
                    Accessible.name: f.field.label
                }
                Text {
                    anchors.right: parent.right; anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    text: choice.expanded ? "▴" : "▾"
                    color: f.lav; font.pixelSize: 14; font.family: f.sans
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler {
                    // Editable: the text is typed, only the arrow opens the list.
                    enabled: !f.field.editable
                    onTapped: choice.expanded = !choice.expanded
                }
                Item {
                    visible: f.field.editable
                    anchors.right: parent.right
                    width: 44; height: parent.height
                    TapHandler { onTapped: choice.expanded = !choice.expanded }
                }
                Accessible.role: Accessible.ComboBox
                Accessible.name: f.field.label
            }
            Rectangle {
                visible: choice.expanded
                width: parent.width
                height: Math.min(items.contentHeight, 240) + 8
                radius: 14
                color: theme.mode === "light" ? Qt.rgba(0.98, 0.97, 1, 0.96) : Qt.rgba(0.08, 0.05, 0.14, 0.92)
                border.color: Qt.alpha(theme.fg, 0.22)
                ListView {
                    id: items
                    anchors.fill: parent; anchors.margins: 4
                    clip: true
                    model: f.field.items
                    delegate: Rectangle {
                        required property string modelData
                        width: ListView.view.width; height: 34; radius: 10
                        color: itemHover.hovered ? Qt.alpha(theme.fg, 0.12)
                              : modelData === f.field.value ? Qt.alpha(theme.fg, 0.07) : "transparent"
                        Text {
                            x: 12; anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 24; elide: Text.ElideRight
                            text: modelData
                            color: modelData === f.field.value ? theme.text : f.lav
                            font.family: f.sans; font.pixelSize: 14
                        }
                        HoverHandler { id: itemHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: { choice.expanded = false; f.send(modelData) } }
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData
                    }
                }
            }
        }
    }

    Component {
        id: textC
        Box {
            focused: textInput.activeFocus
            TextInput {
                id: textInput
                x: 14; width: parent.width - 28
                anchors.verticalCenter: parent.verticalCenter
                text: f.field.value
                echoMode: f.field.password ? TextInput.Password : TextInput.Normal
                clip: true
                color: theme.text; font.family: f.sans; font.pixelSize: 14
                selectByMouse: true
                onEditingFinished: if (text !== f.field.value) f.send(text)
                Accessible.name: f.field.label
                Text {
                    visible: !textInput.text && !textInput.activeFocus
                    text: f.field.placeholder || ""
                    color: f.dim; font: textInput.font
                }
            }
        }
    }

    Component {
        id: multilineC
        Box {
            height: 110
            focused: area.activeFocus
            Flickable {
                anchors.fill: parent; anchors.margins: 12
                clip: true
                contentHeight: area.implicitHeight
                TextEdit {
                    id: area
                    width: parent.width
                    text: f.field.value
                    wrapMode: TextEdit.Wrap
                    color: theme.text; font.family: "Cascadia Mono"; font.pixelSize: 13
                    selectByMouse: true
                    onEditingFinished: if (text !== f.field.value) f.send(text)
                    Accessible.name: f.field.label
                }
            }
        }
    }

    Component {
        id: buttonC
        Item {
            implicitWidth: pill.width
            implicitHeight: 40
            PillButton {
                id: pill
                pixel: false
                text: f.field.text
                enabled: f.field.enabled
                onClicked: f.press()
            }
        }
    }

    Component {
        id: listC
        Rectangle {
            height: Math.min(Math.max(list.contentHeight, 40), 320) + 8
            radius: 14
            color: Qt.alpha(theme.fg, 0.05)
            border.color: Qt.alpha(theme.fg, 0.16)
            ListView {
                id: list
                anchors.fill: parent; anchors.margins: 4
                clip: true
                model: f.field.items
                currentIndex: f.field.value
                Component.onCompleted: positionViewAtIndex(Math.max(0, f.field.value), ListView.Center)
                delegate: Rectangle {
                    required property string modelData
                    required property int index
                    width: ListView.view.width; height: 34; radius: 10
                    color: index === f.field.value ? Qt.rgba(0.2, 0.79, 0.75, 0.28)
                          : rowHover.hovered ? Qt.alpha(theme.fg, 0.08) : "transparent"
                    Text {
                        x: 12; anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 24; elide: Text.ElideRight
                        text: modelData
                        color: index === f.field.value ? theme.text : f.lav
                        font.family: f.sans; font.pixelSize: 14
                    }
                    HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: f.send(index) }
                    Accessible.role: Accessible.ListItem
                    Accessible.name: modelData
                }
            }
        }
    }

    Component {
        id: noteC
        Text {
            text: f.field.text || ""
            textFormat: Text.StyledText
            wrapMode: Text.Wrap
            color: f.dim; font.family: f.sans; font.pixelSize: 13
            linkColor: f.pink
            onLinkActivated: link => Qt.openUrlExternally(link)
        }
    }
}
